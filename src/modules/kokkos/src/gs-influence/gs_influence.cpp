// Unit gs-influence: per-instance handles, the C API, mode selection, the host dispatch rule and the optional
// device path (OFK_GS_NMIN). No physics here (gs_influence_body.hpp). C API: gs_influence.hpp.
// Card: tests/gs-influence/unit.md. Pattern: tower-influence/tower_influence.cpp.
#include "gs_influence.hpp"

#include "common/ofk_runtime.hpp"
#include "gs_influence_common.hpp"

#include <Kokkos_Core.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ofk_gs {
namespace {

struct Config {
  bool enabled = true;
  int mode = -1;  // -1: follow OFK_MODE
  long long parMin = 0, nMin = 0;
  bool parMinSet = false;
  bool profile = false;
  std::size_t maxHandles = 64;
};

long long env_ll(const char* name, long long dflt) {
  const char* s = std::getenv(name);
  return (s && *s) ? std::atoll(s) : dflt;
}

const Config& config() {
  static Config c = [] {
    Config r;
    if (const char* s = std::getenv("OFK_GS")) r.enabled = std::strcmp(s, "fortran") != 0;
    if (const char* s = std::getenv("OFK_GS_MODE")) {
      if (!std::strcmp(s, "strict")) r.mode = static_cast<int>(ofk::Mode::strict);
      else if (!std::strcmp(s, "fast")) r.mode = static_cast<int>(ofk::Mode::fast);
    }
    // Host dispatch (the tower's Q6 rule for blade-node calls): GSInfl calls are blade-node calls and the pin's
    // GSInfl has no OpenMP, so the serial loop is the default. OFK_GS_PAR_MIN=<point x member-slot pairs> turns
    // parallel_for on from that size (more than one host thread). Measured: tests/gs-influence/unit.md, P4.
    r.parMinSet = std::getenv("OFK_GS_PAR_MIN") && *std::getenv("OFK_GS_PAR_MIN");
    r.parMin = env_ll("OFK_GS_PAR_MIN", 0);
    r.nMin = env_ll("OFK_GS_NMIN", 0);  // device path: off by default (decision #16); <= 0 means off
    if (const char* s = std::getenv("OFK_GS_PROFILE")) r.profile = std::atoi(s) != 0;
    r.maxHandles = static_cast<std::size_t>(std::max<long long>(1, env_ll("OFK_GS_MAX_HANDLES", 64)));
    return r;
  }();
  return c;
}

int g_mode_override = -1;
long long g_par_override = -1, g_nmin_override = -1;

using DevSpace = Kokkos::DefaultExecutionSpace;
using DevMem = DevSpace::memory_space;
template <class T>
using HV = Kokkos::View<T*, Kokkos::HostSpace>;
template <class T>
using DV = Kokkos::View<T*, DevMem>;
template <class T>
using UV = Kokkos::View<T*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>;

struct Stats {
  long long nAlloc = 0, bytes = 0, nRefresh = 0, nCalls = 0, nDevice = 0;
};

template <class R>
struct Handle {
  const void* key = nullptr;
  int nG = -1, nMem = -1, nS = -1;
  bool valid = false;        // tables the pin can run: every node index in 1..nG
  bool shortMember = false;  // a member with fewer than 2 nodes (GSInfl reads NodeIndx(0) there)
  int maxIdx = 0;
  HV<int> off, idx;     // host shadow of the member tables (content-checked every call)
  HV<R> Rm, Cd, TI;
  HV<R> P, Vr;          // per-call node tables
  HV<int> fl;           // per-point strike flags
  bool devStale = true;
  DV<int> doff, didx, dfl;
  DV<R> dRm, dCd, dTI, dP, dPos, dVr, dPts, dInf, dClr;
  DV<double> dDisp;
  Stats st;
};

template <class R, class V>
bool ensure(Handle<R>& h, V& v, std::size_t n, const char* name) {
  n = std::max<std::size_t>(n, 1);
  if (v.extent(0) >= n) return false;
  v = V(Kokkos::view_alloc(Kokkos::WithoutInitializing, std::string(name)), n);
  h.st.nAlloc++;
  h.st.bytes += static_cast<long long>(n * sizeof(typename V::value_type));
  return true;
}

struct Entry {
  std::unique_ptr<Handle<double>> d;
  std::unique_ptr<Handle<float>> f;
  std::uint64_t lastUse = 0;
};
struct Registry {
  std::mutex mu;
  std::unordered_map<const void*, Entry> map;
  std::uint64_t clock = 0;
  bool hook = false;
};
Registry& registry() {
  static Registry* r = new Registry;  // never destroyed (no static-destruction race with Kokkos)
  return *r;
}

template <class R>
void report_one(const Handle<R>& h, const char* why) {
  const Stats& s = h.st;
  std::fprintf(stderr, "[ofk_gs] %s key=%p r%d: nNodes=%d nMem=%d slots=%d calls=%lld device=%lld refresh=%lld allocs=%lld (%.3f MB)\n",
               why, h.key, int(sizeof(R)), h.nG, h.nMem, h.nS, s.nCalls, s.nDevice, s.nRefresh, s.nAlloc, s.bytes / 1e6);
}
void report_entry(const Entry& e, const char* why) {
  if (e.d) report_one(*e.d, why);
  if (e.f) report_one(*e.f, why);
}

template <class R>
std::unique_ptr<Handle<R>>& slot(Entry& e);
template <>
std::unique_ptr<Handle<double>>& slot<double>(Entry& e) { return e.d; }
template <>
std::unique_ptr<Handle<float>>& slot<float>(Entry& e) { return e.f; }

template <class R>
Handle<R>& get(const void* key) {
  Registry& r = registry();
  std::lock_guard<std::mutex> lock(r.mu);
  if (!r.hook) {
    r.hook = true;
    Kokkos::push_finalize_hook([] {
      Registry& rr = registry();
      std::lock_guard<std::mutex> l(rr.mu);
      if (config().profile)
        for (auto& kv : rr.map) report_entry(kv.second, "finalize");
      rr.map.clear();  // Views must die before Kokkos::finalize
    });
  }
  auto it = r.map.find(key);
  if (it == r.map.end()) {
    if (r.map.size() >= config().maxHandles) {
      auto lru = r.map.begin();
      for (auto i = r.map.begin(); i != r.map.end(); ++i)
        if (i->second.lastUse < lru->second.lastUse) lru = i;
      if (config().profile) report_entry(lru->second, "evicted");
      r.map.erase(lru);
    }
    it = r.map.emplace(key, Entry{}).first;
  }
  it->second.lastUse = ++r.clock;
  auto& p = slot<R>(it->second);
  if (!p) {
    p = std::make_unique<Handle<R>>();
    p->key = key;
  }
  return *p;
}

int current_mode() {
  if (g_mode_override >= 0) return g_mode_override;
  const Config& c = config();
  return c.mode >= 0 ? c.mode : static_cast<int>(ofk::mode());
}
long long current_nmin() { return g_nmin_override >= 0 ? g_nmin_override : config().nMin; }

void announce() {
  static std::once_flag once;
  std::call_once(once, [] {
    const Config& c = config();
    const long long nmin = current_nmin();
    // host threads are known only once Kokkos is up; serial calls (below) do not start it
    const std::string thr = Kokkos::is_initialized()
                                ? std::to_string(Kokkos::DefaultHostExecutionSpace().concurrency())
                                : std::string("- (Kokkos not started by gs-influence: serial calls)");
    std::printf("[ofk_gs] gs-influence: mode=%s%s host threads=%s host loop %s device path %s (%s)\n",
                ofk::mode_name(static_cast<ofk::Mode>(current_mode())), c.mode >= 0 ? " (OFK_GS_MODE)" : "",
                thr.c_str(),
                c.parMinSet ? ("parallel_for from " + std::to_string(c.parMin) + " pairs").c_str() : "serial",
                nmin > 0 ? ("from " + std::to_string(nmin) + " points").c_str() : "off", DevSpace::name());
    std::fflush(stdout);
  });
}

// Serial calls without Kokkos, the handle or the shadow tables (the tower's GPU-host fix, 2026-12-11): the node
// tables and strike flags go to a per-thread scratch and the member tables are read from the caller's arrays (the
// handle path reads memcpy copies of the same arrays, so the values and the arithmetic are the same). Cases whose GS
// calls are all serial (the default) then never start Kokkos (no CUDA context on a CUDA build), as with OFK_GS=fortran.
template <class T>
std::vector<T>& scratch() {
  thread_local std::vector<T> s;
  return s;
}

// Structure of the member tables (the pin reads out of bounds where these fail): offsets start at 0 and do not
// decrease, node indices >= 1; also the shortest member and the largest index.
struct TableCheck {
  bool valid = false, shortMember = false;
  int maxIdx = 0;
};
inline TableCheck check_tables(int nMem, const int* off, const int* idx) {
  TableCheck c;
  const int nS = nMem > 0 ? off[nMem] : 0;
  bool ok = off[0] == 0;
  for (int m = 0; m < nMem && ok; ++m) {
    if (off[m + 1] < off[m]) ok = false;
    if (off[m + 1] - off[m] < 2) c.shortMember = true;
  }
  for (int s = 0; s < nS && ok; ++s) {
    if (idx[s] < 1) ok = false;
    c.maxIdx = std::max(c.maxIdx, idx[s]);
  }
  c.valid = ok;
  return c;
}

// The member tables: compared by content against the handle's shadow on every call (A7).
template <class R>
void sync_params(Handle<R>& h, int nG, int nMem, const int* off, const int* idx, const R* Rm, const R* Cd,
                 const R* TI) {
  const int nS = nMem > 0 ? off[nMem] : 0;
  const std::size_t bo = std::size_t(nMem + 1) * sizeof(int), bi = std::size_t(nS) * sizeof(int),
                    br = std::size_t(nS) * sizeof(R);
  bool same = h.nMem == nMem && h.nS == nS;
  if (same) same = !std::memcmp(h.off.data(), off, bo);
  if (same && bi) same = !std::memcmp(h.idx.data(), idx, bi);
  if (same && br)
    same = !std::memcmp(h.Rm.data(), Rm, br) && !std::memcmp(h.Cd.data(), Cd, br) && !std::memcmp(h.TI.data(), TI, br);
  if (!same) {
    ensure(h, h.off, std::size_t(nMem) + 1, "ofk_gs_off");
    ensure(h, h.idx, std::size_t(nS), "ofk_gs_idx");
    ensure(h, h.Rm, std::size_t(nS), "ofk_gs_R");
    ensure(h, h.Cd, std::size_t(nS), "ofk_gs_Cd");
    ensure(h, h.TI, std::size_t(nS), "ofk_gs_TI");
    std::memcpy(h.off.data(), off, bo);
    if (bi) std::memcpy(h.idx.data(), idx, bi);
    if (br) {
      std::memcpy(h.Rm.data(), Rm, br);
      std::memcpy(h.Cd.data(), Cd, br);
      std::memcpy(h.TI.data(), TI, br);
    }
    h.nMem = nMem;
    h.nS = nS;
    // structure checks, once per table content
    const TableCheck tc = check_tables(nMem, off, idx);
    h.valid = tc.valid;
    h.shortMember = tc.shortMember;
    h.maxIdx = tc.maxIdx;
    h.devStale = true;
    h.st.nRefresh++;
  }
  if (h.nG != nG) {
    ensure(h, h.P, 3 * std::size_t(nG), "ofk_gs_P");
    ensure(h, h.Vr, 3 * std::size_t(nG), "ofk_gs_Vr");
    h.nG = nG;
  }
}

template <class T, class V>
void to_dev(V& dst, const T* src, std::size_t n) {
  if (!n) return;
  Kokkos::deep_copy(Kokkos::subview(dst, std::make_pair(std::size_t(0), n)), UV<const T>(src, n));
}
template <class T, class V>
void to_host(T* dst, const V& src, std::size_t n) {
  if (!n) return;
  Kokkos::deep_copy(UV<T>(dst, n), Kokkos::subview(src, std::make_pair(std::size_t(0), n)));
}

template <class R>
GS<R> prepare_call(Handle<R>& h, bool strictMode, int nG, const R* pos, const double* disp, const R* ginfl,
                   const R* gvel) {
  if (strictMode) strict::prepare(nG, pos, disp, ginfl, gvel, h.P.data(), h.Vr.data());
  else fast::prepare(nG, pos, disp, ginfl, gvel, h.P.data(), h.Vr.data());
  GS<R> g;
  g.nG = nG;
  g.nMem = h.nMem;
  g.off = h.off.data();
  g.idx = h.idx.data();
  g.Rm = h.Rm.data();
  g.Cd = h.Cd.data();
  g.TI = h.TI.data();
  g.P = h.P.data();
  g.Pos = pos;
  g.Disp = disp;
  g.Vr = h.Vr.data();
  return g;
}

template <class R>
int infl(const void* key, int nG, int nMem, const int* off, const int* idx, const R* Rm, const R* Cd, const R* TI,
         const R* pos, const double* disp, const R* ginfl, const R* gvel, int potent, int shadow, const R* consts,
         int n, const R* pts, R* inflow, R* clr, int* first) {
  *first = 0;
  if (n <= 0) return 0;
  if (nMem < 0 || nG < 0) return -2;
  const bool strictMode = current_mode() == static_cast<int>(ofk::Mode::strict);
  // dispatch (P4, Q6 rule): the device path from OFK_GS_NMIN points; parallel_for (host) only if OFK_GS_PAR_MIN is
  // set or a test forces the threshold (ofk_gs_set_variant), from par_min point x member-slot pairs. Everything else
  // is the serial loop, without Kokkos and the handle.
  const long long nmin = current_nmin();
  const bool forced = g_par_override >= 0;
  const long long parMin = forced ? g_par_override : config().parMin;
  const bool device = nmin > 0 && n >= nmin;
  const int nS0 = nMem > 0 ? off[nMem] : 0;
  const bool parSize = (forced || config().parMinSet) &&
                       static_cast<long long>(n) * static_cast<long long>(std::max(nS0, 1)) >= parMin;
  if (!device && !parSize) {  // serial, no Kokkos (see scratch())
    announce();
    if (nMem > 0) {
      const TableCheck tc = check_tables(nMem, off, idx);
      if (!tc.valid || tc.shortMember || tc.maxIdx > nG) return -2;
    }
    std::vector<R>& s = scratch<R>();
    const std::size_t g3 = 3 * std::size_t(nG);
    if (s.size() < 2 * g3) s.resize(2 * g3);
    R *P = s.data(), *Vr = P + g3;
    std::vector<int>& fls = scratch<int>();
    if (fls.size() < std::size_t(n)) fls.resize(std::size_t(n));
    if (strictMode) strict::prepare(nG, pos, disp, ginfl, gvel, P, Vr);
    else fast::prepare(nG, pos, disp, ginfl, gvel, P, Vr);
    GS<R> g;
    g.nG = nG;
    g.nMem = nMem;
    g.off = off;
    g.idx = idx;
    g.Rm = Rm;
    g.Cd = Cd;
    g.TI = TI;
    g.P = P;
    g.Pos = pos;
    g.Disp = disp;
    g.Vr = Vr;
    g.potent = potent;
    g.shadow = shadow;
    g.c01 = consts[0];
    g.twoPi = consts[1];
    g.piBy2 = consts[2];
    int* fl = fls.data();
    if (strictMode) strict::run_host(g, n, pts, inflow, clr, fl, false);
    else fast::run_host(g, n, pts, inflow, clr, fl, false);
    for (int i = 0; i < n; ++i)
      if (fl[i]) {
        *first = i + 1;
        break;
      }
    return 0;
  }
  ofk::ensure_initialized();
  announce();
  Handle<R>& h = get<R>(key);
  sync_params(h, nG, nMem, off, idx, Rm, Cd, TI);
  if (nMem > 0 && (!h.valid || h.shortMember || h.maxIdx > nG)) return -2;
  GS<R> g = prepare_call(h, strictMode, nG, pos, disp, ginfl, gvel);
  g.potent = potent;
  g.shadow = shadow;
  g.c01 = consts[0];
  g.twoPi = consts[1];
  g.piBy2 = consts[2];
  ensure(h, h.fl, std::size_t(n), "ofk_gs_fl");
  h.st.nCalls++;
  if (device) {  // device path (DefaultExecutionSpace)
    h.st.nDevice++;
    const std::size_t g3 = 3 * std::size_t(nG), p3 = 3 * std::size_t(n), nS = std::size_t(h.nS);
    bool stale = h.devStale;
    stale |= ensure(h, h.doff, std::size_t(nMem) + 1, "ofk_gs_doff");
    stale |= ensure(h, h.didx, nS, "ofk_gs_didx");
    stale |= ensure(h, h.dRm, nS, "ofk_gs_dR");
    stale |= ensure(h, h.dCd, nS, "ofk_gs_dCd");
    stale |= ensure(h, h.dTI, nS, "ofk_gs_dTI");
    ensure(h, h.dP, g3, "ofk_gs_dP");
    ensure(h, h.dPos, g3, "ofk_gs_dPos");
    ensure(h, h.dVr, g3, "ofk_gs_dVr");
    ensure(h, h.dDisp, g3, "ofk_gs_dDisp");
    ensure(h, h.dPts, p3, "ofk_gs_dPts");
    ensure(h, h.dInf, p3, "ofk_gs_dInf");
    ensure(h, h.dClr, std::size_t(n), "ofk_gs_dClr");
    ensure(h, h.dfl, std::size_t(n), "ofk_gs_dfl");
    if (stale) {
      to_dev(h.doff, h.off.data(), std::size_t(nMem) + 1);
      to_dev(h.didx, h.idx.data(), nS);
      to_dev(h.dRm, h.Rm.data(), nS);
      to_dev(h.dCd, h.Cd.data(), nS);
      to_dev(h.dTI, h.TI.data(), nS);
      h.devStale = false;
    }
    to_dev(h.dP, h.P.data(), g3);
    to_dev(h.dPos, pos, g3);
    to_dev(h.dVr, h.Vr.data(), g3);
    to_dev(h.dDisp, disp, g3);
    to_dev(h.dPts, pts, p3);
    to_dev(h.dInf, static_cast<const R*>(inflow), p3);
    g.off = h.doff.data();
    g.idx = h.didx.data();
    g.Rm = h.dRm.data();
    g.Cd = h.dCd.data();
    g.TI = h.dTI.data();
    g.P = h.dP.data();
    g.Pos = h.dPos.data();
    g.Disp = h.dDisp.data();
    g.Vr = h.dVr.data();
    if (strictMode) strict::run_device(g, n, h.dPts.data(), h.dInf.data(), h.dClr.data(), h.dfl.data());
    else fast::run_device(g, n, h.dPts.data(), h.dInf.data(), h.dClr.data(), h.dfl.data());
    to_host(inflow, h.dInf, p3);
    to_host(clr, h.dClr, std::size_t(n));
    to_host(h.fl.data(), h.dfl, std::size_t(n));
  } else {
    // one host thread: the serial loop unless a test forces parallel_for
    const bool par = parSize && (forced || Kokkos::DefaultHostExecutionSpace().concurrency() > 1);
    if (strictMode) strict::run_host(g, n, pts, inflow, clr, h.fl.data(), par);
    else fast::run_host(g, n, pts, inflow, clr, h.fl.data(), par);
  }
  const int* fl = h.fl.data();
  for (int i = 0; i < n; ++i)
    if (fl[i]) {
      *first = i + 1;
      break;
    }
  return 0;
}

template <class R>
int load(const void* key, int nG, int nMem, const int* off, const int* idx, const R* Rm, const R* Cd, const R* TI,
         const R* pos, const double* disp, const R* ginfl, const R* gvel, R density, int nLoad, R* force) {
  if (nMem <= 0) return 0;
  if (nG < 0) return -2;
  // always serial: no Kokkos, no handle (see scratch()); the member tables are read from the caller's arrays
  (void)key;
  announce();
  const TableCheck tc = check_tables(nMem, off, idx);
  if (!tc.valid || tc.maxIdx > nG || tc.maxIdx > nLoad) return -2;
  const bool strictMode = current_mode() == static_cast<int>(ofk::Mode::strict);
  std::vector<R>& s = scratch<R>();
  const std::size_t g3 = 3 * std::size_t(nG);
  if (s.size() < 2 * g3) s.resize(2 * g3);
  R *P = s.data(), *Vr = P + g3;
  if (strictMode) strict::prepare(nG, pos, disp, ginfl, gvel, P, Vr);
  else fast::prepare(nG, pos, disp, ginfl, gvel, P, Vr);
  GS<R> g;
  g.nG = nG;
  g.nMem = nMem;
  g.off = off;
  g.idx = idx;
  g.Rm = Rm;
  g.Cd = Cd;
  g.TI = TI;
  g.P = P;
  g.Pos = pos;
  g.Disp = disp;
  g.Vr = Vr;
  if (strictMode) strict::load(g, density, force);
  else fast::load(g, density, force);
  return 0;
}

template <class R>
int stats(const void* key, long long* a, long long* r, long long* c, long long* d) {
  Registry& reg = registry();
  std::lock_guard<std::mutex> lock(reg.mu);
  auto it = reg.map.find(key);
  if (it == reg.map.end() || !slot<R>(it->second)) return 1;
  const Stats& s = slot<R>(it->second)->st;
  if (a) *a = s.nAlloc;
  if (r) *r = s.nRefresh;
  if (c) *c = s.nCalls;
  if (d) *d = s.nDevice;
  return 0;
}

}  // namespace
}  // namespace ofk_gs

#define OFK_GS_GUARD(body)                                          \
  try {                                                             \
    body                                                            \
  } catch (const std::exception& e) {                               \
    std::fprintf(stderr, "[ofk_gs] error: %s\n", e.what());         \
    return -1;                                                      \
  } catch (...) {                                                   \
    std::fprintf(stderr, "[ofk_gs] error: unknown exception\n");    \
    return -1;                                                      \
  }

extern "C" {

int ofk_gs_enabled(void) { return ofk_gs::config().enabled ? 1 : 0; }

int ofk_gs_infl_r8(const void* key, int nNodes, int nMem, const int* memOff, const int* nodeIdx, const double* R,
                   const double* Cd, const double* TI, const double* gsPos, const double* gsDisp,
                   const double* gsInflow, const double* gsVel, int gsPotent, int gsShadow, const double* consts,
                   int nPts, const double* pts, double* inflow, double* clr, int* firstStrike) {
  OFK_GS_GUARD(return ofk_gs::infl<double>(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow,
                                           gsVel, gsPotent, gsShadow, consts, nPts, pts, inflow, clr, firstStrike);)
}
int ofk_gs_infl_r4(const void* key, int nNodes, int nMem, const int* memOff, const int* nodeIdx, const float* R,
                   const float* Cd, const float* TI, const float* gsPos, const double* gsDisp, const float* gsInflow,
                   const float* gsVel, int gsPotent, int gsShadow, const float* consts, int nPts, const float* pts,
                   float* inflow, float* clr, int* firstStrike) {
  OFK_GS_GUARD(return ofk_gs::infl<float>(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow,
                                          gsVel, gsPotent, gsShadow, consts, nPts, pts, inflow, clr, firstStrike);)
}
int ofk_gs_load_r8(const void* key, int nNodes, int nMem, const int* memOff, const int* nodeIdx, const double* R,
                   const double* Cd, const double* TI, const double* gsPos, const double* gsDisp,
                   const double* gsInflow, const double* gsVel, double density, int nLoad, double* force) {
  OFK_GS_GUARD(return ofk_gs::load<double>(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow,
                                           gsVel, density, nLoad, force);)
}
int ofk_gs_load_r4(const void* key, int nNodes, int nMem, const int* memOff, const int* nodeIdx, const float* R,
                   const float* Cd, const float* TI, const float* gsPos, const double* gsDisp, const float* gsInflow,
                   const float* gsVel, float density, int nLoad, float* force) {
  OFK_GS_GUARD(return ofk_gs::load<float>(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow,
                                          gsVel, density, nLoad, force);)
}

void ofk_gs_free(const void* key) {
  ofk_gs::Registry& r = ofk_gs::registry();
  std::lock_guard<std::mutex> lock(r.mu);
  auto it = r.map.find(key);
  if (it == r.map.end()) return;
  if (ofk_gs::config().profile) ofk_gs::report_entry(it->second, "free");
  r.map.erase(it);
}

void ofk_gs_set_variant(int mode, long long parMin, long long nMin) {
  ofk_gs::g_mode_override = mode >= 0 ? mode : -1;
  ofk_gs::g_par_override = parMin >= 0 ? parMin : -1;
  ofk_gs::g_nmin_override = nMin >= 0 ? nMin : -1;
}

int ofk_gs_stats(const void* key, int rk, long long* nAlloc, long long* nRefresh, long long* nCalls,
                 long long* nDevice) {
  return rk == 4 ? ofk_gs::stats<float>(key, nAlloc, nRefresh, nCalls, nDevice)
                 : ofk_gs::stats<double>(key, nAlloc, nRefresh, nCalls, nDevice);
}

}  // extern "C"

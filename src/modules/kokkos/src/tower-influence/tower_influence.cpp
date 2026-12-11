// Unit tower-influence: per-instance handles, the C API, mode selection, the host serial/parallel_for
// threshold (P4) and the optional device path (OFK_TWR_NMIN). No physics here (tower_influence_body.hpp).
// C API and environment: tower_influence.hpp. Card: tests/tower-influence/unit.md.
#include "tower_influence.hpp"

#include "common/ofk_runtime.hpp"
#include "tower_influence_common.hpp"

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

namespace ofk_twr {
namespace {

struct Config {
  bool enabled = true;
  int mode = -1;  // -1: follow OFK_MODE
  long long parMin = 0, nMin = 0;
  bool parMinSet = false;  // OFK_TWR_PAR_MIN given: it then applies to the blade-node calls too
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
    if (const char* s = std::getenv("OFK_TWR")) r.enabled = std::strcmp(s, "fortran") != 0;
    if (const char* s = std::getenv("OFK_TWR_MODE")) {
      if (!std::strcmp(s, "strict")) r.mode = static_cast<int>(ofk::Mode::strict);
      else if (!std::strcmp(s, "fast")) r.mode = static_cast<int>(ofk::Mode::fast);
    }
    // P4: TwrInflArray calls (clr absent) use the serial loop below this many point x tower-node pairs
    // (nPts * nTwr) and parallel_for (host space) from it on. 8 threads, Xeon 8480+ (job 2715011): serial wins
    // at 192 pairs (2.49 vs 4.17 us), 384 pairs is break-even (4.34 vs 4.51 us), the first clear gain is at
    // 684 pairs (nT 12, n 57: 7.49 -> 5.24 us) and 800 (nT 50, n 16: 8.59 -> 6.92 us). Default 640, so that no
    // call opens an OpenMP region without a clear gain: regions cost 0.2-11 ms on the shared interactive_gpu
    // hosts (jobs 2718271, 2718350; tests/tower-influence/unit.md, shim phase, Q6).
    // TwrInfl calls (blade nodes, clr present) always use the serial loop, unless OFK_TWR_PAR_MIN is set or a
    // test forces the variant: the pin's TwrInfl has no OpenMP, and the gain is ~2 us per call (Q6).
    r.parMinSet = std::getenv("OFK_TWR_PAR_MIN") && *std::getenv("OFK_TWR_PAR_MIN");
    r.parMin = env_ll("OFK_TWR_PAR_MIN", 640);
    // Device path: off by default (decision #16); <= 0 means off.
    r.nMin = env_ll("OFK_TWR_NMIN", 0);
    if (const char* s = std::getenv("OFK_TWR_PROFILE")) r.profile = std::atoi(s) != 0;
    r.maxHandles = static_cast<std::size_t>(std::max<long long>(1, env_ll("OFK_TWR_MAX_HANDLES", 64)));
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
  int nT = -1, nE = -1;
  HV<R> D, Cd, TI;  // host shadow of p%TwrDiam/TwrCd/TwrTI (content-checked every call)
  HV<int> en;       // host shadow of the element table
  HV<R> P, Vr, O3;  // per-call node tables
  bool devStale = true;
  DV<R> dD, dCd, dTI, dP, dPos, dVr, dO3, dPts, dInf, dClr;
  DV<int> den;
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
  std::fprintf(stderr, "[ofk_twr] %s key=%p r%d: nTwr=%d nElem=%d calls=%lld device=%lld refresh=%lld allocs=%lld (%.3f MB)\n",
               why, h.key, int(sizeof(R)), h.nT, h.nE, s.nCalls, s.nDevice, s.nRefresh, s.nAlloc, s.bytes / 1e6);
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
long long current_par_min() { return g_par_override >= 0 ? g_par_override : config().parMin; }
long long current_nmin() { return g_nmin_override >= 0 ? g_nmin_override : config().nMin; }

void announce() {
  static std::once_flag once;
  std::call_once(once, [] {
    const Config& c = config();
    const long long nmin = current_nmin();
    // host threads are known only once Kokkos is up; serial calls (below) do not start it
    const std::string thr = Kokkos::is_initialized()
                                ? std::to_string(Kokkos::DefaultHostExecutionSpace().concurrency())
                                : std::string("- (Kokkos not started by tower-influence: serial calls)");
    std::printf("[ofk_twr] tower-influence: mode=%s%s host threads=%s par_min=%lld device path %s (%s)\n",
                ofk::mode_name(static_cast<ofk::Mode>(current_mode())), c.mode >= 0 ? " (OFK_TWR_MODE)" : "",
                thr.c_str(), current_par_min(),
                nmin > 0 ? ("from " + std::to_string(nmin) + " points").c_str() : "off", DevSpace::name());
    std::fflush(stdout);
  });
}

// Serial calls without Kokkos, the handle or the shadow tables (gpuhost brief, 2026-12-11): the node tables go to a
// per-thread scratch and the parameter tables are read from the caller's arrays (the handle path reads memcpy copies
// of the same arrays, so the values and the arithmetic are the same). On a CUDA build the first Kokkos call creates
// the CUDA context (a fixed cost per process); cases whose tower calls are all serial (blade nodes, SectAvg) then
// never pay it, as with OFK_TWR=fortran.
template <class R>
std::vector<R>& scratch() {
  thread_local std::vector<R> s;
  return s;
}

// The parameter tables: compared by content against the handle's shadow on every call (A7).
template <class R>
void sync_params(Handle<R>& h, int nT, int nE, const int* en, const R* D, const R* Cd, const R* TI) {
  const std::size_t bt = std::size_t(nT) * sizeof(R), be = std::size_t(2) * std::size_t(nE) * sizeof(int);
  bool same = h.nT == nT && h.nE == nE;
  if (same && bt) same = !std::memcmp(h.D.data(), D, bt) && !std::memcmp(h.Cd.data(), Cd, bt) && !std::memcmp(h.TI.data(), TI, bt);
  if (same && be) same = !std::memcmp(h.en.data(), en, be);
  if (same) return;
  ensure(h, h.D, nT, "ofk_twr_D");
  ensure(h, h.Cd, nT, "ofk_twr_Cd");
  ensure(h, h.TI, nT, "ofk_twr_TI");
  ensure(h, h.en, 2 * std::size_t(nE), "ofk_twr_en");
  ensure(h, h.P, 3 * std::size_t(nT), "ofk_twr_P");
  ensure(h, h.Vr, 3 * std::size_t(nT), "ofk_twr_Vr");
  ensure(h, h.O3, 3 * std::size_t(nT), "ofk_twr_O3");
  if (bt) {
    std::memcpy(h.D.data(), D, bt);
    std::memcpy(h.Cd.data(), Cd, bt);
    std::memcpy(h.TI.data(), TI, bt);
  }
  if (be) std::memcpy(h.en.data(), en, be);
  h.nT = nT;
  h.nE = nE;
  h.devStale = true;
  h.st.nRefresh++;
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
int infl(const void* key, int nT, int nE, const int* en, const R* pos, const double* disp, const double* ori3,
         const R* tinfl, const R* tvel, const R* D, const R* Cd, const R* TI, int potent, int shadow, const R* consts,
         int n, const R* pts, R* inflow, R* clr) {
  if (n <= 0) return 0;
  if (nT < 1) return -2;
  const bool strictMode = current_mode() == static_cast<int>(ofk::Mode::strict);
  Tower<R> t;
  t.nT = nT;
  t.nE = nE;
  t.potent = potent;
  t.shadow = shadow;
  t.c01 = consts[0];
  t.twoPi = consts[1];
  t.piBy2 = consts[2];
  // dispatch (P4, Q6): the device path from OFK_TWR_NMIN points; otherwise parallel_for (host) only for
  // TwrInflArray calls (clr absent) from par_min point x tower-node pairs, blade-node calls only if OFK_TWR_PAR_MIN
  // is set; a test may force the threshold (ofk_twr_set_variant). Everything else is the serial loop.
  const long long nmin = current_nmin();
  const bool forced = g_par_override >= 0;
  const bool device = nmin > 0 && n >= nmin;
  const bool parSize = (clr == nullptr || forced || config().parMinSet) &&
                       static_cast<long long>(n) * static_cast<long long>(nT) >= current_par_min();
  if (!device && !parSize) {  // serial, no Kokkos (see scratch())
    announce();
    std::vector<R>& s = scratch<R>();
    const std::size_t t3 = 3 * std::size_t(nT);
    if (s.size() < 3 * t3) s.resize(3 * t3);
    R *P = s.data(), *Vr = P + t3, *O3 = Vr + t3;
    if (strictMode) strict::prepare(nT, pos, disp, ori3, tinfl, tvel, P, Vr, O3);
    else fast::prepare(nT, pos, disp, ori3, tinfl, tvel, P, Vr, O3);
    t.en = en;
    t.P = P;
    t.Pos = pos;
    t.Disp = disp;
    t.Vr = Vr;
    t.O3 = O3;
    t.D = D;
    t.Cd = Cd;
    t.TI = TI;
    if (strictMode) strict::run_host(t, n, pts, inflow, clr, false);
    else fast::run_host(t, n, pts, inflow, clr, false);
    return 0;
  }
  ofk::ensure_initialized();
  announce();
  Handle<R>& h = get<R>(key);
  sync_params(h, nT, nE, en, D, Cd, TI);
  if (strictMode) strict::prepare(nT, pos, disp, ori3, tinfl, tvel, h.P.data(), h.Vr.data(), h.O3.data());
  else fast::prepare(nT, pos, disp, ori3, tinfl, tvel, h.P.data(), h.Vr.data(), h.O3.data());
  h.st.nCalls++;
  if (device) {  // device path (DefaultExecutionSpace)
    h.st.nDevice++;
    const std::size_t t3 = 3 * std::size_t(nT), p3 = 3 * std::size_t(n);
    bool stale = h.devStale;
    stale |= ensure(h, h.dD, nT, "ofk_twr_dD");
    stale |= ensure(h, h.dCd, nT, "ofk_twr_dCd");
    stale |= ensure(h, h.dTI, nT, "ofk_twr_dTI");
    stale |= ensure(h, h.den, 2 * std::size_t(nE), "ofk_twr_den");
    ensure(h, h.dP, t3, "ofk_twr_dP");
    ensure(h, h.dPos, t3, "ofk_twr_dPos");
    ensure(h, h.dVr, t3, "ofk_twr_dVr");
    ensure(h, h.dO3, t3, "ofk_twr_dO3");
    ensure(h, h.dDisp, t3, "ofk_twr_dDisp");
    ensure(h, h.dPts, p3, "ofk_twr_dPts");
    ensure(h, h.dInf, p3, "ofk_twr_dInf");
    if (clr) ensure(h, h.dClr, std::size_t(n), "ofk_twr_dClr");
    if (stale) {
      to_dev(h.dD, h.D.data(), nT);
      to_dev(h.dCd, h.Cd.data(), nT);
      to_dev(h.dTI, h.TI.data(), nT);
      to_dev(h.den, h.en.data(), 2 * std::size_t(nE));
      h.devStale = false;
    }
    to_dev(h.dP, h.P.data(), t3);
    to_dev(h.dPos, pos, t3);
    to_dev(h.dVr, h.Vr.data(), t3);
    to_dev(h.dO3, h.O3.data(), t3);
    to_dev(h.dDisp, disp, t3);
    to_dev(h.dPts, pts, p3);
    to_dev(h.dInf, static_cast<const R*>(inflow), p3);
    t.en = h.den.data();
    t.P = h.dP.data();
    t.Pos = h.dPos.data();
    t.Disp = h.dDisp.data();
    t.Vr = h.dVr.data();
    t.O3 = h.dO3.data();
    t.D = h.dD.data();
    t.Cd = h.dCd.data();
    t.TI = h.dTI.data();
    R* dclr = clr ? h.dClr.data() : nullptr;
    if (strictMode) strict::run_device(t, n, h.dPts.data(), h.dInf.data(), dclr);
    else fast::run_device(t, n, h.dPts.data(), h.dInf.data(), dclr);
    to_host(inflow, h.dInf, p3);
    if (clr) to_host(clr, h.dClr, std::size_t(n));
  } else {
    t.en = h.en.data();
    t.P = h.P.data();
    t.Pos = pos;
    t.Disp = disp;
    t.Vr = h.Vr.data();
    t.O3 = h.O3.data();
    t.D = h.D.data();
    t.Cd = h.Cd.data();
    t.TI = h.TI.data();
    // one host thread: always the serial loop (parallel_for costs ~8% there, job 2715273), unless a test forces it
    const bool par = parSize && (forced || Kokkos::DefaultHostExecutionSpace().concurrency() > 1);
    if (strictMode) strict::run_host(t, n, pts, inflow, clr, par);
    else fast::run_host(t, n, pts, inflow, clr, par);
  }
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
}  // namespace ofk_twr

#define OFK_TWR_GUARD(body)                                         \
  try {                                                             \
    body                                                            \
  } catch (const std::exception& e) {                               \
    std::fprintf(stderr, "[ofk_twr] error: %s\n", e.what());        \
    return -1;                                                      \
  } catch (...) {                                                   \
    std::fprintf(stderr, "[ofk_twr] error: unknown exception\n");   \
    return -1;                                                      \
  }

extern "C" {

int ofk_twr_enabled(void) { return ofk_twr::config().enabled ? 1 : 0; }

int ofk_twr_infl_r8(const void* key, int nTwr, int nElem, const int* elemNodes, const double* twrPos,
                    const double* twrDisp, const double* twrOri3, const double* twrInflow, const double* twrVel,
                    const double* twrDiam, const double* twrCd, const double* twrTI, int twrPotent, int twrShadow,
                    const double* consts, int nPts, const double* pts, double* inflow, double* clr) {
  OFK_TWR_GUARD(return ofk_twr::infl<double>(key, nTwr, nElem, elemNodes, twrPos, twrDisp, twrOri3, twrInflow, twrVel,
                                             twrDiam, twrCd, twrTI, twrPotent, twrShadow, consts, nPts, pts, inflow,
                                             clr);)
}
int ofk_twr_infl_r4(const void* key, int nTwr, int nElem, const int* elemNodes, const float* twrPos,
                    const double* twrDisp, const double* twrOri3, const float* twrInflow, const float* twrVel,
                    const float* twrDiam, const float* twrCd, const float* twrTI, int twrPotent, int twrShadow,
                    const float* consts, int nPts, const float* pts, float* inflow, float* clr) {
  OFK_TWR_GUARD(return ofk_twr::infl<float>(key, nTwr, nElem, elemNodes, twrPos, twrDisp, twrOri3, twrInflow, twrVel,
                                            twrDiam, twrCd, twrTI, twrPotent, twrShadow, consts, nPts, pts, inflow,
                                            clr);)
}

void ofk_twr_skew_r8(int n, double* inflow, const double* xhat) {
  if (ofk_twr::current_mode() == static_cast<int>(ofk::Mode::strict)) ofk_twr::strict::skew(n, inflow, xhat);
  else ofk_twr::fast::skew(n, inflow, xhat);
}
void ofk_twr_skew_r4(int n, float* inflow, const double* xhat) {
  if (ofk_twr::current_mode() == static_cast<int>(ofk::Mode::strict)) ofk_twr::strict::skew(n, inflow, xhat);
  else ofk_twr::fast::skew(n, inflow, xhat);
}

void ofk_twr_free(const void* key) {
  ofk_twr::Registry& r = ofk_twr::registry();
  std::lock_guard<std::mutex> lock(r.mu);
  auto it = r.map.find(key);
  if (it == r.map.end()) return;
  if (ofk_twr::config().profile) ofk_twr::report_entry(it->second, "free");
  r.map.erase(it);
}

void ofk_twr_set_variant(int mode, long long parMin, long long nMin) {
  ofk_twr::g_mode_override = mode >= 0 ? mode : -1;
  ofk_twr::g_par_override = parMin >= 0 ? parMin : -1;
  ofk_twr::g_nmin_override = nMin >= 0 ? nMin : -1;
}

int ofk_twr_stats(const void* key, int rk, long long* nAlloc, long long* nRefresh, long long* nCalls,
                  long long* nDevice) {
  return rk == 4 ? ofk_twr::stats<float>(key, nAlloc, nRefresh, nCalls, nDevice)
                 : ofk_twr::stats<double>(key, nAlloc, nRefresh, nCalls, nDevice);
}

}  // extern "C"

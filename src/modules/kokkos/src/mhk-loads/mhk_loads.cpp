// Unit mhk-loads: the C API, mode selection, argument checks and the optional device path (OFK_MHK_NMIN).
// No physics here (mhk_loads_body.hpp). C API: mhk_loads.hpp. Card: tests/mhk-loads/unit.md.
// Default path: serial host loops; it never starts Kokkos and keeps no state (no handle: the unit has no large
// constant tables, decision #16 "flat pack per call"). The device path (a correctness path, off by default) stages
// the call's arrays in a grow-only scratch guarded by a mutex and released by a Kokkos finalize hook.
#include "mhk_loads.hpp"

#include "common/ofk_runtime.hpp"
#include "mhk_loads_common.hpp"

#include <Kokkos_Core.hpp>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <mutex>
#include <string>
#include <vector>

namespace ofk_mhk {
namespace {

struct Config {
  bool enabled = true;
  int mode = -1;  // -1: follow OFK_MODE
  long long nMin = 0;
};

const Config& config() {
  static Config c = [] {
    Config r;
    if (const char* s = std::getenv("OFK_MHK")) r.enabled = std::strcmp(s, "fortran") != 0;
    if (const char* s = std::getenv("OFK_MHK_MODE")) {
      if (!std::strcmp(s, "strict")) r.mode = static_cast<int>(ofk::Mode::strict);
      else if (!std::strcmp(s, "fast")) r.mode = static_cast<int>(ofk::Mode::fast);
    }
    if (const char* s = std::getenv("OFK_MHK_NMIN")) r.nMin = (s && *s) ? std::atoll(s) : 0;  // <= 0: off
    return r;
  }();
  return c;
}

int g_mode_override = -1;
long long g_nmin_override = -1;
std::atomic<long long> g_device_calls{0};

int current_mode() {
  if (g_mode_override >= 0) return g_mode_override;
  const Config& c = config();
  return c.mode >= 0 ? c.mode : static_cast<int>(ofk::mode());
}
long long current_nmin() { return g_nmin_override >= 0 ? g_nmin_override : config().nMin; }
bool strict_mode() { return current_mode() == static_cast<int>(ofk::Mode::strict); }

using DevSpace = Kokkos::DefaultExecutionSpace;
using DevMem = DevSpace::memory_space;

void announce() {
  static std::once_flag once;
  std::call_once(once, [] {
    const Config& c = config();
    const long long nmin = current_nmin();
    std::printf("[ofk_mhk] mhk-loads: mode=%s%s host loop serial (Kokkos not started by mhk-loads) device path %s (%s)\n",
                ofk::mode_name(static_cast<ofk::Mode>(current_mode())), c.mode >= 0 ? " (OFK_MHK_MODE)" : "",
                nmin > 0 ? ("from " + std::to_string(nmin) + " nodes").c_str() : "off", DevSpace::name());
    std::fflush(stdout);
  });
}

bool use_device(int n) {
  const long long nmin = current_nmin();
  return nmin > 0 && n >= nmin;
}

// ---- device-path scratch (grow-only byte buffers by slot; never destroyed: no static-destruction race)
struct Scratch {
  std::mutex mu;
  std::vector<Kokkos::View<char*, DevMem>> buf;
  bool hook = false;
};
Scratch& scratch() {
  static Scratch* s = new Scratch;
  return *s;
}
template <class T>
T* dbuf(Scratch& s, std::size_t slot, std::size_t n) {
  const std::size_t bytes = std::max<std::size_t>(n, 1) * sizeof(T);
  if (s.buf.size() <= slot) s.buf.resize(slot + 1);
  if (s.buf[slot].extent(0) < bytes)
    s.buf[slot] = Kokkos::View<char*, DevMem>(Kokkos::view_alloc(Kokkos::WithoutInitializing, std::string("ofk_mhk")), bytes);
  return reinterpret_cast<T*>(s.buf[slot].data());
}
template <class T>
void to_dev(T* d, const T* h, std::size_t n) {
  if (n == 0) return;
  Kokkos::deep_copy(Kokkos::View<T*, DevMem, Kokkos::MemoryTraits<Kokkos::Unmanaged>>(d, n),
                    Kokkos::View<const T*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>(h, n));
}
template <class T>
void to_host(T* h, const T* d, std::size_t n) {
  if (n == 0) return;
  Kokkos::deep_copy(Kokkos::View<T*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>(h, n),
                    Kokkos::View<const T*, DevMem, Kokkos::MemoryTraits<Kokkos::Unmanaged>>(d, n));
}
// Staging helper of one device call: up() copies an input, out() reserves an output, all under the lock.
struct Stage {
  Scratch& s;
  std::lock_guard<std::mutex> lock;
  std::size_t slot = 0;
  Stage() : s(scratch()), lock(s.mu) {
    ofk::ensure_initialized();
    if (!s.hook) {
      Kokkos::push_finalize_hook([] { scratch().buf.clear(); });
      s.hook = true;
    }
    g_device_calls++;
  }
  template <class T>
  const T* up(const T* h, std::size_t n) {
    T* d = dbuf<T>(s, slot++, n);
    to_dev(d, h, n);
    return d;
  }
  template <class T>
  T* out(std::size_t n) { return dbuf<T>(s, slot++, n); }
};

template <class R>
Consts<R> consts(const R* c) {
  Consts<R> k;
  k.msl = c[0]; k.wd = c[1]; k.rho = c[2]; k.g = c[3]; k.pi = c[4];
  return k;
}

template <class R>
int check(int rule, int n, int mhk, const R* pos, const double* disp, const R* c) {
  if (n < 0 || (rule != 1 && rule != 2)) return -2;
  return first_bad(rule, n, mhk, pos, disp, c[0], c[1]);
}

template <class R>
int blade(int n, const R* pos, const double* disp, const double* O, const R* cenBn, const R* cenBt, const R* taper,
          const R* rad, const R* dl, const R* ax, const R* c, R* ptF, R* ptM, R* root) {
  if (n < 2) return -2;
  announce();
  if (const int bad = first_bad(1, n, 0, pos, disp, c[0], c[1])) return bad;
  Body<R> b;
  b.n = n; b.c = consts(c);
  if (!use_device(n)) {
    b.pos = pos; b.disp = disp; b.O = O; b.cenBn = cenBn; b.cenBt = cenBt; b.taper = taper; b.rad = rad; b.dl = dl; b.ax = ax;
    if (strict_mode()) strict::blade_host(b, ptF, ptM, root);
    else fast::blade_host(b, ptF, ptM, root);
    return 0;
  }
  Stage st;
  const std::size_t n3 = 3 * std::size_t(n), nn = std::size_t(n);
  b.pos = st.up(pos, n3); b.disp = st.up(disp, n3); b.O = st.up(O, 3 * n3);
  b.cenBn = st.up(cenBn, nn); b.cenBt = st.up(cenBt, nn); b.taper = st.up(taper, nn); b.rad = st.up(rad, nn);
  b.dl = st.up(dl, nn); b.ax = st.up(ax, nn);
  R* dF = st.out<R>(n3);
  R* dM = st.out<R>(n3);
  R* dR = st.out<R>(9);
  if (strict_mode()) strict::blade_device(b, dF, dM, dR);
  else fast::blade_device(b, dF, dM, dR);
  to_host(ptF, dF, n3);
  to_host(ptM, dM, n3);
  to_host(root, dR, 9);
  return 0;
}

template <class R>
int tower(int n, int mhk, const R* pos, const double* disp, const R* taper, const R* rad, const R* dl, const R* ax,
          const R* c, R* ptF, R* ptM, R* top) {
  if (n < 0) return -2;
  announce();
  if (const int bad = first_bad(2, n, mhk, pos, disp, c[0], c[1])) return bad;
  for (int i = 0; i < 9; ++i) top[i] = R(0);  // TwrforceBtop, TwrmomentBtop, Twrpostop = 0 (:2756-2758)
  if (n == 0) return 0;
  Body<R> b;
  b.n = n; b.mhk = mhk; b.c = consts(c);
  if (!use_device(n)) {
    b.pos = pos; b.disp = disp; b.taper = taper; b.rad = rad; b.dl = dl; b.ax = ax;
    if (strict_mode()) strict::tower_host(b, ptF, ptM, top);
    else fast::tower_host(b, ptF, ptM, top);
    return 0;
  }
  Stage st;
  const std::size_t n3 = 3 * std::size_t(n), nn = std::size_t(n);
  b.pos = st.up(pos, n3); b.disp = st.up(disp, n3);
  b.taper = st.up(taper, nn); b.rad = st.up(rad, nn); b.dl = st.up(dl, nn); b.ax = st.up(ax, nn);
  R* dF = st.out<R>(n3);
  R* dM = st.out<R>(n3);
  R* dT = const_cast<R*>(st.up(static_cast<const R*>(top), 9));
  if (strict_mode()) strict::tower_device(b, dF, dM, dT);
  else fast::tower_device(b, dF, dM, dT);
  to_host(ptF, dF, n3);
  to_host(ptM, dM, n3);
  to_host(top, dT, 9);
  return 0;
}

template <class R>
int hub(int nBl, R vol, R cenBx, const R* pos, const double* disp, const double* O, const R* root, const R* c, R* fm) {
  if (nBl < 0) return -2;
  announce();
  if (vol == R(0)) {  // :2979-2981: HubFBtmp = HubMBtmp = 0, no check
    for (int i = 0; i < 6; ++i) fm[i] = R(0);
    return 0;
  }
  if (first_bad(1, 1, 0, pos, disp, c[0], c[1])) return 1;
  if (strict_mode()) strict::hub(nBl, vol, cenBx, pos, disp, O, root, consts(c), fm);
  else fast::hub(nBl, vol, cenBx, pos, disp, O, root, consts(c), fm);
  return 0;
}

template <class R>
int nacelle(R vol, const R* cenB, const R* pos, const double* disp, const double* O, const R* top, const R* c, R* fm) {
  announce();
  if (vol == R(0)) {  // :3032-3034
    for (int i = 0; i < 6; ++i) fm[i] = R(0);
    return 0;
  }
  if (first_bad(1, 1, 0, pos, disp, c[0], c[1])) return 1;
  if (strict_mode()) strict::nacelle(vol, cenB, pos, disp, O, top, consts(c), fm);
  else fast::nacelle(vol, cenB, pos, disp, O, top, consts(c), fm);
  return 0;
}

template <class R>
int store(int op, int n, const R* sF, const R* sM, R* dF, R* dM) {
  if (n < 0 || (op != OFK_MHK_ADD && op != OFK_MHK_SET)) return -2;
  const std::size_t n3 = 3 * std::size_t(n);
  if (op == OFK_MHK_ADD) {
    for (std::size_t i = 0; i < n3; ++i) dF[i] = dF[i] + sF[i];
    for (std::size_t i = 0; i < n3; ++i) dM[i] = dM[i] + sM[i];
  } else {
    for (std::size_t i = 0; i < n3; ++i) dF[i] = sF[i];
    for (std::size_t i = 0; i < n3; ++i) dM[i] = sM[i];
  }
  return 0;
}

template <class R>
int am_blade(int op, int libFma, int n, const double* O, const R* aF, const R* aB, const R* alpha, const R* cIN, const R* cIT,
             const R* cAN, const R* cAT, const R* cAM, R* FI, R* FA, R* MA, R* yF, R* yM) {
  if (op != OFK_MHK_ADD || n < 0 || libFma < 0 || libFma > 2) return -2;  // the pin always ADDS into y%BladeLoad (:3159-3164)
  if (n == 0) return 0;
  announce();
  AmBody<R> a;
  a.n = n;
  a.tfma = libFma;
  if (!use_device(n)) {
    a.O = O; a.aF = aF; a.aB = aB; a.alpha = alpha; a.cIN = cIN; a.cIT = cIT; a.cAN = cAN; a.cAT = cAT; a.cAM = cAM;
    if (strict_mode()) strict::am_blade_host(a, FI, FA, MA, yF, yM);
    else fast::am_blade_host(a, FI, FA, MA, yF, yM);
    return 0;
  }
  Stage st;
  const std::size_t n3 = 3 * std::size_t(n), nn = std::size_t(n);
  a.O = st.up(O, 3 * n3); a.aF = st.up(aF, n3); a.aB = st.up(aB, n3); a.alpha = st.up(alpha, n3);
  a.cIN = st.up(cIN, nn); a.cIT = st.up(cIT, nn); a.cAN = st.up(cAN, nn); a.cAT = st.up(cAT, nn); a.cAM = st.up(cAM, nn);
  R* dFI = st.out<R>(n3);
  R* dFA = st.out<R>(n3);
  R* dMA = st.out<R>(n3);
  R* dyF = const_cast<R*>(st.up(static_cast<const R*>(yF), n3));
  R* dyM = const_cast<R*>(st.up(static_cast<const R*>(yM), n3));
  if (strict_mode()) strict::am_blade_device(a, dFI, dFA, dMA, dyF, dyM);
  else fast::am_blade_device(a, dFI, dFA, dMA, dyF, dyM);
  to_host(FI, dFI, n3); to_host(FA, dFA, n3); to_host(MA, dMA, n3); to_host(yF, dyF, n3); to_host(yM, dyM, n3);
  return 0;
}

template <class R>
int am_tower(int op, int libFma, int n, const double* O, const R* aF, const R* aB, const R* cIT, const R* cAT, R* FI, R* FA, R* yF) {
  if (op != OFK_MHK_ADD || n < 0 || libFma < 0 || libFma > 2) return -2;  // the pin always ADDS into y%TowerLoad%Force (:3194-3196)
  if (n == 0) return 0;
  announce();
  AmBody<R> a;
  a.n = n;
  a.tfma = libFma;
  if (!use_device(n)) {
    a.O = O; a.aF = aF; a.aB = aB; a.cIT = cIT; a.cAT = cAT;
    if (strict_mode()) strict::am_tower_host(a, FI, FA, yF);
    else fast::am_tower_host(a, FI, FA, yF);
    return 0;
  }
  Stage st;
  const std::size_t n3 = 3 * std::size_t(n), nn = std::size_t(n);
  a.O = st.up(O, 3 * n3); a.aF = st.up(aF, n3); a.aB = st.up(aB, n3); a.cIT = st.up(cIT, nn); a.cAT = st.up(cAT, nn);
  R* dFI = st.out<R>(n3);
  R* dFA = st.out<R>(n3);
  R* dyF = const_cast<R*>(st.up(static_cast<const R*>(yF), n3));
  if (strict_mode()) strict::am_tower_device(a, dFI, dFA, dyF);
  else fast::am_tower_device(a, dFI, dFA, dyF);
  to_host(FI, dFI, n3); to_host(FA, dFA, n3); to_host(yF, dyF, n3);
  return 0;
}

}  // namespace
}  // namespace ofk_mhk

#define OFK_MHK_GUARD(body)                                         \
  try {                                                             \
    body                                                            \
  } catch (const std::exception& e) {                               \
    std::fprintf(stderr, "[ofk_mhk] error: %s\n", e.what());        \
    return -1;                                                      \
  } catch (...) {                                                   \
    std::fprintf(stderr, "[ofk_mhk] error: unknown exception\n");   \
    return -1;                                                      \
  }

extern "C" {

int ofk_mhk_enabled(void) { return ofk_mhk::config().enabled ? 1 : 0; }

int ofk_mhk_check_r8(int rule, int n, int mhk, const double* pos, const double* disp, const double* c) {
  return ofk_mhk::check<double>(rule, n, mhk, pos, disp, c);
}
int ofk_mhk_check_r4(int rule, int n, int mhk, const float* pos, const double* disp, const float* c) {
  return ofk_mhk::check<float>(rule, n, mhk, pos, disp, c);
}

int ofk_mhk_buoy_blade_r8(int n, const double* pos, const double* disp, const double* orient, const double* cenBn,
                          const double* cenBt, const double* taper, const double* rad, const double* dl,
                          const double* axCent, const double* c, double* ptF, double* ptM, double* root) {
  OFK_MHK_GUARD(return ofk_mhk::blade<double>(n, pos, disp, orient, cenBn, cenBt, taper, rad, dl, axCent, c, ptF, ptM, root);)
}
int ofk_mhk_buoy_blade_r4(int n, const float* pos, const double* disp, const double* orient, const float* cenBn,
                          const float* cenBt, const float* taper, const float* rad, const float* dl,
                          const float* axCent, const float* c, float* ptF, float* ptM, float* root) {
  OFK_MHK_GUARD(return ofk_mhk::blade<float>(n, pos, disp, orient, cenBn, cenBt, taper, rad, dl, axCent, c, ptF, ptM, root);)
}
int ofk_mhk_buoy_tower_r8(int n, int mhk, const double* pos, const double* disp, const double* taper,
                          const double* rad, const double* dl, const double* axCent, const double* c, double* ptF,
                          double* ptM, double* top) {
  OFK_MHK_GUARD(return ofk_mhk::tower<double>(n, mhk, pos, disp, taper, rad, dl, axCent, c, ptF, ptM, top);)
}
int ofk_mhk_buoy_tower_r4(int n, int mhk, const float* pos, const double* disp, const float* taper, const float* rad,
                          const float* dl, const float* axCent, const float* c, float* ptF, float* ptM, float* top) {
  OFK_MHK_GUARD(return ofk_mhk::tower<float>(n, mhk, pos, disp, taper, rad, dl, axCent, c, ptF, ptM, top);)
}
int ofk_mhk_buoy_hub_r8(int nBl, double vol, double cenBx, const double* pos, const double* disp,
                        const double* orient, const double* root, const double* c, double* fm) {
  OFK_MHK_GUARD(return ofk_mhk::hub<double>(nBl, vol, cenBx, pos, disp, orient, root, c, fm);)
}
int ofk_mhk_buoy_hub_r4(int nBl, float vol, float cenBx, const float* pos, const double* disp, const double* orient,
                        const float* root, const float* c, float* fm) {
  OFK_MHK_GUARD(return ofk_mhk::hub<float>(nBl, vol, cenBx, pos, disp, orient, root, c, fm);)
}
int ofk_mhk_buoy_nacelle_r8(double vol, const double* cenB, const double* pos, const double* disp,
                            const double* orient, const double* top, const double* c, double* fm) {
  OFK_MHK_GUARD(return ofk_mhk::nacelle<double>(vol, cenB, pos, disp, orient, top, c, fm);)
}
int ofk_mhk_buoy_nacelle_r4(float vol, const float* cenB, const float* pos, const double* disp, const double* orient,
                            const float* top, const float* c, float* fm) {
  OFK_MHK_GUARD(return ofk_mhk::nacelle<float>(vol, cenB, pos, disp, orient, top, c, fm);)
}
int ofk_mhk_store_r8(int op, int n, const double* srcF, const double* srcM, double* dstF, double* dstM) {
  return ofk_mhk::store<double>(op, n, srcF, srcM, dstF, dstM);
}
int ofk_mhk_store_r4(int op, int n, const float* srcF, const float* srcM, float* dstF, float* dstM) {
  return ofk_mhk::store<float>(op, n, srcF, srcM, dstF, dstM);
}
int ofk_mhk_am_blade_r8(int op, int libFma, int n, const double* orient, const double* inflowAcc, const double* transAcc,
                        const double* rotAcc, const double* cIN, const double* cIT, const double* cAN,
                        const double* cAT, const double* cAM, double* FI, double* FA, double* MA, double* yF,
                        double* yM) {
  OFK_MHK_GUARD(return ofk_mhk::am_blade<double>(op, libFma, n, orient, inflowAcc, transAcc, rotAcc, cIN, cIT, cAN, cAT, cAM, FI, FA, MA, yF, yM);)
}
int ofk_mhk_am_blade_r4(int op, int libFma, int n, const double* orient, const float* inflowAcc, const float* transAcc,
                        const float* rotAcc, const float* cIN, const float* cIT, const float* cAN, const float* cAT,
                        const float* cAM, float* FI, float* FA, float* MA, float* yF, float* yM) {
  OFK_MHK_GUARD(return ofk_mhk::am_blade<float>(op, libFma, n, orient, inflowAcc, transAcc, rotAcc, cIN, cIT, cAN, cAT, cAM, FI, FA, MA, yF, yM);)
}
int ofk_mhk_am_tower_r8(int op, int libFma, int n, const double* orient, const double* inflowAcc, const double* transAcc,
                        const double* cIT, const double* cAT, double* FI, double* FA, double* yF) {
  OFK_MHK_GUARD(return ofk_mhk::am_tower<double>(op, libFma, n, orient, inflowAcc, transAcc, cIT, cAT, FI, FA, yF);)
}
int ofk_mhk_am_tower_r4(int op, int libFma, int n, const double* orient, const float* inflowAcc, const float* transAcc,
                        const float* cIT, const float* cAT, float* FI, float* FA, float* yF) {
  OFK_MHK_GUARD(return ofk_mhk::am_tower<float>(op, libFma, n, orient, inflowAcc, transAcc, cIT, cAT, FI, FA, yF);)
}

void ofk_mhk_set_variant(int mode, long long nMin) {
  ofk_mhk::g_mode_override = mode >= 0 ? mode : -1;
  ofk_mhk::g_nmin_override = nMin >= 0 ? nMin : -1;
}
long long ofk_mhk_stats(void) { return ofk_mhk::g_device_calls.load(); }

}  // extern "C"

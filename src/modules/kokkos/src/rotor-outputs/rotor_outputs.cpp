// Unit rotor-outputs: the C API, mode selection, argument checks and the optional device path (OFK_RO_NMIN).
// No physics here (rotor_outputs_body.hpp). C API: rotor_outputs.hpp. Card: tests/rotor-outputs/unit.md.
// Default path: serial host loops; it never starts Kokkos and keeps no state (no handle: the unit has no constant
// tables, decision #16 "flat pack per call"). The device path (a correctness path, off by default; bemt, fvw, twr
// only) stages the call's arrays in a grow-only scratch guarded by a mutex and released by a Kokkos finalize hook.
#include "rotor_outputs.hpp"

#include "common/ofk_runtime.hpp"
#include "rotor_outputs_common.hpp"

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

namespace ofk_ro {
namespace {

struct Config {
  bool enabled = true;
  int mode = -1;  // -1: follow OFK_MODE
  long long nMin = 0;
};

const Config& config() {
  static Config c = [] {
    Config r;
    if (const char* s = std::getenv("OFK_RO")) r.enabled = std::strcmp(s, "fortran") != 0;
    if (const char* s = std::getenv("OFK_RO_MODE")) {
      if (!std::strcmp(s, "strict")) r.mode = static_cast<int>(ofk::Mode::strict);
      else if (!std::strcmp(s, "fast")) r.mode = static_cast<int>(ofk::Mode::fast);
    }
    if (const char* s = std::getenv("OFK_RO_NMIN")) r.nMin = (s && *s) ? std::atoll(s) : 0;  // <= 0: off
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
    std::printf("[ofk_ro] rotor-outputs: mode=%s%s host loop serial (Kokkos not started by rotor-outputs) device path %s (%s)\n",
                ofk::mode_name(static_cast<ofk::Mode>(current_mode())), c.mode >= 0 ? " (OFK_RO_MODE)" : "",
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
    s.buf[slot] = Kokkos::View<char*, DevMem>(Kokkos::view_alloc(Kokkos::WithoutInitializing, std::string("ofk_ro")), bytes);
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
// Staging of one device call: up() copies an input, out() reserves an output (copied back by back()), under the lock.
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
    if (!h) return nullptr;
    T* d = dbuf<T>(s, slot++, n);
    to_dev(d, h, n);
    return d;
  }
  template <class T>
  T* out(std::size_t n) { return dbuf<T>(s, slot++, n); }
};

template <class R>
int bemt(int op, int n, int bem2D, R rho, const R* aoa, const R* cl, const R* cd, const R* cm, const R* vrel,
         const R* cx, const R* cy, const R* cz, const R* cmx, const R* cmy, const R* cmz, const R* chord,
         const double* oA, const double* O, R* M, R* X, R* Y, R* Z, R* Mx, R* My, R* Mz, R* yF, R* yM) {
  if (op != OFK_RO_SET || n < 0) return -2;  // the pin overwrites y%BladeLoad (:4348-4354)
  if (n == 0) return 0;
  announce();
  BemtArgs<R> a;
  a.n = n; a.bem2D = bem2D ? 1 : 0; a.rho = rho;
  if (!use_device(n)) {
    a.aoa = aoa; a.cl = cl; a.cd = cd; a.cm = cm; a.vrel = vrel; a.cx = cx; a.cy = cy; a.cz = cz;
    a.cmx = cmx; a.cmy = cmy; a.cmz = cmz; a.chord = chord; a.oA = oA; a.O = O;
    a.M = M; a.X = X; a.Y = Y; a.Z = Z; a.Mx = Mx; a.My = My; a.Mz = Mz; a.yF = yF; a.yM = yM;
    if (strict_mode()) strict::bemt_host(a);
    else fast::bemt_host(a);
    return 0;
  }
  Stage st;
  const std::size_t nn = std::size_t(n), n3 = 3 * nn;
  a.aoa = st.up(aoa, nn); a.cl = st.up(cl, nn); a.cd = st.up(cd, nn); a.cm = st.up(cm, nn); a.vrel = st.up(vrel, nn);
  a.cx = st.up(cx, nn); a.cy = st.up(cy, nn); a.cz = st.up(cz, nn); a.cmx = st.up(cmx, nn); a.cmy = st.up(cmy, nn);
  a.cmz = st.up(cmz, nn); a.chord = st.up(chord, nn);
  a.oA = a.bem2D ? st.up(oA, 3 * n3) : nullptr;
  a.O = a.bem2D ? nullptr : st.up(O, 3 * n3);
  R* const out[7] = {M, X, Y, Z, Mx, My, Mz};
  R* dOut[7];
  for (int i = 0; i < 7; ++i) dOut[i] = st.out<R>(nn);
  a.M = dOut[0]; a.X = dOut[1]; a.Y = dOut[2]; a.Z = dOut[3]; a.Mx = dOut[4]; a.My = dOut[5]; a.Mz = dOut[6];
  a.yF = st.out<R>(n3); a.yM = st.out<R>(n3);
  if (strict_mode()) strict::bemt_device(a);
  else fast::bemt_device(a);
  for (int i = 0; i < 7; ++i) to_host(out[i], dOut[i], nn);
  to_host(yF, a.yF, n3);
  to_host(yM, a.yM, n3);
  return 0;
}

template <class R>
int fvw(int op, int n, int mhk, R rho, const R* cl, const R* cd, const R* cm, const R* phi, const R* vrel,
        const R* chord, const double* oA, const R* bF, const R* bM, const R* FI, const R* FA, const R* MA, R* Cx, R* Cy,
        R* X, R* Y, R* Z, R* Mx, R* My, R* Mz, R* M, R* yF, R* yM) {
  if (op != OFK_RO_SET || n < 0) return -2;  // the pin overwrites y%rotors(iR)%BladeLoad (:4474-4478)
  if (n == 0) return 0;
  announce();
  FvwArgs<R> a;
  a.n = n; a.mhk = mhk ? 1 : 0; a.rho = rho;
  if (!use_device(n)) {
    a.cl = cl; a.cd = cd; a.cm = cm; a.phi = phi; a.vrel = vrel; a.chord = chord; a.oA = oA;
    a.bF = bF; a.bM = bM; a.FI = FI; a.FA = FA; a.MA = MA;
    a.Cx = Cx; a.Cy = Cy; a.X = X; a.Y = Y; a.Z = Z; a.Mx = Mx; a.My = My; a.Mz = Mz; a.M = M; a.yF = yF; a.yM = yM;
    if (strict_mode()) strict::fvw_host(a);
    else fast::fvw_host(a);
    return 0;
  }
  Stage st;
  const std::size_t nn = std::size_t(n), n3 = 3 * nn;
  a.cl = st.up(cl, nn); a.cd = st.up(cd, nn); a.cm = st.up(cm, nn); a.phi = st.up(phi, nn); a.vrel = st.up(vrel, nn);
  a.chord = st.up(chord, nn); a.oA = st.up(oA, 3 * n3);
  if (a.mhk) {
    a.bF = st.up(bF, n3); a.bM = st.up(bM, n3); a.FI = st.up(FI, n3); a.FA = st.up(FA, n3); a.MA = st.up(MA, n3);
  }
  R* const out[9] = {Cx, Cy, X, Y, Z, Mx, My, Mz, M};
  R* dOut[9];
  for (int i = 0; i < 9; ++i) dOut[i] = st.out<R>(nn);
  a.Cx = dOut[0]; a.Cy = dOut[1]; a.X = dOut[2]; a.Y = dOut[3]; a.Z = dOut[4]; a.Mx = dOut[5]; a.My = dOut[6];
  a.Mz = dOut[7]; a.M = dOut[8];
  a.yF = st.out<R>(n3); a.yM = st.out<R>(n3);
  if (strict_mode()) strict::fvw_device(a);
  else fast::fvw_device(a);
  for (int i = 0; i < 9; ++i) to_host(out[i], dOut[i], nn);
  to_host(yF, a.yF, n3);
  to_host(yM, a.yM, n3);
  return 0;
}

template <class R>
int twr(int op, int n, R rho, const R* inflow, const R* tv, const double* O, const R* twrCd, const R* twrDiam, R* W,
        R* Xt, R* Yt, R* yF, R* yM) {
  if (op != OFK_RO_SET || n < 0) return -2;  // the pin overwrites y%TowerLoad (:5907, :5913)
  if (n == 0) return 0;
  announce();
  TwrArgs<R> a;
  a.n = n; a.rho = rho;
  if (!use_device(n)) {
    a.inflow = inflow; a.tv = tv; a.O = O; a.cd = twrCd; a.diam = twrDiam;
    a.W = W; a.Xt = Xt; a.Yt = Yt; a.yF = yF; a.yM = yM;
    if (strict_mode()) strict::twr_host(a);
    else fast::twr_host(a);
    return 0;
  }
  Stage st;
  const std::size_t nn = std::size_t(n), n3 = 3 * nn;
  a.inflow = st.up(inflow, n3); a.tv = st.up(tv, n3); a.O = st.up(O, 3 * n3);
  a.cd = st.up(twrCd, nn); a.diam = st.up(twrDiam, nn);
  a.W = st.out<R>(nn); a.Xt = st.out<R>(nn); a.Yt = st.out<R>(nn); a.yF = st.out<R>(n3); a.yM = st.out<R>(n3);
  if (strict_mode()) strict::twr_device(a);
  else fast::twr_device(a);
  to_host(W, a.W, nn); to_host(Xt, a.Xt, nn); to_host(Yt, a.Yt, nn); to_host(yF, a.yF, n3); to_host(yM, a.yM, n3);
  return 0;
}

template <class R>
int nacdrag(int op, int libFma, const R* inflow, const R* tv, const double* O, const R* c, const R* area, const R* cd,
            const R* ac, R* yF, R* yM, R* dragF, R* dragM, R* Fi, R* Mi) {
  if (op != OFK_RO_ADD || libFma < 0 || libFma > 2) return -2;  // the pin ADDS into y%NacelleLoad (:8465-8466)
  announce();
  if (strict_mode()) strict::nacdrag(libFma, inflow, tv, O, c, area, cd, ac, yF, yM, dragF, dragM, Fi, Mi);
  else fast::nacdrag(libFma, inflow, tv, O, c, area, cd, ac, yF, yM, dragF, dragM, Fi, Mi);
  return 0;
}

template <class R>
int cavit(int n, const R* vrel, const R* cpmin, const R* pos, const double* disp, const R* c, int* warn, R* sig,
          R* sigCrit) {
  if (n < 0) return -2;
  announce();
  if (strict_mode()) return strict::cavit(n, vrel, cpmin, pos, disp, c, warn, sig, sigCrit);
  return fast::cavit(n, vrel, cpmin, pos, disp, c, warn, sig, sigCrit);
}

}  // namespace
}  // namespace ofk_ro

#define OFK_RO_GUARD(body)                                         \
  try {                                                            \
    body                                                           \
  } catch (const std::exception& e) {                              \
    std::fprintf(stderr, "[ofk_ro] error: %s\n", e.what());        \
    return -1;                                                     \
  } catch (...) {                                                  \
    std::fprintf(stderr, "[ofk_ro] error: unknown exception\n");   \
    return -1;                                                     \
  }

extern "C" {

int ofk_ro_enabled(void) { return ofk_ro::config().enabled ? 1 : 0; }

int ofk_ro_bemt_r8(int op, int n, int bem2D, double rho, const double* aoa, const double* cl, const double* cd,
                   const double* cm, const double* vrel, const double* cx, const double* cy, const double* cz,
                   const double* cmx, const double* cmy, const double* cmz, const double* chord, const double* oA,
                   const double* O, double* M, double* X, double* Y, double* Z, double* Mx, double* My, double* Mz,
                   double* yF, double* yM) {
  OFK_RO_GUARD(return ofk_ro::bemt<double>(op, n, bem2D, rho, aoa, cl, cd, cm, vrel, cx, cy, cz, cmx, cmy, cmz, chord, oA, O,
                                           M, X, Y, Z, Mx, My, Mz, yF, yM);)
}
int ofk_ro_bemt_r4(int op, int n, int bem2D, float rho, const float* aoa, const float* cl, const float* cd,
                   const float* cm, const float* vrel, const float* cx, const float* cy, const float* cz,
                   const float* cmx, const float* cmy, const float* cmz, const float* chord, const double* oA,
                   const double* O, float* M, float* X, float* Y, float* Z, float* Mx, float* My, float* Mz,
                   float* yF, float* yM) {
  OFK_RO_GUARD(return ofk_ro::bemt<float>(op, n, bem2D, rho, aoa, cl, cd, cm, vrel, cx, cy, cz, cmx, cmy, cmz, chord, oA, O,
                                          M, X, Y, Z, Mx, My, Mz, yF, yM);)
}
int ofk_ro_fvw_r8(int op, int n, int mhk, double rho, const double* cl, const double* cd, const double* cm,
                  const double* phi, const double* vrel, const double* chord, const double* oA, const double* bF,
                  const double* bM, const double* FI, const double* FA, const double* MA, double* Cx, double* Cy,
                  double* X, double* Y, double* Z, double* Mx, double* My, double* Mz, double* M, double* yF,
                  double* yM) {
  OFK_RO_GUARD(return ofk_ro::fvw<double>(op, n, mhk, rho, cl, cd, cm, phi, vrel, chord, oA, bF, bM, FI, FA, MA, Cx, Cy, X, Y,
                                          Z, Mx, My, Mz, M, yF, yM);)
}
int ofk_ro_fvw_r4(int op, int n, int mhk, float rho, const float* cl, const float* cd, const float* cm,
                  const float* phi, const float* vrel, const float* chord, const double* oA, const float* bF,
                  const float* bM, const float* FI, const float* FA, const float* MA, float* Cx, float* Cy, float* X,
                  float* Y, float* Z, float* Mx, float* My, float* Mz, float* M, float* yF, float* yM) {
  OFK_RO_GUARD(return ofk_ro::fvw<float>(op, n, mhk, rho, cl, cd, cm, phi, vrel, chord, oA, bF, bM, FI, FA, MA, Cx, Cy, X, Y,
                                         Z, Mx, My, Mz, M, yF, yM);)
}
int ofk_ro_twr_r8(int op, int n, double rho, const double* inflow, const double* tv, const double* O,
                  const double* twrCd, const double* twrDiam, double* W, double* Xt, double* Yt, double* yF,
                  double* yM) {
  OFK_RO_GUARD(return ofk_ro::twr<double>(op, n, rho, inflow, tv, O, twrCd, twrDiam, W, Xt, Yt, yF, yM);)
}
int ofk_ro_twr_r4(int op, int n, float rho, const float* inflow, const float* tv, const double* O, const float* twrCd,
                  const float* twrDiam, float* W, float* Xt, float* Yt, float* yF, float* yM) {
  OFK_RO_GUARD(return ofk_ro::twr<float>(op, n, rho, inflow, tv, O, twrCd, twrDiam, W, Xt, Yt, yF, yM);)
}
int ofk_ro_nacdrag_r8(int op, int libFma, const double* inflow, const double* tv, const double* O, const double* c,
                      const double* area, const double* cd, const double* ac, double* yF, double* yM, double* dragF,
                      double* dragM, double* Fi, double* Mi) {
  OFK_RO_GUARD(return ofk_ro::nacdrag<double>(op, libFma, inflow, tv, O, c, area, cd, ac, yF, yM, dragF, dragM, Fi, Mi);)
}
int ofk_ro_nacdrag_r4(int op, int libFma, const float* inflow, const float* tv, const double* O, const float* c,
                      const float* area, const float* cd, const float* ac, float* yF, float* yM, float* dragF,
                      float* dragM, float* Fi, float* Mi) {
  OFK_RO_GUARD(return ofk_ro::nacdrag<float>(op, libFma, inflow, tv, O, c, area, cd, ac, yF, yM, dragF, dragM, Fi, Mi);)
}
int ofk_ro_cavit_r8(int n, const double* vrel, const double* cpmin, const double* pos, const double* disp,
                    const double* c, int* warn, double* sig, double* sigCrit) {
  OFK_RO_GUARD(return ofk_ro::cavit<double>(n, vrel, cpmin, pos, disp, c, warn, sig, sigCrit);)
}
int ofk_ro_cavit_r4(int n, const float* vrel, const float* cpmin, const float* pos, const double* disp, const float* c,
                    int* warn, float* sig, float* sigCrit) {
  OFK_RO_GUARD(return ofk_ro::cavit<float>(n, vrel, cpmin, pos, disp, c, warn, sig, sigCrit);)
}

void ofk_ro_set_variant(int mode, long long nMin) {
  ofk_ro::g_mode_override = mode >= 0 ? mode : -1;
  ofk_ro::g_nmin_override = nMin >= 0 ? nMin : -1;
}
long long ofk_ro_stats(void) { return ofk_ro::g_device_calls.load(); }

}  // extern "C"

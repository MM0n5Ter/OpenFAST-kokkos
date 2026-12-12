// Unit mhk-loads: what the mode TUs (mhk_loads_strict.cpp / _fast.cpp, one body: mhk_loads_body.hpp) and the
// dispatcher (mhk_loads.cpp) share: the call views and the node check. Only the check's one add is arithmetic.
#pragma once

#include <Kokkos_Core.hpp>

namespace ofk_mhk {

// Constants of one call: c(5) = [MSL2SWL, WtrDpth, AirDens, Gravity, Pi] (ReKi).
template <class R>
struct Consts {
  R msl = 0, wd = 0, rho = 0, g = 0, pi = 0;
};

// One blade or the tower (buoyancy): pointers into memory the executing space can read.
template <class R>
struct Body {
  int n = 0, mhk = 0;
  const R* pos = nullptr;          // (3,n) Position
  const double* disp = nullptr;    // (3,n) TranslationDisp (R8Ki)
  const double* O = nullptr;       // (3,3,n) Orientation (R8Ki); blades only
  const R* cenBn = nullptr;        // (n) BlCenBn(:,k); blades only
  const R* cenBt = nullptr;        // (n) BlCenBt(:,k); blades only
  const R* taper = nullptr;        // (n) BlTaper / TwrTaper
  const R* rad = nullptr;          // (n) BlRad / TwrRad
  const R* dl = nullptr;           // (n) BlDL / TwrDL
  const R* ax = nullptr;           // (n) BlAxCent / TwrAxCent
  Consts<R> c;
};

// One blade or the tower (added mass and inertia).
template <class R>
struct AmBody {
  int n = 0;
  int tfma = 0;                    // MATMUL(TRANSPOSE(O), v) fused as the process's libgfortran does (body: tvec_mat)
  const double* O = nullptr;       // (3,3,n) Orientation
  const R* aF = nullptr;           // (3,n) InflowAcc
  const R* aB = nullptr;           // (3,n) TranslationAcc
  const R* alpha = nullptr;        // (3,n) RotationAcc; blades only
  const R *cIN = nullptr, *cIT = nullptr, *cAN = nullptr, *cAT = nullptr, *cAM = nullptr;  // tower: cIT, cAT
};

// The seabed / free-surface checks (:2765, :2886-2887, :2984, :3038): z = Position(3,j) + TranslationDisp(3,j)
// is ReKi + R8Ki, so double; the ReKi limits are promoted. rule 1: z >= MSL2SWL .or. z <= -WtrDpth (blades,
// hub, nacelle); rule 2: z >= MSL2SWL .or. z < -WtrDpth, node 1 skipped for MHK_FixedBottom (tower).
template <class R>
KOKKOS_INLINE_FUNCTION int first_bad(int rule, int n, int mhk, const R* pos, const double* disp, R msl, R wd) {
  for (int j = 0; j < n; ++j) {
    if (rule == 2 && j == 0 && mhk == 1) continue;
    const double z = static_cast<double>(pos[3 * j + 2]) + disp[3 * j + 2];
    const double top = static_cast<double>(msl), bot = static_cast<double>(-wd);
    if (rule == 2 ? (z >= top || z < bot) : (z >= top || z <= bot)) return j + 1;
  }
  return 0;
}

}  // namespace ofk_mhk

// One declaration set per mode namespace (ODR: architecture.md §3). *_host: serial loops (no Kokkos);
// *_device: parallel_for on Kokkos::DefaultExecutionSpace, every pointer in its memory space.
#define OFK_MHK_DECLARE_R(NS, R)                                                                                 \
  namespace ofk_mhk {                                                                                            \
  namespace NS {                                                                                                 \
  void blade_host(const Body<R>& b, R* ptF, R* ptM, R* root);                                                    \
  void blade_device(const Body<R>& b, R* ptF, R* ptM, R* root);                                                  \
  void tower_host(const Body<R>& b, R* ptF, R* ptM, R* top);                                                     \
  void tower_device(const Body<R>& b, R* ptF, R* ptM, R* top);                                                   \
  void hub(int nBl, R vol, R cenBx, const R* pos, const double* disp, const double* O, const R* root,           \
           const Consts<R>& c, R* fm);                                                                           \
  void nacelle(R vol, const R* cenB, const R* pos, const double* disp, const double* O, const R* top,           \
               const Consts<R>& c, R* fm);                                                                       \
  void am_blade_host(const AmBody<R>& a, R* FI, R* FA, R* MA, R* yF, R* yM);                                     \
  void am_blade_device(const AmBody<R>& a, R* FI, R* FA, R* MA, R* yF, R* yM);                                   \
  void am_tower_host(const AmBody<R>& a, R* FI, R* FA, R* yF);                                                   \
  void am_tower_device(const AmBody<R>& a, R* FI, R* FA, R* yF);                                                 \
  }                                                                                                              \
  }

OFK_MHK_DECLARE_R(strict, double)
OFK_MHK_DECLARE_R(strict, float)
OFK_MHK_DECLARE_R(fast, double)
OFK_MHK_DECLARE_R(fast, float)

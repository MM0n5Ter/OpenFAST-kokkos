// Unit tower-influence (aerodyn-step sub-unit S2): C API. The tower's potential-flow and shadow
// disturbance of the inflow at a set of points, behind AeroDyn's TwrInfl / TwrInflArray (pin 12fa3fc,
// modules/aerodyn/src/AeroDyn.f90:6015-6556). Card: tests/tower-influence/unit.md.
//
// One pointwise kernel. Per point it runs the pin's getLocalTowerProps (nearest line2 element with the
// first-minimum rule, else nearest node), its clearance and DisturbInflow tests, CalculateTowerInfluence
// and the matmul, in the pin's operation order, without FMA (strict and fast are both class B on host).
//
// Arrays are Fortran column-major: a (3,n) array holds point i's x,y,z at [3i..3i+2]. "R" is ReKi:
// double for the _r8 entry points, float for _r4. Kinds follow the registry: TranslationDisp and
// Orientation are R8Ki (double) in both builds.
//
// Not done here (the Fortran shim keeps it, tests/tower-influence/unit.md "Shim design"):
//   CheckTwrInfl (called by the shim before the kernel, unchanged), the tower-strike error and its
//   warning (from the returned clearances, in point order), the NWTC_VerboseLevel print of
//   TwrInfl_NearestPoint (:6498).
//
// Environment (read once):
//   OFK_TWR=fortran       ofk_twr_enabled() returns 0: the shim runs the pin's Fortran body.
//   OFK_TWR_MODE=strict|fast   else OFK_MODE (ofk_runtime). Both modes are class B on host.
//   OFK_TWR_PAR_MIN=<n>   host: serial loop below n point x tower-node pairs (nPts*nTwr), Kokkos parallel_for
//                         (host space) from n on. Default 384 (P4, measured).
//   OFK_TWR_NMIN=<n>      device path (Kokkos DefaultExecutionSpace) for calls with >= n points.
//                         Unset or <= 0: off (default, decision #16). In a host-only build the default
//                         execution space is the host one, so this tests the device code path on CPU.
//   OFK_TWR_PROFILE=1     per-handle counters on stderr at finalize.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// 1 unless OFK_TWR=fortran.
int ofk_twr_enabled(void);

// Tower influence on nPts points, accumulated into inflow (TwrInflArray semantics: inflow(:,i) +=
// matmul(theta_tower_trans, v) where DisturbInflow; untouched elsewhere). TwrInfl is the same call on
// a buffer pre-filled with the undisturbed inflow.
//   key        per-instance handle key: the address of the instance's RotParameterType (every caller
//              passes it). The parameter tables below are mirrored in the handle and re-checked by
//              content on every call (A7), so a stale or shared key costs speed, never correctness.
//   nTwr       u%TowerMotion%NNodes;  nElem  u%TowerMotion%ElemTable(ELEMENT_LINE2)%nelem
//   elemNodes  (2,nElem) ElemNodes(1:2) of each element, 1-based, in element order
//   twrPos     (3,nTwr) R   Position          twrDisp (3,nTwr) double TranslationDisp
//   twrOri3    (3,nTwr) double  Orientation(3,:,n) (row 3 of each node's DCM)
//   twrInflow  (3,nTwr) R   RotInflow%Tower%InflowVel;  twrVel (3,nTwr) R  TranslationVel
//   twrDiam, twrCd, twrTI (nTwr) R   p%TwrDiam, p%TwrCd, p%TwrTI   (mirrored, content-checked)
//   twrPotent, twrShadow   p%TwrPotent (0/1/2), p%TwrShadow (0/1/2)
//   consts     R[3]: the default-kind literal 0.1 of the Bak model (as compiled by the caller), TwoPi, PiBy2
//   pts        (3,nPts) R  the points;  inflow (3,nPts) R  in/out;  clr (nPts) R  out (TwrClrnc), or NULL
// Returns 0 on success, -2 if nPts > 0 and nTwr < 1 (the pin reads out of bounds there), -1 on an
// internal error (message on stderr). Nothing is written unless the return is 0.
int ofk_twr_infl_r8(const void* key, int nTwr, int nElem, const int* elemNodes, const double* twrPos,
                    const double* twrDisp, const double* twrOri3, const double* twrInflow, const double* twrVel,
                    const double* twrDiam, const double* twrCd, const double* twrTI, int twrPotent, int twrShadow,
                    const double* consts, int nPts, const double* pts, double* inflow, double* clr);
int ofk_twr_infl_r4(const void* key, int nTwr, int nElem, const int* elemNodes, const float* twrPos,
                    const double* twrDisp, const double* twrOri3, const float* twrInflow, const float* twrVel,
                    const float* twrDiam, const float* twrCd, const float* twrTI, int twrPotent, int twrShadow,
                    const float* consts, int nPts, const float* pts, float* inflow, float* clr);

// SetDisturbedInflow's Skew_Mod_Orthogonal projection (pin :3391-3397, audit #8, mixed kinds):
// inflow(:,i) = real(dot_product(inflow(:,i), xhat) * xhat, ReKi) with xhat = HubMotion%Orientation(1,:,1)
// (double). Host only, serial.
void ofk_twr_skew_r8(int n, double* inflow, const double* xhat);
void ofk_twr_skew_r4(int n, float* inflow, const double* xhat);

// Free the handle of key (both precisions). Safe on an unknown key.
void ofk_twr_free(const void* key);

// Test hooks (L0). mode: 0 strict, 1 fast, <0 environment. parMin/nMin: >=0 overrides, <0 environment
// (nMin 0 = device path off). parMin counts point x tower-node pairs.
void ofk_twr_set_variant(int mode, long long parMin, long long nMin);
// Counters of key's handle for precision rk (8 or 4): Kokkos allocations (bytes > 0), parameter-table
// refreshes (content changed), calls, device-path calls. Returns 0 if the handle exists.
int ofk_twr_stats(const void* key, int rk, long long* nAlloc, long long* nRefresh, long long* nCalls,
                  long long* nDevice);

#ifdef __cplusplus
}
#endif

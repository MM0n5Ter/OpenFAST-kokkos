// Unit rotor-outputs (aerodyn-step S5): C API of the elementwise output loops of AeroDyn's step (pin 12fa3fc
// AeroDyn.f90): SetOutputsFromBEMT (:4285-4360), the load assembly of SetOutputsFromFVW (:4452-4497),
// ADTwr_CalcOutput (:5888-5917), RotCalcNacelleDrag (:8426-8472) and the node loop of RotCavtCrit (:2642-2663).
// The call sequencing (AD_CalcOutput, RotCalcOutput), every library call of another module (BEMT/FVW/AA CalcOutput,
// FVW_AeroOuts, AFI_ComputeAirfoilCoefs, UA_CalcOutput, WrScr) and TFin_CalcOutput stay in Fortran (decision #14).
// Card: tests/rotor-outputs/unit.md.
//
// Arrays are the registry/mesh fields themselves, column-major: (3,n) node vectors, (3,3,n) DCMs, (n) node columns
// (the column k of a (NumBlNds, NumBlades) array). Kinds: R = ReKi (double in _r8, float in _r4); Orientation and
// orientationAnnulus (R8Ki) and TranslationDisp (R8Ki) are double in both builds.
//
// ACCUMULATE vs OVERWRITE (audit #9) is explicit: every entry that writes a y%*Load field takes op =
// OFK_RO_ADD (dst = dst + src) or OFK_RO_SET (dst = src). The pin overwrites y%BladeLoad (BEMT, FVW) and
// y%TowerLoad (tower) and adds into y%NacelleLoad (nacelle drag): the entries accept only that op (else -2).
// Every m output array is OVERWRITTEN.
//
// Return codes: 0 ok; > 0 (cavitation only) the 1-based node whose Vrel is zero (EqualRealNos), nodes before it
// written, nothing at or after it; -2 invalid size or op; -1 internal error.
//
// ofk_ro_bemt_*: one blade (SetOutputsFromBEMT :4304-4355). bem2D = (p%BEMT%BEM_Mod == BEMMod_2D). Inputs (n):
//   m%BEMT_y%AOA, cl, cd, cm, Vrel, cx, cy, cz, Cmx, Cmy, Cmz and p%BEMT%chord (column k); oA = m%orientationAnnulus
//   (:,:,:,k), O = u%BladeMotion(k)%Orientation. Outputs (n): m%M, X, Y, Z, Mx, My, Mz (column k);
//   yF, yM (3,n) = y%BladeLoad(k)%Force/Moment (op SET).
// ofk_ro_fvw_*: one wing (SetOutputsFromFVW :4452-4497, after the shim's per-node FVW_AeroOuts/AFI/UA calls).
//   Inputs (n): Cl, Cd, Cm (the dynamic coefficients, = BN_Cl/BN_Cd/BN_Cm), phi, Vrel (BN_phi, BN_Vrel),
//   chord_LL; oA(3,3,n); mhk (p%MHK /= MHK_None): bF, bM = m%BladeBuoyLoad(k)%Force/Moment, FI, FA, MA =
//   m%BlFI/BlFA/BlMA(:,:,k) (read only if mhk). Outputs: BN_Cx, BN_Cy (n), m%X..Mz, M (n), yF, yM (op SET).
// ofk_ro_twr_*: the tower (ADTwr_CalcOutput, TwrAero == TwrAero_noVIV branch :5890-5915). Inputs: InflowVel,
//   TranslationVel (3,n), Orientation (3,3,n), TwrCd, TwrDiam (n). Outputs: m%W_Twr, X_Twr, Y_Twr (n), yF, yM
//   (op SET; yM = +0).
// ofk_ro_nacdrag_*: RotCalcNacelleDrag. c(3) = [AirDens, Pi, TwoPi] (ReKi; NWTC's run-time Pi_R8/TwoPi_R8 in
//   the double build, Pi_R4/TwoPi_R4 in the single one: MPi2Pi). area, cd, ac = p%NacArea, NacCd, NacDragAC.
//   yF, yM (3) = y%NacelleLoad%Force/Moment(:,1) (op ADD); dragF, dragM, Fi, Mi (3) = m%NacDragF/M, NacFi/Mi.
//   libFma: how the process's libgfortran sums MATMUL(TRANSPOSE(A), x) (shim probe): 0 plain from +0, 1 fused
//   chain from +0 (Intel), 2 fma(A(3,i), x(3), A(1,i)*x(1) + A(2,i)*x(2)) (AMD EPYC); any other value: -2.
// ofk_ro_cavit_*: one blade of RotCavtCrit (:2640-2665). c(5) = [Patm, Gravity, MSL2SWL, airDens, Pvap].
//   Inputs: Vrel, Cpmin (n), Position (3,n), TranslationDisp (3,n). warn (n, 0/1) = CavitWarnSet(:,j) as integers,
//   set to 1 where cavitation occurs for the first time (the shim prints WrScr for each node it set, in order).
//   Outputs: sig, sigCrit (n) = m%SigmaCavit(:,j), SigmaCavitCrit(:,j).
#pragma once

#define OFK_RO_ADD 1
#define OFK_RO_SET 2

#ifdef __cplusplus
extern "C" {
#endif

int ofk_ro_enabled(void);

int ofk_ro_bemt_r8(int op, int n, int bem2D, double rho, const double* aoa, const double* cl, const double* cd,
                   const double* cm, const double* vrel, const double* cx, const double* cy, const double* cz,
                   const double* cmx, const double* cmy, const double* cmz, const double* chord, const double* oA,
                   const double* O, double* M, double* X, double* Y, double* Z, double* Mx, double* My, double* Mz,
                   double* yF, double* yM);
int ofk_ro_bemt_r4(int op, int n, int bem2D, float rho, const float* aoa, const float* cl, const float* cd,
                   const float* cm, const float* vrel, const float* cx, const float* cy, const float* cz,
                   const float* cmx, const float* cmy, const float* cmz, const float* chord, const double* oA,
                   const double* O, float* M, float* X, float* Y, float* Z, float* Mx, float* My, float* Mz,
                   float* yF, float* yM);

int ofk_ro_fvw_r8(int op, int n, int mhk, double rho, const double* cl, const double* cd, const double* cm,
                  const double* phi, const double* vrel, const double* chord, const double* oA, const double* bF,
                  const double* bM, const double* FI, const double* FA, const double* MA, double* Cx, double* Cy,
                  double* X, double* Y, double* Z, double* Mx, double* My, double* Mz, double* M, double* yF,
                  double* yM);
int ofk_ro_fvw_r4(int op, int n, int mhk, float rho, const float* cl, const float* cd, const float* cm,
                  const float* phi, const float* vrel, const float* chord, const double* oA, const float* bF,
                  const float* bM, const float* FI, const float* FA, const float* MA, float* Cx, float* Cy, float* X,
                  float* Y, float* Z, float* Mx, float* My, float* Mz, float* M, float* yF, float* yM);

int ofk_ro_twr_r8(int op, int n, double rho, const double* inflow, const double* tv, const double* O,
                  const double* twrCd, const double* twrDiam, double* W, double* Xt, double* Yt, double* yF,
                  double* yM);
int ofk_ro_twr_r4(int op, int n, float rho, const float* inflow, const float* tv, const double* O, const float* twrCd,
                  const float* twrDiam, float* W, float* Xt, float* Yt, float* yF, float* yM);

int ofk_ro_nacdrag_r8(int op, int libFma, const double* inflow, const double* tv, const double* O, const double* c,
                      const double* area, const double* cd, const double* ac, double* yF, double* yM, double* dragF,
                      double* dragM, double* Fi, double* Mi);
int ofk_ro_nacdrag_r4(int op, int libFma, const float* inflow, const float* tv, const double* O, const float* c,
                      const float* area, const float* cd, const float* ac, float* yF, float* yM, float* dragF,
                      float* dragM, float* Fi, float* Mi);

int ofk_ro_cavit_r8(int n, const double* vrel, const double* cpmin, const double* pos, const double* disp,
                    const double* c, int* warn, double* sig, double* sigCrit);
int ofk_ro_cavit_r4(int n, const float* vrel, const float* cpmin, const float* pos, const double* disp, const float* c,
                    int* warn, float* sig, float* sigCrit);

// test hooks: mode (0 strict, 1 fast, < 0 environment); nMin (bemt/fvw/twr node loops on the default execution
// space from this many nodes; 0 off; < 0 environment). ofk_ro_stats: calls that took the device path.
void ofk_ro_set_variant(int mode, long long nMin);
long long ofk_ro_stats(void);

#ifdef __cplusplus
}
#endif

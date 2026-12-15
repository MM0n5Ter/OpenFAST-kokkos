// Unit mhk-loads (aerodyn-step S6): C API of the MHK node loops of AeroDyn's RotCalcBuoyantLoads (pin 12fa3fc
// AeroDyn.f90:2672-3083) and RotCalcAddedMassInertiaLoads (:3086-3198). ModMesh's Transfer_Point_to_Line2 and the
// ErrStat sequencing stay in the Fortran shim (decision #14). Card: tests/mhk-loads/unit.md.
//
// Arrays are the registry/mesh fields themselves, column-major: (3,n) node vectors, (3,3,n) DCMs, (n) coefficients.
// Kinds: R = ReKi (double in _r8, float in _r4); TranslationDisp and Orientation are double in both builds.
// c(5) = [MSL2SWL, WtrDpth, AirDens, Gravity, Pi] (ReKi; Pi is NWTC's run-time variable).
//
// ACCUMULATE vs OVERWRITE (audit #9) is explicit: every entry that writes a y%*Load field takes op =
// OFK_MHK_ADD (dst = dst + src) or OFK_MHK_SET (dst = src); any other value returns -2. The added-mass entries
// accept only OFK_MHK_ADD (the pin always adds there). Every other output array is OVERWRITTEN.
//
// Return codes: 0 ok; > 0 the 1-based first node that fails the seabed/free-surface check (nothing written);
// -2 invalid size or op; -1 internal error.
//
// ofk_mhk_check_*(rule, n, mhk, pos, disp, c): first failing node or 0. rule 1 (blades, hub, nacelle):
//   z >= MSL2SWL or z <= -WtrDpth; rule 2 (tower): z >= MSL2SWL or z < -WtrDpth, node 1 skipped if mhk == 1
//   (MHK_FixedBottom). z = Position(3,j) + TranslationDisp(3,j) in double.
// ofk_mhk_buoy_blade_*: one blade (n >= 2 nodes): ptF/ptM(3,n) = the point-mesh loads (:2858-2861);
//   root(9) = BlforceBroot(:,k), BlmomentBroot(:,k), Blposroot(:,k).
// ofk_mhk_buoy_tower_*: n >= 1 nodes: ptF/ptM(3,n); top(9) = TwrforceBtop, TwrmomentBtop, Twrpostop (0 if n < 2).
// ofk_mhk_buoy_hub_*: fm(6) = HubFBtmp, HubMBtmp (+0 if vol == 0, no check then); root(9,nBl) from the blades.
// ofk_mhk_buoy_nacelle_*: fm(6) = NacFBtmp, NacMBtmp (+0 if vol == 0, no check then); top(9) from the tower.
// ofk_mhk_store_*: n nodes, dstF/dstM(3,n) op= srcF/srcM(3,n).
// ofk_mhk_am_blade_*: one blade: FI, FA, MA(3,n) overwritten (m%BlFI/BlFA/BlMA(:,:,k)); yF = (yF + FI) + FA,
//   yM = yM + MA (op must be OFK_MHK_ADD).
// ofk_mhk_am_tower_*: FI, FA(3,n) overwritten (m%TwrFI/TwrFA); yF = (yF + FI) + FA (op must be OFK_MHK_ADD).
// libFma (am_*): how the caller's MATMUL(TRANSPOSE(A), x) (libgfortran) sums on this CPU (probe ofk_matmul_t_fma):
//   0 plain from +0, 1 fused chain from +0, 2 fma(A3, x3, A1*x1 + A2*x2); other values return -2.
#pragma once

#define OFK_MHK_ADD 1
#define OFK_MHK_SET 2

#ifdef __cplusplus
extern "C" {
#endif

int ofk_mhk_enabled(void);

int ofk_mhk_check_r8(int rule, int n, int mhk, const double* pos, const double* disp, const double* c);
int ofk_mhk_check_r4(int rule, int n, int mhk, const float* pos, const double* disp, const float* c);

int ofk_mhk_buoy_blade_r8(int n, const double* pos, const double* disp, const double* orient, const double* cenBn,
                          const double* cenBt, const double* taper, const double* rad, const double* dl,
                          const double* axCent, const double* c, double* ptF, double* ptM, double* root);
int ofk_mhk_buoy_blade_r4(int n, const float* pos, const double* disp, const double* orient, const float* cenBn,
                          const float* cenBt, const float* taper, const float* rad, const float* dl,
                          const float* axCent, const float* c, float* ptF, float* ptM, float* root);

int ofk_mhk_buoy_tower_r8(int n, int mhk, const double* pos, const double* disp, const double* taper,
                          const double* rad, const double* dl, const double* axCent, const double* c, double* ptF,
                          double* ptM, double* top);
int ofk_mhk_buoy_tower_r4(int n, int mhk, const float* pos, const double* disp, const float* taper, const float* rad,
                          const float* dl, const float* axCent, const float* c, float* ptF, float* ptM, float* top);

int ofk_mhk_buoy_hub_r8(int nBl, double vol, double cenBx, const double* pos, const double* disp,
                        const double* orient, const double* root, const double* c, double* fm);
int ofk_mhk_buoy_hub_r4(int nBl, float vol, float cenBx, const float* pos, const double* disp, const double* orient,
                        const float* root, const float* c, float* fm);

int ofk_mhk_buoy_nacelle_r8(double vol, const double* cenB, const double* pos, const double* disp,
                            const double* orient, const double* top, const double* c, double* fm);
int ofk_mhk_buoy_nacelle_r4(float vol, const float* cenB, const float* pos, const double* disp, const double* orient,
                            const float* top, const float* c, float* fm);

int ofk_mhk_store_r8(int op, int n, const double* srcF, const double* srcM, double* dstF, double* dstM);
int ofk_mhk_store_r4(int op, int n, const float* srcF, const float* srcM, float* dstF, float* dstM);

int ofk_mhk_am_blade_r8(int op, int libFma, int n, const double* orient, const double* inflowAcc, const double* transAcc,
                        const double* rotAcc, const double* cIN, const double* cIT, const double* cAN,
                        const double* cAT, const double* cAM, double* FI, double* FA, double* MA, double* yF,
                        double* yM);
int ofk_mhk_am_blade_r4(int op, int libFma, int n, const double* orient, const float* inflowAcc, const float* transAcc,
                        const float* rotAcc, const float* cIN, const float* cIT, const float* cAN, const float* cAT,
                        const float* cAM, float* FI, float* FA, float* MA, float* yF, float* yM);

int ofk_mhk_am_tower_r8(int op, int libFma, int n, const double* orient, const double* inflowAcc, const double* transAcc,
                        const double* cIT, const double* cAT, double* FI, double* FA, double* yF);
int ofk_mhk_am_tower_r4(int op, int libFma, int n, const double* orient, const float* inflowAcc, const float* transAcc,
                        const float* cIT, const float* cAT, float* FI, float* FA, float* yF);

// test hooks: mode (0 strict, 1 fast, < 0 environment); nMin (node kernels on the default execution space from
// this many nodes; 0 off; < 0 environment). ofk_mhk_stats: calls of the node kernels on the device path.
void ofk_mhk_set_variant(int mode, long long nMin);
long long ofk_mhk_stats(void);

#ifdef __cplusplus
}
#endif

// Unit wake-convection: C API called by the Fortran shims (interfaces: ofk_wake_convection.inc).
// Handles are ofk_handle(<registry object>) (FVW_Views.f90). ReKi follows OPENFAST_DOUBLE_PRECISION.
#pragma once

#include "types/ofk_views.hpp"

extern "C" {
using ofk_wc_real = ofk::types::ReKi;
// K1 FVW_CalcContStateDeriv: means, frozen/FW fills, dxdt%r, first rows (bFree = t >= FreeWakeStart)
int ofk_wc_ccsd_r(void* p, void* m, void* dxdt, int bFree);
// K1 Eps rates (p%WakeRegMethod), then Eps_NW rows 1:iNWStart = 0
int ofk_wc_ccsd_eps(void* p, void* x, void* dxdt, const ofk_wc_real* visc_fact);
// K2 FVW_Euler1 update: x += dt*m%dxdt on the active sections
int ofk_wc_euler(void* p, void* x, void* m, const ofk_wc_real* dt);
// K3 FVW_RK4 stage (1..4) and final combination
int ofk_wc_rk4_stage(void* p, void* m, int stage, void* x, void* k, void* x_tmp, const ofk_wc_real* dt);
int ofk_wc_rk4_final(void* p, void* m, void* x, void* k1, void* k2, void* k3, void* k4, const ofk_wc_real* dt);
// K4 FVW_ContStates_Interp (whole arrays)
int ofk_wc_interp(void* p, void* s1, void* s2, void* x, const ofk_wc_real* fact);
// K5 PropagateWake
int ofk_wc_propagate(void* p, void* m, void* x, const ofk_wc_real* sentinel);
// K6 FakeGroundEffect (counts back; the warnings are printed by the shim)
int ofk_wc_ground(void* p, void* x, void* m, const ofk_wc_real* ground, const ofk_wc_real* above, int* nBelow,
                  int* nBelowFW);
// K7 NW/FW part of SetRequestedWindPoints (iP_end in/out) and DistributeRequestedWind_NWFW
int ofk_wc_windpack(void* p, void* x, ofk_wc_real* r_wind, int ld, int ncol, int* iP_end);
int ofk_wc_windunpack(void* p, void* m, const ofk_wc_real* V_wind, int ld, int ncol, int iP_end);
}

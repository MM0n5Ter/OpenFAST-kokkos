// Unit olaf-rest, sub-unit S2 fvw-step-host: C API of the O(nSpan) per-step host routines of OLAF (plain C++, serial,
// class B). Fortran interfaces: ofk_fvw_host.inc. Every function returns 0 on success, 1 when it refused the call (a
// check before any write failed, or an exception; message on stderr): the shim then runs the pin's body.
#pragma once

#include "types/ofk_views.hpp"

extern "C" {
// 1 unless OFK_FVWH=fortran (the pin's bodies, for the in-binary L0). Read on every call.
int ofk_fvwh_enabled();
int ofk_fvwh_map_ll_nw(void* p, void* m, void* z, void* x);  // Map_LL_NW, FVW_Subs.f90:191-254
int ofk_fvwh_map_nw_fw(void* p, void* m, void* x);           // Map_NW_FW, FVW_Subs.f90:257-322 (+ PlaceTipRoot)
int ofk_fvwh_wings_panelling(void** meshes, int nMesh, void* p, void* m);  // FVW_Wings.f90:129-237
int ofk_fvwh_alpha_vrel(const ofk::types::R8Ki* M_ag, const ofk::types::ReKi* Vstr, const ofk::types::ReKi* Vind,
                        const ofk::types::ReKi* Vwnd, const ofk::types::ReKi* KinVisc, const ofk::types::ReKi* Chord,
                        ofk::types::ReKi* Vrel, ofk::types::ReKi* alpha, ofk::types::ReKi* Re);  // FVW_Subs.f90:1785
int ofk_fvwh_aero_outs(const ofk::types::R8Ki* M_sg, const ofk::types::R8Ki* M_ag, const ofk::types::ReKi* Vstr,
                       const ofk::types::ReKi* Vind, const ofk::types::ReKi* Vwnd, const ofk::types::ReKi* KinVisc,
                       const ofk::types::ReKi* Chord, ofk::types::ReKi* AxInd, ofk::types::ReKi* TanInd,
                       ofk::types::ReKi* Vrel, ofk::types::ReKi* phi, ofk::types::ReKi* alpha, ofk::types::ReKi* Re,
                       ofk::types::ReKi* Urel_s);  // FVW_Subs.f90:1719-1782
int ofk_fvwh_pack_ll(void* p, void* m, int inductionAtCP, ofk::types::ReKi* CPs, int ld, int ncol, int* nCPs);
int ofk_fvwh_unpack_ll(void* p, void* m, int inductionAtCP, const ofk::types::ReKi* Uind, int ld, int ncol);
int ofk_fvwh_wind_ll(const ofk::types::ReKi* V_wind, int ld, int ncol, void* p, void* m);  // FVW_Subs.f90:642-665
}

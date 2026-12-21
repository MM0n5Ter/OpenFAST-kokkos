// Unit olaf-rest, sub-unit S3 fvw-wake-pack: C API of the wake-sized packers of OLAF (FVW_Subs.f90, FVW_VortexTools.f90
// on the pin 12fa3fc). Kokkos host space on unmanaged views (decision Q2, as K7 of unit wake-convection), class B in
// both modes (copies; the few operations of LatticeToSegments and SegmentsToPart in the pin's order, no FMA).
// Fortran interfaces: ofk_fvw_pack.inc. Every function returns 0 on success, 1 when it refused the call (a check
// before any write failed, or an exception; message on stderr): the shim then runs the pin's body.
// Literals of kind ReKi (sentinels) come from the shim. No handle, no state between calls (A6, A7).
#pragma once

#include "types/ofk_views.hpp"

extern "C" {
// 1 unless OFK_FVWP=fortran (the pin's bodies, for the in-binary L0). Read on every call.
int ofk_fvwp_enabled();
// WakeInducedVelocities' PackConvectingPoints (FVW_Subs.f90:1416-1446), with CountCPs (:900-910).
int ofk_fvwp_pack_cps(void* p, void* x, void* m, int nNWEff, int nFWEff, const ofk::types::ReKi* sentinel, int* nCPs);
// WakeInducedVelocities' UnPackInducedVelocity (FVW_Subs.f90:1448-1481).
int ofk_fvwp_unpack_uind(void* p, void* m, int nNWEff, int nFWEff, const ofk::types::ReKi* s9999,
                         const ofk::types::ReKi* s2222);
// PackPanelsToSegments (FVW_Subs.f90:913-1005) with CountSegments (:860-897), LatticeToSegments and
// LatticeToPoints (FVW_VortexTools.f90:246-394). The Seg* arrays are the routine's assumed-shape dummies (contiguous).
int ofk_fvwp_pack_segments(void* p, void* x, int iDepthStart, int bMirror, int nNW, int nFW, int* SegConnct, int ldC,
                           int nColC, ofk::types::ReKi* SegPoints, int ldP, int nColP, ofk::types::ReKi* SegGamma,
                           int nGam, ofk::types::ReKi* SegEpsilon, int nEps, int* nSeg, int* nSegP);
// DistributeRequestedWind_Grid (FVW_Subs.f90:699-737)
int ofk_fvwp_wind_grid(const ofk::types::ReKi* V_wind, int ld, int ncol, void* p, void* m);
// InducedVelocitiesAll_OnGrid_Calc (FVW_Subs.f90:1133-1185): the pack before, and the unpack after, the velocity call
int ofk_fvwp_grid_pack(void* g, ofk::types::ReKi* CPs, int ldC, int nColC, ofk::types::ReKi* Uind, int ldU, int nColU);
int ofk_fvwp_grid_deflate(const ofk::types::ReKi* Uind, int ldU, int nColU, void* g);
// SegmentsToPartWrap (FVW_Subs.f90:1188-1232), allocPart = .false. only, with SegmentsToPart
// (FVW_VortexTools.f90:396-451).
int ofk_fvwp_seg2part(void* sgmt, int nSeg, int partPerSegment, int regFunctionPart, void* part,
                      const ofk::types::ReKi* sentinel);
}

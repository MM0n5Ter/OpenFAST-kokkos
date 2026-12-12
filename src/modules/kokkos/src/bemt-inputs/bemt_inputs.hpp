// Unit bemt-inputs (aerodyn-step sub-unit S4): C API. The blade-geometry and sector-average pieces of
// AeroDyn's BEMT input assembly (pin 12fa3fc, modules/aerodyn/src/AeroDyn.f90), behind the unchanged
// Fortran routines. Card: tests/bemt-inputs/unit.md.
//
//   ofk_bi_pitch_azimuth   StorePitchAndAzimuth                          :3947-3978 (the per-blade angles)
//   ofk_bi_nspt_*          Calculate_MeshOrientation_NoSweepPitchTwist   :4052-4106 (one blade per call)
//   ofk_bi_ll_*            Calculate_MeshOrientation_LiftingLine         :4108-4141 (one blade per call)
//   ofk_bi_rel2hub_*       Calculate_MeshOrientation_Rel2Hub             :4001-4049
//   ofk_bi_ttc_*           TwistToeCant_FromLocalPolar                   :3982-3998
//   ofk_bi_sect_points_*   SetSectAvgInflow's sector points              :3460-3488 (one blade per call)
//   ofk_bi_sect_avg_*      SetSectAvgInflow's weighted sums              :3513-3515 (all nodes, one call)
//
// Arrays are Fortran column-major. A DCM M(3,3) is 9 doubles, M(r,c) at [r + 3c]; per node the DCMs
// follow each other (Orientation(:,:,j) at [9j]). "R" is ReKi: double for _r8, float for _r4.
// Orientation, TranslationDisp, orientationAnnulus and twist are R8Ki (double) in both builds.
//
// Modes (strict / fast) and the 3x3 LAPACK_gemm products (decision #16, audit #6):
//   strict: LAPACK_gemm products call the process's BLAS dgemm_ (the same routine LAPACK_DGEMM calls,
//           same arguments), everything else in the pin's operation order without FMA: class B on host.
//   fast  : the same, except the LAPACK_gemm products are an inline fixed-order 3x3 product
//           (OFK_BI_GEMM=fma: an FMA chain, k ascending; plain: no FMA). Class R1 vs strict (card).
// Intrinsic matmul / dot_product / sum are reproduced in gfortran's inline order (from 0, k ascending)
// in both modes.
//
// Environment (read once):
//   OFK_BI=fortran          ofk_bi_enabled() returns 0: the shim keeps the pin's Fortran body.
//   OFK_BI_MODE=strict|fast else OFK_MODE (ofk_runtime).
//   OFK_BI_GEMM=blas|fma|plain   fast mode's 3x3 product (default: card, "Classes").
// No per-instance state except SetSectAvgInflow's batch buffers (ofk_bi_sect_buffers_*); the kernels
// themselves work on the caller's arrays and the stack.
// Every function returns 0 on success, -3 if strict needs dgemm_ and the process has no BLAS (the shim
// then runs the pin's body), -1 on an internal error.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

int ofk_bi_enabled(void);

// StorePitchAndAzimuth (per blade k): theta(:,k) = EulerExtract(LAPACK_gemm('n','t', rootOri(:,:,k),
// hubOri)). The shim stores -theta(3)*R2D and theta(1) with the pin's guards and kinds.
int ofk_bi_pitch_azimuth(int nB, const double* hubOri, const double* rootOri, double* theta);

// Calculate_MeshOrientation_NoSweepPitchTwist for one blade: nN = p%NumBlNds nodes of
// bladeOri = u%BladeMotion(k)%Orientation, rootOri = u%BladeRootMotion(k)%Orientation(:,:,1).
// oriAnn (9*nN) = m%orientationAnnulus(:,:,:,k). twist (double), toe, cant (R): NULL when absent.
int ofk_bi_nspt_r8(int nN, const double* hubOri, const double* rootOri, const double* bladeOri, double* oriAnn,
                   double* twist, double* toe, double* cant);
int ofk_bi_nspt_r4(int nN, const double* hubOri, const double* rootOri, const double* bladeOri, double* oriAnn,
                   double* twist, float* toe, float* cant);

// Calculate_MeshOrientation_LiftingLine for one blade (all outputs present).
int ofk_bi_ll_r8(int nN, const double* bladeOri, double* oriAnn, double* twist, double* toe, double* cant);
int ofk_bi_ll_r4(int nN, const double* bladeOri, double* oriAnn, double* twist, float* toe, float* cant);

// Calculate_MeshOrientation_Rel2Hub on nN = Mesh1%NNodes nodes: pos (3,nN) R Mesh1%Position,
// disp (3,nN) double TranslationDisp, hubPos (3) R, hubDisp (3) double, xhat (3) double.
// oriAnn (9*nN), relSave (3,nN), projSave (3,nN): double, NULL when absent.
int ofk_bi_rel2hub_r8(int nN, const double* pos, const double* disp, const double* hubPos, const double* hubDisp,
                      const double* xhat, double* oriAnn, double* relSave, double* projSave);
int ofk_bi_rel2hub_r4(int nN, const float* pos, const double* disp, const float* hubPos, const double* hubDisp,
                      const double* xhat, double* oriAnn, double* relSave, double* projSave);

// TwistToeCant_FromLocalPolar on nN = secMesh%NNodes nodes.
int ofk_bi_ttc_r8(int nN, const double* secOri, const double* rli, double* twist, double* toe, double* cant);
int ofk_bi_ttc_r4(int nN, const double* secOri, const double* rli, double* twist, float* toe, float* cant);

// SetSectAvgInflow's sector points of one blade (nN nodes, nPer = SA_nPerSec points per node):
// sectPos (3, nPer, nN) R; rA (3,nN) R out (r_A, the TwrInflArray points), may be NULL.
// rH (3) R = r_H, xhat (3) R = x_hat_disk, psiBwd = SA_PsiBwd, dpsi: as the shim computed them.
int ofk_bi_sect_points_r8(int nN, int nPer, const double* pos, const double* disp, const double* rH,
                          const double* xhat, double psiBwd, double dpsi, double* sectPos, double* rA);
int ofk_bi_sect_points_r4(int nN, int nPer, const float* pos, const double* disp, const float* rH,
                          const float* xhat, float psiBwd, float dpsi, float* sectPos, float* rA);

// avg(:,i) = sum(sectVel(:, 1:nPer, i) * wgt), i = 1..nNodes, gfortran's inline sum order.
int ofk_bi_sect_avg_r8(int nNodes, int nPer, const double* sectVel, double wgt, double* avg);
int ofk_bi_sect_avg_r4(int nNodes, int nPer, const float* sectVel, float wgt, float* avg);

// SetSectAvgInflow's batch buffers: the calling thread's scratch, grow-only (P6); no handle, no lock (serial calls
// take no handle, as S2/S3). key is not used (kept so that the interface does not change). sectPos (3,nPts),
// sectVel (3,nPts), rA (3,nNodes), avg (3,nNodes) of precision R. The pointers stay valid until the same thread
// asks for more, or calls ofk_bi_free. Returns 0, or -1.
int ofk_bi_sect_buffers_r8(const void* key, int nPts, int nNodes, double** sectPos, double** sectVel, double** rA,
                           double** avg);
int ofk_bi_sect_buffers_r4(const void* key, int nPts, int nNodes, float** sectPos, float** sectVel, float** rA,
                           float** avg);
// Release the calling thread's scratch (both precisions) and reset its count; key not used. Optional: the scratch
// is also released at thread exit.
void ofk_bi_free(const void* key);
// Number of (re)allocations of the calling thread's scratch of precision rk (8 or 4) since the last ofk_bi_free
// (P6 check); key not used.
long long ofk_bi_stats(const void* key, int rk);

// Test hooks (L0). mode: 0 strict, 1 fast, <0 environment. gemm: 0 blas, 1 fma, 2 plain, <0 environment.
void ofk_bi_set_variant(int mode, int gemm);

#ifdef __cplusplus
}
#endif

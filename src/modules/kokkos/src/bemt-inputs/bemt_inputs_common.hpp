// Unit bemt-inputs: what the mode TUs (bemt_inputs_strict.cpp / _fast.cpp, one body: bemt_inputs_body.hpp)
// and the dispatcher (bemt_inputs.cpp) share. No arithmetic here.
#pragma once

namespace ofk_bi {
// gemm variants of the LAPACK_gemm('n','t') 3x3 products: 0 BLAS dgemm_ (strict), 1 FMA chain, 2 plain
enum Gemm : int { gemm_blas = 0, gemm_fma = 1, gemm_plain = 2 };
// C(3,3) = A(3,3) * transpose(B(3,3)) through the process's dgemm_ (bemt_inputs.cpp). Same call as
// NWTC_LAPACK.f90 LAPACK_DGEMM('n','t', 1, A, B, 0, C): m = n = k = 3, lda = ldb = ldc = 3.
void blas_gemm_nt(const double* A, const double* B, double* C);
bool blas_available();

// K3/K4: one blade's mesh and inflow arrays (the caller's, registered per call: ofk_bi_blade_*). R = ReKi.
template <class R>
struct BladePtrs {
  const R* inflowVel = nullptr;     // RotInflow%Blade(k)%InflowVel (3,nN)
  const R* tvel = nullptr;          // u%BladeMotion(k)%TranslationVel (3,nN)
  const double* rootOri = nullptr;  // u%BladeRootMotion(k)%Orientation(:,:,1)
  const R* pos = nullptr;           // u%BladeMotion(k)%Position (3,nN)        (K4 only)
  const double* disp = nullptr;     // u%BladeMotion(k)%TranslationDisp (3,nN)  (K4 only)
  const double* ori = nullptr;      // u%BladeMotion(k)%Orientation (3,3,nN)    (K4 only)
  const R* rvel = nullptr;          // u%BladeMotion(k)%RotationVel (3,nN)     (K4 only)
  const R* rootPos = nullptr;       // u%BladeRootMotion(k)%Position(:,1)      (K4 only)
  const double* rootDisp = nullptr; // u%BladeRootMotion(k)%TranslationDisp(:,1) (K4 only)
};

// K4 (SetInputsForBEMT) arguments: inputs, then the outputs into m and m%BEMT_u(indx), all the caller's arrays.
template <class R>
struct BemtArgs {
  int nB, nN, apm, bemMod;
  R piBy2;
  const double* hubOri; const R* hubPos; const double* hubDisp; const R* hubRotVel;
  const R* dist;  // m%DisturbedInflow (3,nN,nB): DiskAvgValues
  const R* vin;   // m%SectAvgInflow if p_AD%SectAvg, else m%DisturbedInflow: Vx/Vy/Vz
  const BladePtrs<R>* bl;
  R *avgDiskVel, *avgDiskVelDist, *vDiskAvg, *vDotX, *yaw, *tilt;   // m
  double* oa; R *toe, *cant;                                        // m%orientationAnnulus, m%Toe, m%Cant
  R* V0; double* xhat; R *unDisk, *omega, *chi0, *psiSkewOffset, *psi_s, *rLocal, *drdz, *theta, *toeAngle,
      *cantAngle, *Vx, *Vy, *Vz, *xVelCorr, *omega_z, *TSR;          // m%BEMT_u(indx)
  double* work;   // scratch: thetaBladeNds (nN*nB), Azimuth (nB), elemPosRelToHub, elemPosRotorProj (3*nN each)
};
}  // namespace ofk_bi

// One declaration set per mode namespace (ODR: architecture.md §3).
#define OFK_BI_DECLARE(NS)                                                                                   \
  namespace ofk_bi {                                                                                         \
  namespace NS {                                                                                             \
  void pitch_azimuth(int gm, int nB, const double* hub, const double* root, double* theta);                  \
  template <class R>                                                                                         \
  void nspt(int gm, int nN, const double* hub, const double* root, const double* bo, double* oa, double* tw, \
            R* toe, R* cant);                                                                                \
  template <class R>                                                                                         \
  void ll(int nN, const double* bo, double* oa, double* tw, R* toe, R* cant);                                \
  template <class R>                                                                                         \
  void rel2hub(int nN, const R* pos, const double* disp, const R* hubPos, const double* hubDisp,             \
               const double* xhat, double* oa, double* rel, double* proj);                                   \
  template <class R>                                                                                         \
  void ttc(int nN, const double* so, const double* rli, double* tw, R* toe, R* cant);                        \
  template <class R>                                                                                         \
  void sect_points(int nN, int nPer, const R* pos, const double* disp, const R* rH, const R* xhat, R psiBwd, \
                   R dpsi, R* sp, R* rA);                                                                    \
  template <class R>                                                                                         \
  void sect_avg(int nNodes, int nPer, const R* v, R w, R* avg);                                              \
  template <class R>                                                                                         \
  void disk_avg(int nB, int nN, const double* hub, const R* dist, const BladePtrs<R>* bl, R* adv, R* advd,   \
                R* vda, R* vdx, double* xh, double* yh, double* zh, double* az);                             \
  template <class R>                                                                                         \
  void bemt(int gm, const BemtArgs<R>& a);                                                                   \
  }                                                                                                          \
  }

OFK_BI_DECLARE(strict)
OFK_BI_DECLARE(fast)

// Unit bemt-inputs: THE body (one source for strict and fast; architecture.md §2-3). Each function is the
// pin's routine (AeroDyn.f90 on 12fa3fc, NWTC_Num.f90 for EulerExtract/EulerConstruct) in its operation
// order. Traps reproduced on purpose (tests/bemt-inputs/unit.md, audit list):
//   - intrinsic matmul and dot_product start from +0 and add the products k ascending (gfortran's inline
//     expansion): 0 + (-0) = +0, so the sign of zero entries follows the pin (B1);
//   - LAPACK_gemm('n','t') products go through dgemm_ in strict mode (audit #6, decision #16);
//   - mixed kinds: Position (ReKi) + TranslationDisp (R8Ki) is summed in double and only then rounded
//     to ReKi where the pin assigns it to a ReKi variable (r_A, r_H: the shim passes r_H); toe and cant
//     are double angles rounded to ReKi;
//   - EqualRealNos with Tol = 100*EPSILON/2 of the argument's kind; SIGN(a,b) = copysign(|a|, b).
// No FMA contraction in either TU (ofk_kernels.cmake); fast mode differs only in the gemm products.
// Host execution space, serial: every call is at most a few hundred nodes (P4, card "Timing").
// Included once per mode TU, inside a mode namespace (ODR).
#pragma once

#include "bemt_inputs_common.hpp"

#include <cmath>

#define OFK_BI_INL inline __attribute__((always_inline))

namespace ofk_bi {
namespace OFK_BI_NS {
namespace {

OFK_BI_INL constexpr float tol_of(float) { return 100.0f * 1.1920928955078125e-7f / 2.0f; }
OFK_BI_INL constexpr double tol_of(double) { return 100.0 * 2.220446049250313080847263336181640625e-16 / 2.0; }

// NWTC_Num EqualRealNos4 / EqualRealNos8
template <class R>
OFK_BI_INL bool eqr(R a, R b) {
  const R s = std::fabs(a + b);
  const R fraction = (s > R(1)) ? s : R(1);
  return std::fabs(a - b) <= fraction * tol_of(a);
}

template <class T, class U>
OFK_BI_INL T dot3(const T* a, const U* b) {  // dot_product: from 0, i ascending
  T s = T(0);
  s = s + a[0] * b[0];
  s = s + a[1] * b[1];
  s = s + a[2] * b[2];
  return s;
}

// C = matmul(A, B) (intrinsic, gfortran inline order)
OFK_BI_INL void matmul33(const double* A, const double* B, double* C) {
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) {
      double s = 0.0;
      s = s + A[i] * B[3 * j];
      s = s + A[i + 3] * B[1 + 3 * j];
      s = s + A[i + 6] * B[2 + 3 * j];
      C[i + 3 * j] = s;
    }
}
// C = matmul(A, transpose(B)) (intrinsic)
OFK_BI_INL void matmul33_nt(const double* A, const double* B, double* C) {
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) {
      double s = 0.0;
      s = s + A[i] * B[j];
      s = s + A[i + 3] * B[j + 3];
      s = s + A[i + 6] * B[j + 6];
      C[i + 3 * j] = s;
    }
}
// LAPACK_gemm('n','t', 1, A, B, 0, C)
OFK_BI_INL void gemm_nt(int gm, const double* A, const double* B, double* C) {
  if (gm == gemm_blas) {
    blas_gemm_nt(A, B, C);
  } else if (gm == gemm_fma) {
    for (int j = 0; j < 3; ++j)
      for (int i = 0; i < 3; ++i) {
        double s = 0.0;  // from +0, as OpenBLAS's kernel accumulates (sign of zero, measured: card)
        s = std::fma(A[i], B[j], s);
        s = std::fma(A[i + 3], B[j + 3], s);
        s = std::fma(A[i + 6], B[j + 6], s);
        C[i + 3 * j] = s;
      }
  } else {
    for (int j = 0; j < 3; ++j)
      for (int i = 0; i < 3; ++i) {
        double s = A[i] * B[j];
        s = s + A[i + 3] * B[j + 3];
        s = s + A[i + 6] * B[j + 6];
        C[i + 3 * j] = s;
      }
  }
}

// NWTC_Num EulerConstructR8 (:1743-1791)
OFK_BI_INL void euler_construct(const double* th, double* M) {
  const double cx = std::cos(th[0]), sx = std::sin(th[0]);
  const double cy = std::cos(th[1]), sy = std::sin(th[1]);
  const double cz = std::cos(th[2]), sz = std::sin(th[2]);
  M[0] = cy * cz;
  M[1] = -cy * sz;
  M[2] = sy;
  M[3] = cx * sz + sx * sy * cz;
  M[4] = cx * cz - sx * sy * sz;
  M[5] = -sx * cy;
  M[6] = sx * sz - cx * sy * cz;
  M[7] = sx * cz + cx * sy * sz;
  M[8] = cx * cy;
}
// NWTC_Num EulerExtractR8 (:1900-1993); m(r,c) = M[(r-1) + 3(c-1)]
OFK_BI_INL void euler_extract(const double* M, double* th) {
  double cy = std::sqrt(M[0] * M[0] + M[1] * M[1]);
  if (eqr(cy, 0.0)) {
    th[1] = std::atan2(M[2], cy);
    th[2] = 0.0;
    th[0] = std::atan2(M[7], M[4]);
  } else {
    th[2] = std::atan2(-M[1], M[0]);
    double cz = std::cos(th[2]);
    double sz = std::sin(th[2]);
    if (eqr(cz, 0.0)) {
      cy = std::copysign(std::fabs(cy), -M[1] / sz);
    } else {
      cy = std::copysign(std::fabs(cy), M[0] / cz);
    }
    th[1] = std::atan2(M[2], cy);
    cz = std::cos(th[2]);
    sz = std::sin(th[2]);
    const double cx = sz * M[3] + cz * M[4];
    const double sx = sz * M[6] + cz * M[7];
    th[0] = std::atan2(sx, cx);
  }
}

}  // namespace

// StorePitchAndAzimuth :3964-3976 (angles only)
void pitch_azimuth(int gm, int nB, const double* hub, const double* root, double* theta) {
  for (int k = 0; k < nB; ++k) {
    double o[9];
    gemm_nt(gm, root + 9 * k, hub, o);
    euler_extract(o, theta + 3 * k);
  }
}

// Calculate_MeshOrientation_NoSweepPitchTwist :4074-4105, one blade
template <class R>
void nspt(int gm, int nN, const double* hub, const double* root, const double* bo, double* oa, double* tw, R* toe,
          R* cant) {
  double o[9], onp[9], th[3], e[9];
  gemm_nt(gm, root, hub, o);
  euler_extract(o, th);
  th[2] = 0.0;
  euler_construct(th, o);
  matmul33(o, hub, onp);
  for (int j = 0; j < nN; ++j) {
    gemm_nt(gm, bo + 9 * j, onp, o);
    euler_extract(o, th);
    if (cant) cant[j] = static_cast<R>(th[1]);
    if (tw) tw[j] = -th[2];
    if (toe) toe[j] = static_cast<R>(th[0]);
    th[0] = 0.0;
    th[2] = 0.0;
    euler_construct(th, e);
    matmul33(e, onp, oa + 9 * j);
  }
}

// Calculate_MeshOrientation_LiftingLine :4127-4139, one blade
template <class R>
void ll(int nN, const double* bo, double* oa, double* tw, R* toe, R* cant) {
  for (int j = 0; j < 9 * nN; ++j) oa[j] = bo[j];
  for (int j = 0; j < nN; ++j) {
    double o[9], th[3];
    matmul33_nt(bo + 9 * j, oa + 9 * j, o);
    euler_extract(o, th);
    tw[j] = -th[2];
    toe[j] = static_cast<R>(th[0]);
    cant[j] = static_cast<R>(th[1]);
  }
}

// Calculate_MeshOrientation_Rel2Hub :4021-4047
template <class R>
void rel2hub(int nN, const R* pos, const double* disp, const R* hubPos, const double* hubDisp, const double* xhat,
             double* oa, double* rel, double* proj) {
  double H[3];
  for (int c = 0; c < 3; ++c) H[c] = static_cast<double>(hubPos[c]) + hubDisp[c];
  for (int j = 0; j < nN; ++j) {
    double r[3], p[3];
    for (int c = 0; c < 3; ++c) r[c] = (static_cast<double>(pos[3 * j + c]) + disp[3 * j + c]) - H[c];
    const double s = dot3(xhat, r);
    for (int c = 0; c < 3; ++c) p[c] = r[c] - xhat[c] * s;
    if (oa) {
      const double n = std::sqrt(dot3(p, p));
      double z[3], y[3];
      for (int c = 0; c < 3; ++c) z[c] = p[c] / n;
      y[0] = z[1] * xhat[2] - z[2] * xhat[1];  // cross_product(z, x)
      y[1] = z[2] * xhat[0] - z[0] * xhat[2];
      y[2] = z[0] * xhat[1] - z[1] * xhat[0];
      double* A = oa + 9 * j;
      for (int c = 0; c < 3; ++c) {
        A[0 + 3 * c] = xhat[c];
        A[1 + 3 * c] = y[c];
        A[2 + 3 * c] = z[c];
      }
    }
    if (rel)
      for (int c = 0; c < 3; ++c) rel[3 * j + c] = r[c];
    if (proj)
      for (int c = 0; c < 3; ++c) proj[3 * j + c] = p[c];
  }
}

// TwistToeCant_FromLocalPolar :3991-3997
template <class R>
void ttc(int nN, const double* so, const double* rli, double* tw, R* toe, R* cant) {
  for (int j = 0; j < nN; ++j) {
    double o[9], th[3];
    matmul33_nt(so + 9 * j, rli + 9 * j, o);
    euler_extract(o, th);
    toe[j] = static_cast<R>(th[0]);
    cant[j] = static_cast<R>(th[1]);
    tw[j] = -th[2];
  }
}

// SetSectAvgInflow :3469-3488, one blade
template <class R>
void sect_points(int nN, int nPer, const R* pos, const double* disp, const R* rH, const R* xhat, R psiBwd, R dpsi,
                 R* sp, R* rA) {
  for (int j = 0; j < nN; ++j) {
    R a[3], h[3], para[3], perp[3];
    for (int c = 0; c < 3; ++c) a[c] = static_cast<R>(static_cast<double>(pos[3 * j + c]) + disp[3 * j + c]);
    for (int c = 0; c < 3; ++c) h[c] = a[c] - rH[c];
    const R s = dot3(xhat, h);
    for (int c = 0; c < 3; ++c) para[c] = s * xhat[c];
    for (int c = 0; c < 3; ++c) perp[c] = h[c] - para[c];
    const R n = std::sqrt(dot3(perp, perp));
    R* P = sp + 3 * nPer * j;
    if (eqr(n, R(0))) {
      for (int i = 0; i < nPer; ++i)
        for (int c = 0; c < 3; ++c) P[3 * i + c] = a[c];
    } else {
      R er[3], et[3];
      for (int c = 0; c < 3; ++c) er[c] = perp[c] / n;
      et[0] = xhat[1] * er[2] - xhat[2] * er[1];  // cross_product(x_hat_disk, e_r)
      et[1] = xhat[2] * er[0] - xhat[0] * er[2];
      et[2] = xhat[0] * er[1] - xhat[1] * er[0];
      for (int i = 0; i < nPer; ++i) {
        const R psi = psiBwd + static_cast<R>(i) * dpsi;
        const R nc = n * std::cos(psi);
        const R ns = n * std::sin(psi);
        for (int c = 0; c < 3; ++c) P[3 * i + c] = ((nc * er[c] + ns * et[c]) + para[c]) + rH[c];
      }
    }
    if (rA)
      for (int c = 0; c < 3; ++c) rA[3 * j + c] = a[c];
  }
}

// SetSectAvgInflow :3513-3515 for every node
template <class R>
void sect_avg(int nNodes, int nPer, const R* v, R w, R* avg) {
  for (int i = 0; i < nNodes; ++i) {
    const R* V = v + 3 * nPer * i;
    for (int c = 0; c < 3; ++c) {
      R s = R(0);
      for (int q = 0; q < nPer; ++q) s = s + V[3 * q + c] * w;
      avg[3 * i + c] = s;
    }
  }
}

#define OFK_BI_INST(R)                                                                                          \
  template void nspt<R>(int, int, const double*, const double*, const double*, double*, double*, R*, R*);       \
  template void ll<R>(int, const double*, double*, double*, R*, R*);                                            \
  template void rel2hub<R>(int, const R*, const double*, const R*, const double*, const double*, double*,       \
                           double*, double*);                                                                   \
  template void ttc<R>(int, const double*, const double*, double*, R*, R*);                                     \
  template void sect_points<R>(int, int, const R*, const double*, const R*, const R*, R, R, R*, R*);            \
  template void sect_avg<R>(int, int, const R*, R, R*);
OFK_BI_INST(double)
OFK_BI_INST(float)
#undef OFK_BI_INST

}  // namespace OFK_BI_NS
}  // namespace ofk_bi

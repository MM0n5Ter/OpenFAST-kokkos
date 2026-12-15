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
// K3 (DiskAvgValues) and K4 (SetInputsForBEMT): same arithmetic in both modes (K4 reaches the gemm only through
// nspt); sums sequential in the pin's order (audit #4); mixed ReKi/R8Ki kinds as gfortran promotes them.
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

namespace {
// ---- K3/K4 helpers. Mixed kinds follow gfortran: dot_product(ReKi, R8Ki) and Cross_ProductR4R8 promote each ReKi
// operand to double before the product; ReKi x ReKi stays in ReKi (TwoNormR4, Cross_ProductR4 in SP).
template <class T, class U>
OFK_BI_INL double dotd(const T* a, const U* b) {  // dot_product with an R8Ki operand: from 0, i ascending, in double
  double s = 0.0;
  s = s + static_cast<double>(a[0]) * static_cast<double>(b[0]);
  s = s + static_cast<double>(a[1]) * static_cast<double>(b[1]);
  s = s + static_cast<double>(a[2]) * static_cast<double>(b[2]);
  return s;
}
template <class R>
OFK_BI_INL R norm_r(const R* v) { return std::sqrt(dot3(v, v)); }  // TwoNorm of a ReKi vector
template <class T, class U>
OFK_BI_INL void crossd(const T* a, const U* b, double* c) {  // Cross_Product(R4R8|R8): double result
  c[0] = static_cast<double>(a[1]) * b[2] - static_cast<double>(a[2]) * b[1];
  c[1] = static_cast<double>(a[2]) * b[0] - static_cast<double>(a[0]) * b[2];
  c[2] = static_cast<double>(a[0]) * b[1] - static_cast<double>(a[1]) * b[0];
}
template <class R>
OFK_BI_INL void cross_r(const R* a, const R* b, R* c) {  // Cross_Product(ReKi, ReKi)
  c[0] = a[1] * b[2] - a[2] * b[1];
  c[1] = a[2] * b[0] - a[0] * b[2];
  c[2] = a[0] * b[1] - a[1] * b[0];
}
// MAX/MIN of finite values (gfortran MAX_EXPR/MIN_EXPR; NaN operands are not reproduced: card, K4 classes)
template <class R>
OFK_BI_INL R clamp1(R v) {
  const R lo = (v < R(1)) ? v : R(1);      // min(1, v)
  return (R(-1) < lo) ? lo : R(-1);        // max(-1, .)
}
}  // namespace

// DiskAvgValues :3867-3945 (K3). bl[k]: inflowVel, tvel, rootOri. yh == NULL: the optionals are absent (then zh and az
// are not used). Sums sequential, k outer, j inner (audit #4), in ReKi, both modes.
template <class R>
void disk_avg(int nB, int nN, const double* hub, const R* dist, const BladePtrs<R>* bl, R* adv, R* advd, R* vda,
              R* vdx, double* xh, double* yh, double* zh, double* az) {
  for (int c = 0; c < 3; ++c) { adv[c] = R(0); advd[c] = R(0); vda[c] = R(0); }
  *vdx = R(0);
  if (nB <= 0) return;
  for (int k = 0; k < nB; ++k)
    for (int j = 0; j < nN; ++j)
      for (int c = 0; c < 3; ++c) {
        advd[c] = advd[c] + dist[c + 3 * (j + nN * k)];
        adv[c] = adv[c] + bl[k].inflowVel[c + 3 * j];
      }
  const R n = static_cast<R>(nB * nN);
  for (int c = 0; c < 3; ++c) advd[c] = advd[c] / n;
  for (int c = 0; c < 3; ++c) adv[c] = adv[c] / n;
  R ve[3] = {R(0), R(0), R(0)};
  for (int k = 0; k < nB; ++k)
    for (int j = 0; j < nN; ++j)
      for (int c = 0; c < 3; ++c) ve[c] = ve[c] + bl[k].tvel[c + 3 * j];
  for (int c = 0; c < 3; ++c) ve[c] = ve[c] / n;
  for (int c = 0; c < 3; ++c) vda[c] = advd[c] - ve[c];
  for (int c = 0; c < 3; ++c) xh[c] = hub[3 * c];  // Orientation(1,:,1)
  *vdx = static_cast<R>(dotd(vda, xh));
  if (!yh) return;
  R tmp[3];
  for (int c = 0; c < 3; ++c) tmp[c] = static_cast<R>(static_cast<double>(*vdx) * xh[c] - static_cast<double>(vda[c]));
  const R sz = norm_r(tmp);
  if (eqr(sz, R(0))) {
    for (int c = 0; c < 3; ++c) { yh[c] = hub[1 + 3 * c]; zh[c] = hub[2 + 3 * c]; }
  } else {
    double cr[3];
    for (int c = 0; c < 3; ++c) yh[c] = static_cast<double>(tmp[c] / sz);
    crossd(vda, xh, cr);
    for (int c = 0; c < 3; ++c) zh[c] = cr[c] / static_cast<double>(sz);
  }
  for (int k = 0; k < nB; ++k) {
    R zr[3];
    for (int c = 0; c < 3; ++c) zr[c] = static_cast<R>(bl[k].rootOri[2 + 3 * c]);  // Orientation(3,:,1), to ReKi
    const R sy = static_cast<R>(-1.0 * dotd(zr, yh));
    const R s = static_cast<R>(dotd(zr, zh));
    if (eqr(sy, R(0)) && eqr(s, R(0))) az[k] = 0.0;
    else az[k] = static_cast<double>(std::atan2(sy, s));
  }
}

// SetInputsForBEMT :3548-3865 (K4) without StorePitchAndAzimuth (the shim calls it first: disjoint outputs) and without
// the UserProp copy (Fortran assignment, reallocation semantics). AeroProjMod is 1, 2 or 3 (the shim keeps WrScr+STOP).
template <class R>
void bemt(int gm, const BemtArgs<R>& a) {
  const int nB = a.nB, nN = a.nN;
  double* thB = a.work;            // thetaBladeNds(nN, nB)
  double* azm = thB + nN * nB;     // Azimuth(nB)
  double* rel = azm + nB;          // elemPosRelToHub(3, nN)
  double* proj = rel + 3 * nN;     // elemPosRotorProj(3, nN)
  double xh[3], yh[3], zh[3];
  disk_avg(nB, nN, a.hubOri, a.dist, a.bl, a.avgDiskVel, a.avgDiskVelDist, a.vDiskAvg, a.vDotX, xh, yh, zh, azm);
  const R* vda = a.vDiskAvg;
  for (int c = 0; c < 3; ++c) a.V0[c] = a.avgDiskVelDist[c];
  for (int c = 0; c < 3; ++c) a.xhat[c] = xh[c];
  if (a.apm == 1 || a.apm == 3) *a.unDisk = static_cast<R>(dotd(vda, xh));
  else *a.unDisk = static_cast<R>(dotd(a.avgDiskVel, xh));
  // yaw and tilt
  R xw[3], tD[3], tW[3], sk[3];
  R den = norm_r(vda);
  if (eqr(den, R(0))) { for (int c = 0; c < 3; ++c) xw[c] = R(0); }
  else { for (int c = 0; c < 3; ++c) xw[c] = vda[c] / den; }
  for (int c = 0; c < 3; ++c) { tD[c] = static_cast<R>(xh[c]); tW[c] = xw[c]; }
  tD[2] = R(0); tW[2] = R(0);
  den = norm_r(tD) * norm_r(tW);
  R yaw = eqr(den, R(0)) ? R(0) : std::acos(clamp1(dot3(tD, tW) / den));
  cross_r(tW, tD, sk);
  *a.yaw = std::copysign(yaw, sk[2]);  // SIGN(yaw, -0) = -|yaw|
  for (int c = 0; c < 3; ++c) { tD[c] = static_cast<R>(xh[c]); tW[c] = xw[c]; }
  tD[1] = R(0); tW[1] = R(0);
  den = norm_r(tD) * norm_r(tW);
  R tilt = eqr(den, R(0)) ? R(0) : std::acos(clamp1(dot3(tD, tW) / den));
  cross_r(tW, tD, sk);
  *a.tilt = std::copysign(tilt, sk[1]);
  *a.omega = static_cast<R>(dotd(a.hubRotVel, xh));
  // chi0
  den = norm_r(vda);
  if (eqr(R(0), den)) {
    *a.chi0 = R(0);
  } else {
    const R ratio = *a.vDotX / den;
    const R mn = (ratio < R(1)) ? ratio : R(1);      // max(min(ratio, 1), -1)
    R chi0 = std::acos((mn > R(-1)) ? mn : R(-1));
    double cr[3];
    crossd(vda, xh, cr);
    R S[3];
    for (int c = 0; c < 3; ++c) S[c] = static_cast<R>(cr[c]);
    const R sgn = (std::fabs(S[1]) > std::fabs(S[2])) ? std::copysign(R(1), S[1]) : std::copysign(R(1), S[2]);
    if (a.bemMod != 1) chi0 = std::copysign(chi0, sgn);  // BEMMod_2D = 1
    *a.chi0 = chi0;
  }
  // skew azimuth
  if (a.apm == 1 || a.apm == 3) {
    for (int k = 0; k < nB; ++k) a.psi_s[k] = static_cast<R>(azm[k]);
  } else {
    for (int k = 0; k < nB; ++k) {
      double o[9], t[9], th[3];
      rel2hub<R>(1, a.bl[k].rootPos, a.bl[k].rootDisp, a.hubPos, a.hubDisp, xh, o, nullptr, nullptr);
      for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) t[r + 3 * c] = o[c + 3 * r];
      euler_extract(t, th);
      a.psi_s[k] = static_cast<R>(-th[0]);
    }
    double wcd[3];
    crossd(xw, xh, wcd);
    const double mag = std::sqrt(dot3(wcd, wcd));
    if (mag <= static_cast<double>(R(0.01))) {   // 0.01_ReKi promoted to R8Ki
      *a.psiSkewOffset = a.piBy2;
    } else {
      double t[9], th[3];  // transpose(orientation): columns x_vec, y_vec, z_vec
      for (int c = 0; c < 3; ++c) { t[c] = xh[c]; t[6 + c] = wcd[c] / mag; }
      t[3] = t[7] * t[2] - t[8] * t[1];   // y_vec = cross_product(z_vec, x_vec)
      t[4] = t[8] * t[0] - t[6] * t[2];
      t[5] = t[6] * t[1] - t[7] * t[0];
      euler_extract(t, th);
      *a.psiSkewOffset = static_cast<R>(-th[0] + static_cast<double>(a.piBy2));
    }
  }
  // geometry: orientationAnnulus, twist, toe, cant, rLocal (drdz: polar)
  if (a.apm == 1 || a.apm == 3) {
    for (int k = 0; k < nB; ++k) {
      if (a.apm == 1)
        nspt<R>(gm, nN, a.hubOri, a.bl[k].rootOri, a.bl[k].ori, a.oa + 9 * nN * k, thB + nN * k, a.toe + nN * k,
                a.cant + nN * k);
      else
        ll<R>(nN, a.bl[k].ori, a.oa + 9 * nN * k, thB + nN * k, a.toe + nN * k, a.cant + nN * k);
    }
    for (int k = 0; k < nB; ++k) {
      rel2hub<R>(nN, a.bl[k].pos, a.bl[k].disp, a.hubPos, a.hubDisp, xh, nullptr, rel, proj);
      for (int j = 0; j < nN; ++j) a.rLocal[j + nN * k] = static_cast<R>(std::sqrt(dot3(proj + 3 * j, proj + 3 * j)));
    }
  } else {
    for (int k = 0; k < nB; ++k) {
      double* oak = a.oa + 9 * nN * k;
      rel2hub<R>(nN, a.bl[k].pos, a.bl[k].disp, a.hubPos, a.hubDisp, xh, oak, rel, proj);
      ttc<R>(nN, a.bl[k].ori, oak, thB + nN * k, a.toe + nN * k, a.cant + nN * k);
      for (int j = 0; j < nN; ++j) a.rLocal[j + nN * k] = static_cast<R>(std::sqrt(dot3(proj + 3 * j, proj + 3 * j)));
      for (int j = 1; j < nN; ++j) {
        double dr[3], dz[3];
        for (int c = 0; c < 3; ++c) {
          dr[c] = proj[3 * j + c] - proj[3 * (j - 1) + c];
          dz[c] = rel[3 * j + c] - rel[3 * (j - 1) + c];
        }
        const R dn = static_cast<R>(std::sqrt(dot3(dz, dz)));   // denom is ReKi
        if (eqr(dn, R(0))) a.drdz[j + nN * k] = R(0);
        else a.drdz[j + nN * k] = static_cast<R>(std::sqrt(dot3(dr, dr)) / static_cast<double>(dn));
      }
      a.drdz[nN * k] = a.drdz[1 + nN * k];
    }
  }
  // local blade angles
  for (int i = 0; i < nN * nB; ++i) a.theta[i] = static_cast<R>(thB[i]);
  if (a.apm == 1 || a.apm == 3) {
    for (int i = 0; i < nN * nB; ++i) { a.toeAngle[i] = R(0); a.cantAngle[i] = R(0); }
  } else {
    for (int i = 0; i < nN * nB; ++i) { a.toeAngle[i] = a.toe[i]; a.cantAngle[i] = a.cant[i]; }
  }
  // velocities in the annulus frame, omega_z
  for (int k = 0; k < nB; ++k)
    for (int j = 0; j < nN; ++j) {
      const int i = j + nN * k;
      const double* A = a.oa + 9 * i;
      R t[3];
      for (int c = 0; c < 3; ++c) t[c] = a.vin[c + 3 * i] - a.bl[k].tvel[c + 3 * j];
      const double r1[3] = {A[0], A[3], A[6]}, r2[3] = {A[1], A[4], A[7]}, r3[3] = {A[2], A[5], A[8]};
      a.Vx[i] = static_cast<R>(dotd(t, r1));
      a.Vy[i] = static_cast<R>(dotd(t, r2));
      a.Vz[i] = static_cast<R>(dotd(t, r3));
      a.xVelCorr[i] = R(0);
    }
  for (int k = 0; k < nB; ++k)
    for (int j = 0; j < nN; ++j) {
      const int i = j + nN * k;
      const double* A = a.oa + 9 * i;
      const double r3[3] = {A[2], A[5], A[8]};
      a.omega_z[i] = static_cast<R>(dotd(a.bl[k].rvel + 3 * j, r3));
    }
  // TSR
  if (eqr(*a.vDotX, R(0))) {
    *a.TSR = R(0);
  } else {
    R rmax = R(0);
    const int nBm = nB < 3 ? nB : 3;  // min(NumBlades, MaxBl), MaxBl = 3 (AeroDyn_IO_Params.f90:1885)
    for (int k = 0; k < nBm; ++k)
      for (int j = 0; j < nN; ++j) {
        const R r = a.rLocal[j + nN * k];
        rmax = (r > rmax) ? r : rmax;   // max(rmax, rLocal) (finite)
      }
    *a.TSR = *a.omega * rmax / *a.vDotX;
  }
}

#define OFK_BI_INST(R)                                                                                          \
  template void nspt<R>(int, int, const double*, const double*, const double*, double*, double*, R*, R*);       \
  template void ll<R>(int, const double*, double*, double*, R*, R*);                                            \
  template void rel2hub<R>(int, const R*, const double*, const R*, const double*, const double*, double*,       \
                           double*, double*);                                                                   \
  template void ttc<R>(int, const double*, const double*, double*, R*, R*);                                     \
  template void sect_points<R>(int, int, const R*, const double*, const R*, const R*, R, R, R*, R*);            \
  template void sect_avg<R>(int, int, const R*, R, R*);                                                        \
  template void disk_avg<R>(int, int, const double*, const R*, const BladePtrs<R>*, R*, R*, R*, R*, double*,   \
                            double*, double*, double*);                                                         \
  template void bemt<R>(int, const BemtArgs<R>&);
OFK_BI_INST(double)
OFK_BI_INST(float)
#undef OFK_BI_INST

}  // namespace OFK_BI_NS
}  // namespace ofk_bi

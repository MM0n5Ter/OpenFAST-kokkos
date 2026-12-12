// Unit rotor-outputs: THE body (architecture.md §2). Pin 12fa3fc AeroDyn.f90:
//   SetOutputsFromBEMT node (:4307-4354); SetOutputsFromFVW load assembly (:4452-4497); ADTwr_CalcOutput node
//   (:5892-5913); RotCalcNacelleDrag (:8426-8472); RotCavtCrit node (:2642-2663).
// The pin's operation order, every expression literally:
//   - left-to-right * and /; unary minus applied to the whole product (-cy*q*c = -((cy*q)*c); exact either way);
//     x**2 = x*x; the default-kind literal 0.5 is exact in both kinds;
//   - mixed kinds (audit #7): MATMUL of a ReKi vector with an R8Ki DCM is done in double as gfortran expands it
//     (s = +0, then s = s + a(k)*b(k,i) in k order) and rounded to ReKi once; in SetOutputsFromFVW's MHK branch the
//     double matmul result is summed with the ReKi buoyancy/inertia terms in double, left to right, then rounded;
//     in RotCalcNacelleDrag y + MATMUL(TRANSPOSE(O), f) is a double sum rounded once; ADTwr's xTower/yTower are
//     ReKi copies of Orientation rows (rounded in single precision) and its DOT_PRODUCTs are ReKi from +0;
//     RotCavtCrit's numerator is double (Position + TranslationDisp is R8), its denominator ReKi;
//   - zero components (forceAirfoil(3), momentAirfoil(1:2), force(3), moment(1:2), tmp(3)) still enter the
//     products (0*Inf = NaN);
//   - MATMUL(TRANSPOSE(O), v) is a libgfortran call (_gfortran_matmul_r8) whose summation depends on the CPU:
//     libFma selects plain, fused chain (Intel) or 2-wide + fused tail (AMD) (tvec_mat_d; the shim probes).
// No FMA contraction in any TU of this unit (class B on host; ofk_kernels.cmake).
//
// Included once per mode TU, inside a mode namespace (ODR, architecture.md §3).
#pragma once

#include "rotor_outputs_common.hpp"

#include <Kokkos_Core.hpp>

#include <cmath>

#if !defined(OFK_RO_NS)
#error "rotor_outputs_body.hpp is included only from a mode TU that defines OFK_RO_NS"
#endif

namespace ofk_ro {
namespace OFK_RO_NS {
namespace {

// matmul(v, O) for a ReKi 3-vector v and an R8 DCM: out(i) = sum_k v(k)*O(k,i), double, from +0
template <class R>
KOKKOS_INLINE_FUNCTION void vec_mat_d(const R* v, const double* O, double* out) {
  for (int i = 0; i < 3; ++i) {
    double s = 0.0;
    s = s + static_cast<double>(v[0]) * O[0 + 3 * i];
    s = s + static_cast<double>(v[1]) * O[1 + 3 * i];
    s = s + static_cast<double>(v[2]) * O[2 + 3 * i];
    out[i] = s;
  }
}
template <class R>
KOKKOS_INLINE_FUNCTION void vec_mat(const R* v, const double* O, R* out) {
  double d[3];
  vec_mat_d(v, O, d);
  for (int i = 0; i < 3; ++i) out[i] = static_cast<R>(d[i]);
}

// ---------------------------------------------------------------- SetOutputsFromBEMT, node j (:4307-4354)
template <class R>
KOKKOS_INLINE_FUNCTION void bemt_node(const BemtArgs<R>& a, int j) {
  const R aoa = a.aoa[j], Cl = a.cl[j], Cd = a.cd[j], Cm = a.cm[j];
  const R Cxa = Cl * Kokkos::cos(aoa) + Cd * Kokkos::sin(aoa);
  const R Cya = -(Cl * Kokkos::sin(aoa)) + Cd * Kokkos::cos(aoa);
  const R V = a.vrel[j];
  const R q = (R(0.5) * a.rho) * (V * V);
  const R c = a.chord[j];
  R fA[3], mA[3], f[3], m[3];
  fA[0] = (Cxa * q) * c;
  fA[1] = (Cya * q) * c;
  fA[2] = R(0);
  mA[0] = R(0);
  mA[1] = R(0);
  mA[2] = (Cm * q) * (c * c);
  a.M[j] = mA[2];
  f[0] = (a.cx[j] * q) * c;
  f[1] = -((a.cy[j] * q) * c);
  f[2] = (a.cz[j] * q) * c;
  m[0] = (a.cmx[j] * q) * (c * c);
  m[1] = (a.cmy[j] * q) * (c * c);
  m[2] = (a.cmz[j] * q) * (c * c);
  a.X[j] = f[0];
  a.Y[j] = f[1];
  a.Z[j] = f[2];
  a.Mx[j] = m[0];
  a.My[j] = m[1];
  a.Mz[j] = m[2];
  if (a.bem2D) {
    vec_mat(f, a.oA + 9 * j, a.yF + 3 * j);
    vec_mat(m, a.oA + 9 * j, a.yM + 3 * j);
  } else {
    vec_mat(fA, a.O + 9 * j, a.yF + 3 * j);
    vec_mat(mA, a.O + 9 * j, a.yM + 3 * j);
  }
}

// ---------------------------------------------------------------- SetOutputsFromFVW load assembly, node j (:4452-4497)
template <class R>
KOKKOS_INLINE_FUNCTION void fvw_node(const FvwArgs<R>& a, int j) {
  const R phi = a.phi[j];
  const R cp = Kokkos::cos(phi);
  const R sp = Kokkos::sin(phi);
  const R Cl = a.cl[j], Cd = a.cd[j], Cm = a.cm[j];
  const R Cx = Cl * cp + Cd * sp;
  const R Cy = Cl * sp - Cd * cp;
  const R V = a.vrel[j];
  const R q = (R(0.5) * a.rho) * (V * V);
  const R ch = a.chord[j];
  R f[3], m[3];
  f[0] = (Cx * q) * ch;
  f[1] = -((Cy * q) * ch);
  f[2] = R(0);  // force(3) = 0 (:4405)
  m[0] = R(0);  // moment(1:2) = 0 (:4406)
  m[1] = R(0);
  m[2] = (Cm * q) * (ch * ch);
  a.X[j] = f[0];
  a.Y[j] = f[1];
  a.Z[j] = R(0);
  a.Mx[j] = R(0);
  a.My[j] = R(0);
  a.Mz[j] = m[2];
  a.M[j] = m[2];
  if (!a.mhk) {
    vec_mat(f, a.oA + 9 * j, a.yF + 3 * j);
    vec_mat(m, a.oA + 9 * j, a.yM + 3 * j);
  } else {  // :4477-4478: double matmul + ReKi terms, summed in double left to right
    double dF[3], dM[3];
    vec_mat_d(f, a.oA + 9 * j, dF);
    vec_mat_d(m, a.oA + 9 * j, dM);
    for (int i = 0; i < 3; ++i) {
      const int k = 3 * j + i;
      a.yF[k] = static_cast<R>(((dF[i] + static_cast<double>(a.bF[k])) + static_cast<double>(a.FI[k])) +
                               static_cast<double>(a.FA[k]));
      a.yM[k] = static_cast<R>((dM[i] + static_cast<double>(a.bM[k])) + static_cast<double>(a.MA[k]));
    }
  }
  a.Cx[j] = Cx;
  a.Cy[j] = Cy;
}

// ---------------------------------------------------------------- ADTwr_CalcOutput, node j (:5892-5913)
template <class R>
KOKKOS_INLINE_FUNCTION void twr_node(const TwrArgs<R>& a, int j) {
  R V[3], xT[3], yT[3];
  for (int i = 0; i < 3; ++i) V[i] = a.inflow[3 * j + i] - a.tv[3 * j + i];
  const double* O = a.O + 9 * j;
  for (int i = 0; i < 3; ++i) {
    xT[i] = static_cast<R>(O[0 + 3 * i]);  // Orientation(1,:,j) stored to ReKi
    yT[i] = static_cast<R>(O[1 + 3 * i]);  // Orientation(2,:,j)
  }
  R VL[2];
  {
    R s = R(0);  // DOT_PRODUCT from +0
    s = s + V[0] * xT[0];
    s = s + V[1] * xT[1];
    s = s + V[2] * xT[2];
    VL[0] = s;
    s = R(0);
    s = s + V[0] * yT[0];
    s = s + V[1] * yT[1];
    s = s + V[2] * yT[2];
    VL[1] = s;
  }
  R nn = R(0);  // TwoNorm = SQRT(DOT_PRODUCT(v, v)) (NWTC_Num)
  nn = nn + VL[0] * VL[0];
  nn = nn + VL[1] * VL[1];
  const R W = Kokkos::sqrt(nn);
  a.W[j] = W;
  const R q = (((R(0.5) * a.cd[j]) * a.rho) * a.diam[j]) * W;
  R t[3];
  t[0] = q * VL[0];
  t[1] = q * VL[1];
  t[2] = R(0);
  vec_mat(t, O, a.yF + 3 * j);
  a.Xt[j] = t[0];
  a.Yt[j] = t[1];
  a.yM[3 * j + 0] = R(0);
  a.yM[3 * j + 1] = R(0);
  a.yM[3 * j + 2] = R(0);
}

// ---------------------------------------------------------------- host-only helpers
// NWTC_Num MPi2Pi_R4/_R8 (:4451-4496): Angle = MODULO(Angle, TwoPi); if (Angle > Pi) Angle = Angle - TwoPi.
// gfortran's real MODULO (disassembly of the pin's libnwtclibs.a): r = fmod(a, p); r == 0 -> copysign(0, p);
// else if ((a < 0) != (p < 0)) r = r + p.
template <class R>
inline R mpi2pi(R a, R pi, R twoPi) {
  R r = std::fmod(a, twoPi);
  if (r == R(0)) r = std::copysign(R(0), twoPi);
  else if ((a < R(0)) != (twoPi < R(0))) r = r + twoPi;
  if (r > pi) r = r - twoPi;
  return r;
}

// MATMUL(TRANSPOSE(O), v), double, as the process's libgfortran computes it (_gfortran_matmul_r8 general path,
// built with -ffast-math and dispatched by CPU; measured with tests/rotor-outputs/matmul_diag.f90, 200 000 random
// products each): libFma 0 = plain loop s = 0; s += O(k,i)*v(k); 1 = the same loop fused (Intel AVX2/AVX-512
// kernels: Sapphire Rapids); 2 = a 2-wide vector reduction of k = 1,2 then the k = 3 tail fused,
// fma(O(3,i), v(3), O(1,i)*v(1) + O(2,i)*v(2)) (AMD avx128_fma3 kernel: EPYC 7443). The shim probes which.
template <class R>
inline void tvec_mat_d(const R* v, const double* O, double* out, int libFma) {
  for (int i = 0; i < 3; ++i) {
    double s = 0.0;
    if (libFma == 1) {
      s = std::fma(O[0 + 3 * i], static_cast<double>(v[0]), s);
      s = std::fma(O[1 + 3 * i], static_cast<double>(v[1]), s);
      s = std::fma(O[2 + 3 * i], static_cast<double>(v[2]), s);
    } else if (libFma == 2) {
      // vector lanes start at +0 (fma(a, b, +0)), then the horizontal add
      s = (0.0 + O[0 + 3 * i] * static_cast<double>(v[0])) + (0.0 + O[1 + 3 * i] * static_cast<double>(v[1]));
      s = std::fma(O[2 + 3 * i], static_cast<double>(v[2]), s);
    } else {
      s = s + O[0 + 3 * i] * static_cast<double>(v[0]);
      s = s + O[1 + 3 * i] * static_cast<double>(v[1]);
      s = s + O[2 + 3 * i] * static_cast<double>(v[2]);
    }
    out[i] = s;
  }
}

// EqualRealNos Tol = 100*EPSILON/2 (NWTC_Num.f90:1624, :1658); exact in both kinds
inline constexpr float tol_of(float) { return 100.0f * 1.1920928955078125e-7f / 2.0f; }
inline constexpr double tol_of(double) { return 100.0 * 2.220446049250313080847263336181640625e-16 / 2.0; }
template <class R>
inline bool equal_real(R a, R b) {  // EqualRealNos4/8 (:1613-1678)
  const R s = std::fabs(a + b);
  const R fraction = s > R(1) ? s : (s != s ? s : R(1));  // MAX(ABS(a+b), 1)
  return std::fabs(a - b) <= fraction * tol_of(a);
}

// ---------------------------------------------------------------- functors of the device path
template <class R>
struct BemtFunctor {
  BemtArgs<R> a;
  KOKKOS_INLINE_FUNCTION void operator()(const int j) const { bemt_node(a, j); }
};
template <class R>
struct FvwFunctor {
  FvwArgs<R> a;
  KOKKOS_INLINE_FUNCTION void operator()(const int j) const { fvw_node(a, j); }
};
template <class R>
struct TwrFunctor {
  TwrArgs<R> a;
  KOKKOS_INLINE_FUNCTION void operator()(const int j) const { twr_node(a, j); }
};

template <class R>
void bemt_host_t(const BemtArgs<R>& a) {
  for (int j = 0; j < a.n; ++j) bemt_node(a, j);
}
template <class R>
void bemt_device_t(const BemtArgs<R>& a) {
  Kokkos::parallel_for("ofk_ro_bemt", Kokkos::RangePolicy<Kokkos::DefaultExecutionSpace>(0, a.n), BemtFunctor<R>{a});
  Kokkos::fence();
}
template <class R>
void fvw_host_t(const FvwArgs<R>& a) {
  for (int j = 0; j < a.n; ++j) fvw_node(a, j);
}
template <class R>
void fvw_device_t(const FvwArgs<R>& a) {
  Kokkos::parallel_for("ofk_ro_fvw", Kokkos::RangePolicy<Kokkos::DefaultExecutionSpace>(0, a.n), FvwFunctor<R>{a});
  Kokkos::fence();
}
template <class R>
void twr_host_t(const TwrArgs<R>& a) {
  for (int j = 0; j < a.n; ++j) twr_node(a, j);
}
template <class R>
void twr_device_t(const TwrArgs<R>& a) {
  Kokkos::parallel_for("ofk_ro_twr", Kokkos::RangePolicy<Kokkos::DefaultExecutionSpace>(0, a.n), TwrFunctor<R>{a});
  Kokkos::fence();
}

// ---------------------------------------------------------------- RotCalcNacelleDrag (:8426-8472), host
template <class R>
void nacdrag_t(int libFma, const R* inflow, const R* tv, const double* O, const R* c, const R* area, const R* cd,
             const R* ac, R* yF, R* yM, R* dragF, R* dragM, R* Fi, R* Mi) {
  const R rho = c[0], pi = c[1], twoPi = c[2];
  R h[3];
  for (int i = 0; i < 3; ++i) h[i] = inflow[i] - tv[i];
  // O(1,2,1) = O[3], O(1,1,1) = O[0], O(1,3,1) = O[6]; atan2 of R8 arguments, stored to ReKi
  R yaw = static_cast<R>(std::atan2(O[3], O[0]));
  yaw = mpi2pi(yaw, pi, twoPi);
  R total = std::atan2(h[1], h[0]) - yaw;
  total = mpi2pi(total, pi, twoPi);
  R tilt = static_cast<R>(-std::atan2(O[6], O[0]));  // -1 * atan2(...) in R8, stored to ReKi
  tilt = mpi2pi(tilt, pi, twoPi);
  R u[3];
  u[0] = std::fabs(std::cos(total));
  u[1] = std::fabs(std::sin(total));
  u[2] = std::fabs(std::sin(tilt));
  R aCd[3];
  for (int i = 0; i < 3; ++i) aCd[i] = area[i] * cd[i];
  R areaCd = R(0);  // DOT_PRODUCT from +0
  areaCd = areaCd + aCd[0] * u[0];
  areaCd = areaCd + aCd[1] * u[1];
  areaCd = areaCd + aCd[2] * u[2];
  const R forceMag = ((R(0.5) * rho) * ((h[0] * h[0]) + (h[1] * h[1]))) * areaCd;
  R f[3];
  for (int i = 0; i < 3; ++i) f[i] = u[i] * forceMag;
  f[0] = std::copysign(f[0], std::cos(total));  // SIGN(a, b) (gfortran: copysign)
  f[1] = std::copysign(f[1], std::sin(total));
  f[2] = std::copysign(f[2], std::sin(tilt));
  R m[3];  // CROSS_PRODUCT(NacDragAC, force) (NWTC_Num Cross_ProductR4/R8)
  m[0] = ac[1] * f[2] - ac[2] * f[1];
  m[1] = ac[2] * f[0] - ac[0] * f[2];
  m[2] = ac[0] * f[1] - ac[1] * f[0];
  double dF[3], dM[3];
  tvec_mat_d(f, O, dF, libFma);
  tvec_mat_d(m, O, dM, libFma);
  for (int i = 0; i < 3; ++i) yF[i] = static_cast<R>(static_cast<double>(yF[i]) + dF[i]);
  for (int i = 0; i < 3; ++i) yM[i] = static_cast<R>(static_cast<double>(yM[i]) + dM[i]);
  for (int i = 0; i < 3; ++i) dragF[i] = static_cast<R>(dF[i]);
  for (int i = 0; i < 3; ++i) dragM[i] = static_cast<R>(dM[i]);
  for (int i = 0; i < 3; ++i) Fi[i] = yF[i];
  for (int i = 0; i < 3; ++i) Mi[i] = yM[i];
}

// ---------------------------------------------------------------- RotCavtCrit, one blade (:2640-2665), host
template <class R>
int cavit_t(int n, const R* vrel, const R* cpmin, const R* pos, const double* disp, const R* c, int* warn, R* sig,
          R* sigCrit) {
  const R patm = c[0], g = c[1], msl = c[2], rho = c[3], pvap = c[4];
  for (int i = 0; i < n; ++i) {
    const R V = vrel[i];
    if (equal_real(V, R(0))) return i + 1;  // fatal 'Vrel cannot be zero ...': return (:2651-2652)
    const R s = -cpmin[i];                  // -1 * Cpmintemp
    const double z = std::fabs(static_cast<double>(pos[3 * i + 2]) + disp[3 * i + 2]);
    const double num = (static_cast<double>(patm) +
                        ((static_cast<double>(g) * (z + static_cast<double>(msl))) * static_cast<double>(rho))) -
                       static_cast<double>(pvap);
    const R den = (R(0.5) * rho) * (V * V);
    const R crit = static_cast<R>(num / static_cast<double>(den));
    if ((crit < s) && !warn[i]) warn[i] = 1;
    sig[i] = s;
    sigCrit[i] = crit;
  }
  return 0;
}

}  // namespace
}  // namespace OFK_RO_NS
}  // namespace ofk_ro

// non-template definitions matching the declarations (OFK_RO_DECLARE_R): forward to the templates
#define OFK_RO_DEFINE_R(R)                                                                                          \
  namespace ofk_ro {                                                                                                \
  namespace OFK_RO_NS {                                                                                             \
  void bemt_host(const BemtArgs<R>& a) { bemt_host_t<R>(a); }                                                         \
  void bemt_device(const BemtArgs<R>& a) { bemt_device_t<R>(a); }                                                     \
  void fvw_host(const FvwArgs<R>& a) { fvw_host_t<R>(a); }                                                            \
  void fvw_device(const FvwArgs<R>& a) { fvw_device_t<R>(a); }                                                        \
  void twr_host(const TwrArgs<R>& a) { twr_host_t<R>(a); }                                                            \
  void twr_device(const TwrArgs<R>& a) { twr_device_t<R>(a); }                                                        \
  void nacdrag(int libFma, const R* inflow, const R* tv, const double* O, const R* c, const R* area, const R* cd,    \
               const R* ac, R* yF, R* yM, R* dragF, R* dragM, R* Fi, R* Mi) {                                       \
    nacdrag_t<R>(libFma, inflow, tv, O, c, area, cd, ac, yF, yM, dragF, dragM, Fi, Mi);                               \
  }                                                                                                                 \
  int cavit(int n, const R* vrel, const R* cpmin, const R* pos, const double* disp, const R* c, int* warn, R* sig,  \
            R* sigCrit) {                                                                                           \
    return cavit_t<R>(n, vrel, cpmin, pos, disp, c, warn, sig, sigCrit);                                              \
  }                                                                                                                 \
  }                                                                                                                 \
  }
OFK_RO_DEFINE_R(double)
OFK_RO_DEFINE_R(float)

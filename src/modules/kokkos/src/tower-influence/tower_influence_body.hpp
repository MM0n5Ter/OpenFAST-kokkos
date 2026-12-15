// Unit tower-influence: THE body (architecture.md §2). One point = the pin's getLocalTowerProps
// (AeroDyn.f90:6219-6291) with TwrInfl_NearestLine2Element (:6298-6431) and TwrInfl_NearestPoint
// (:6437-6556), then CalculateTowerInfluence (:6142-6215) and the matmul of TwrInfl (:6072) /
// TwrInflArray (:6134), in the pin's operation order, every guard kept literally:
//   - DOT_PRODUCT and the inline MATMUL as gfortran expands them: s = 0, then s = s + a(i)*b(i) in i order;
//   - x**2 as x*x; left-to-right * and /; unary minus applied to the whole product (exact either way);
//   - the nearest-element search keeps element order and the first minimum (`dist < min_dist`, :6384);
//   - r_TowerBlade is the LAST on-element element's (:6381 runs for every on-element element, the
//     clearance :6261 uses it), even when another element is the nearest (audit #24, l0_twr_rlast);
//   - the node snap in single precision: REAL(elem_position, SiKi) + EqualRealNos4 (:6362-6368, #3);
//   - the Bak offset (x + 0.1) - 0.1 is not x: the shadow uses the restored value (:6177-6184, #2);
//   - mixed kinds: Position + TranslationDisp summed in double, then rounded to ReKi (:6345, :6478);
//     TwrInfl_NearestPoint's r_TowerBlade is (BNP - Position) [ReKi] - TranslationDisp [double] (:6503).
// No FMA in any TU of this unit (both modes are class B on host; ofk_kernels.cmake).
//
// Included once per mode TU, inside a mode namespace (ODR, architecture.md §3).
#pragma once

#include "tower_influence_common.hpp"

#include <Kokkos_Core.hpp>

#if !defined(OFK_TWR_NS)
#error "tower_influence_body.hpp is included only from a mode TU that defines OFK_TWR_NS"
#endif

namespace ofk_twr {
namespace OFK_TWR_NS {
// (no unnamed namespace: nvcc extended lambdas may not live in functions with internal linkage; the mode
// namespace already keeps the two instantiations apart)

KOKKOS_INLINE_FUNCTION constexpr float huge_of(float) { return 3.40282346638528859811704183484516925e+38f; }
KOKKOS_INLINE_FUNCTION constexpr double huge_of(double) { return 1.79769313486231570814527423731704357e+308; }
// EqualRealNos Tol = 100*EPSILON/2 (NWTC_Num.f90:1624, :1658); exact in both kinds
KOKKOS_INLINE_FUNCTION constexpr float tol_of(float) { return 100.0f * 1.1920928955078125e-7f / 2.0f; }
KOKKOS_INLINE_FUNCTION constexpr double tol_of(double) { return 100.0 * 2.220446049250313080847263336181640625e-16 / 2.0; }
// the literal 0.01_ReKi (:6280) in each kind
KOKKOS_INLINE_FUNCTION constexpr float c001_of(float) { return 0.01f; }
KOKKOS_INLINE_FUNCTION constexpr double c001_of(double) { return 0.01; }

// NWTC_Num EqualRealNos4 / EqualRealNos8 (:1613-1675)
template <class R>
KOKKOS_INLINE_FUNCTION bool equal_real_nos(R a, R b) {
  const R s = Kokkos::fabs(a + b);
  const R fraction = (s > R(1)) ? s : R(1);  // MAX(ABS(a+b), 1): a NaN here makes the test false either way
  return Kokkos::fabs(a - b) <= fraction * tol_of(a);
}

template <class R>
KOKKOS_INLINE_FUNCTION R dot3(const R* a, const R* b) {
  R s = R(0);
  s = s + a[0] * b[0];
  s = s + a[1] * b[1];
  s = s + a[2] * b[2];
  return s;
}

// The local frame shared by both options (:6397-6422 and :6509-6554): theta_tower_trans(:,1:2) from
// the relative wind V and the tower axis th3; den = 0 gives the degenerate frame.
template <class R>
KOKKOS_INLINE_FUNCTION bool frame(const R* V, R* th1, R* th2, R* th3, R& W) {
  R tmp[3];
  const R dv = dot3(V, th3);
  for (int c = 0; c < 3; ++c) tmp[c] = V[c] - dv * th3[c];
  const R den = Kokkos::sqrt(dot3(tmp, tmp));  // TwoNorm
  if (!equal_real_nos(den, R(0))) {
    for (int c = 0; c < 3; ++c) th1[c] = tmp[c] / den;
    tmp[0] = th3[1] * V[2] - th3[2] * V[1];  // cross_product (NWTC_Num.f90:570-572)
    tmp[1] = th3[2] * V[0] - th3[0] * V[2];
    tmp[2] = th3[0] * V[1] - th3[1] * V[0];
    for (int c = 0; c < 3; ++c) th2[c] = tmp[c] / den;
    W = dot3(V, th1);
    return true;
  }
  for (int c = 0; c < 3; ++c) th1[c] = th2[c] = th3[c] = R(0);
  W = R(0);
  return false;
}

// CalculateTowerInfluence (:6142-6215)
template <class R>
KOKKOS_INLINE_FUNCTION void influence(const Tower<R>& t, R xbar_in, R ybar, R zbar, R W, R Cd, R TI, R* v) {
  R uS = R(0), uP = R(0), vP = R(0);
  R xbar = xbar_in;
  if (Kokkos::fabs(zbar) < R(1) && t.potent != 0) {
    if (t.potent == 1) {  // TwrPotent_baseline
      const R s = xbar * xbar + ybar * ybar;
      const R denom = s * s;
      uP = (-(xbar * xbar) + ybar * ybar) / denom;
      vP = (-((R(2) * xbar) * ybar)) / denom;
    } else if (t.potent == 2) {  // TwrPotent_Bak
      xbar = xbar + t.c01;
      const R s = xbar * xbar + ybar * ybar;
      R denom = s * s;
      uP = (-(xbar * xbar) + ybar * ybar) / denom;
      vP = (-((R(2) * xbar) * ybar)) / denom;
      denom = t.twoPi * (xbar * xbar + ybar * ybar);
      uP = uP + (Cd * xbar) / denom;
      vP = vP + (Cd * ybar) / denom;
      xbar = xbar - t.c01;
    }
  }
  if (t.shadow == 1) {  // TwrShadow_Powles
    if (xbar > R(0) && Kokkos::fabs(zbar) < R(1)) {
      const R denom = Kokkos::sqrt(Kokkos::sqrt(xbar * xbar + ybar * ybar));
      if (Kokkos::fabs(ybar) < denom) {
        const R c = Kokkos::cos((t.piBy2 * ybar) / denom);
        uS = -((Cd / denom) * (c * c));
      }
    }
  } else if (t.shadow == 2) {  // TwrShadow_Eames
    if (xbar > R(0) && Kokkos::fabs(zbar) < R(1)) {
      R e = ybar / (TI * xbar);
      e = e * e;
      const R denom = (TI * xbar) * Kokkos::sqrt(t.twoPi);
      uS = -((Cd / denom) * Kokkos::exp(-(R(0.5) * e)));
    }
  }
  uS = (uS > R(-0.5)) ? uS : R(-0.5);  // max(u_TwrShadow, -0.5_ReKi) (:6207); NaN -> -0.5 (gfortran, L0 guards)
  v[0] = (uP + uS) * W;
  v[1] = vP * W;
  v[2] = R(0);
}

// One point: clearance, DisturbInflow and (when disturbed) matmul(theta_tower_trans, v).
template <class R>
KOKKOS_INLINE_FUNCTION void tower_point(const Tower<R>& t, const R* b, R& clr, bool& disturb, R* d) {
  R r[3] = {R(0), R(0), R(0)};  // r_TowerBlade as the pin leaves it
  R th1[3] = {R(0), R(0), R(0)}, th2[3] = {R(0), R(0), R(0)}, th3[3] = {R(0), R(0), R(0)};
  R W = R(0), xbar = R(0), ybar = R(0), zbar = R(0), D = R(0), Cd = R(0), TI = R(0);

  // option 1: nearest line2 element (TwrInfl_NearestLine2Element)
  bool found = false;
  R min_dist = huge_of(R(0));
  for (int e = 0; e < t.nE; ++e) {
    const int n1 = t.en[2 * e] - 1, n2 = t.en[2 * e + 1] - 1;
    const R* p1 = t.P + 3 * n1;
    const R* p2 = t.P + 3 * n2;
    const R nv[3] = {p2[0] - p1[0], p2[1] - p1[1], p2[2] - p1[2]};
    const R pv[3] = {b[0] - p1[0], b[1] - p1[1], b[2] - p1[2]};
    const R denom = dot3(nv, nv);
    R ep = dot3(nv, pv) / denom;
    bool on;
    if (ep >= R(0) && ep <= R(1)) {
      on = true;
    } else {
      const float es = static_cast<float>(ep);  // REAL(elem_position, SiKi)
      if (equal_real_nos(es, 1.0f)) {
        on = true;
        ep = R(1);
      } else if (equal_real_nos(es, 0.0f)) {
        on = true;
        ep = R(0);
      } else {
        on = false;
      }
    }
    if (on) {
      const R ep2 = R(1) - ep;
      for (int c = 0; c < 3; ++c) r[c] = (b[c] - ep2 * p1[c]) - ep * p2[c];
      const R dist = dot3(r, r);
      if (dist < min_dist) {
        found = true;
        min_dist = dist;
        R V[3];
        for (int c = 0; c < 3; ++c) V[c] = t.Vr[3 * n1 + c] * ep2 + t.Vr[3 * n2 + c] * ep;
        D = ep2 * t.D[n1] + ep * t.D[n2];
        Cd = ep2 * t.Cd[n1] + ep * t.Cd[n2];
        TI = ep2 * t.TI[n1] + ep * t.TI[n2];
        const R sq = Kokkos::sqrt(denom);
        for (int c = 0; c < 3; ++c) th3[c] = nv[c] / sq;
        if (frame(V, th1, th2, th3, W)) {
          xbar = (R(2) / D) * dot3(r, th1);
          ybar = (R(2) / D) * dot3(r, th2);
          zbar = R(0);
        } else {
          xbar = R(1);
          ybar = R(0);
          zbar = R(0);
        }
      }
    }
  }

  if (!found) {  // option 2: nearest node (TwrInfl_NearestPoint)
    R min_d = huge_of(R(0));
    int nm = 0;  // 1-based, 0 = none
    for (int n = 0; n < t.nT; ++n) {
      for (int c = 0; c < 3; ++c) r[c] = b[c] - t.P[3 * n + c];
      const R dist = dot3(r, r);
      if (dist < min_d) {
        min_d = dist;
        nm = n + 1;
      }
    }
    if (nm == 0) nm = 1;  // (:6496-6499; the verbose-level print is not reproduced)
    const int n1 = nm - 1;
    for (int c = 0; c < 3; ++c)
      r[c] = static_cast<R>(static_cast<double>(b[c] - t.Pos[3 * n1 + c]) - t.Disp[3 * n1 + c]);
    R V[3];
    for (int c = 0; c < 3; ++c) V[c] = t.Vr[3 * n1 + c];
    D = t.D[n1];
    Cd = t.Cd[n1];
    TI = t.TI[n1];
    for (int c = 0; c < 3; ++c) th3[c] = t.O3[3 * n1 + c];
    if (frame(V, th1, th2, th3, W)) {
      if (nm == 1 || nm == t.nT) {  // option 2b
        zbar = (R(2) / D) * dot3(r, th3);
        if (Kokkos::fabs(zbar) < R(1)) {
          const R cosTaper = Kokkos::cos(t.piBy2 * zbar);
          xbar = ((R(2) / D) * dot3(r, th1)) / cosTaper;
          ybar = ((R(2) / D) * dot3(r, th2)) / cosTaper;
        } else {
          xbar = R(1);
          ybar = R(0);
        }
      } else {  // option 2a
        xbar = (R(2) / D) * dot3(r, th1);
        ybar = (R(2) / D) * dot3(r, th2);
        zbar = R(0);
      }
    } else {
      xbar = R(1);
      ybar = R(0);
      zbar = R(0);
    }
  }

  // getLocalTowerProps (:6261-6289)
  clr = Kokkos::sqrt(dot3(r, r)) - R(0.5) * D;
  if (clr > R(20) * D) {
    disturb = false;
  } else if (clr <= c001_of(R(0)) * D) {
    disturb = false;
  } else {
    disturb = true;
  }
  if (disturb) {
    R v[3];
    influence(t, xbar, ybar, zbar, W, Cd, TI, v);
    for (int c = 0; c < 3; ++c) {
      R s = R(0);
      s = s + th1[c] * v[0];
      s = s + th2[c] * v[1];
      s = s + th3[c] * v[2];
      d[c] = s;
    }
  }
}

template <class R>
KOKKOS_INLINE_FUNCTION void point_update(const Tower<R>& t, int i, const R* pts, R* inflow, R* clr) {
  const R b[3] = {pts[3 * i], pts[3 * i + 1], pts[3 * i + 2]};
  R c = R(0), d[3] = {R(0), R(0), R(0)};
  bool disturb = false;
  tower_point(t, b, c, disturb, d);
  if (clr) clr[i] = c;
  if (disturb) {
    inflow[3 * i] = inflow[3 * i] + d[0];
    inflow[3 * i + 1] = inflow[3 * i + 1] + d[1];
    inflow[3 * i + 2] = inflow[3 * i + 2] + d[2];
  }
}

template <class R>
void prepare_t(int nT, const R* pos, const double* disp, const double* ori3, const R* infl, const R* vel, R* P, R* Vr,
               R* O3) {
  for (int k = 0; k < 3 * nT; ++k) {
    P[k] = static_cast<R>(static_cast<double>(pos[k]) + disp[k]);  // real(Position + TranslationDisp, ReKi)
    Vr[k] = infl[k] - vel[k];                                      // InflowVel - TranslationVel
    O3[k] = static_cast<R>(ori3[k]);                               // Orientation(3,:,n) -> ReKi
  }
}

template <class R>
void run_host_t(const Tower<R>& t, int n, const R* pts, R* inflow, R* clr, bool par) {
  if (par) {
    Kokkos::parallel_for("ofk_twr_host", Kokkos::RangePolicy<Kokkos::DefaultHostExecutionSpace>(0, n),
                         [=](const int i) { point_update(t, i, pts, inflow, clr); });
    Kokkos::DefaultHostExecutionSpace().fence("ofk_twr_host");
  } else {
    for (int i = 0; i < n; ++i) point_update(t, i, pts, inflow, clr);
  }
}

template <class R>
void run_device_t(const Tower<R>& t, int n, const R* pts, R* inflow, R* clr) {
  Kokkos::parallel_for(
      "ofk_twr_device", Kokkos::RangePolicy<Kokkos::DefaultExecutionSpace>(0, n),
      KOKKOS_LAMBDA(const int i) { point_update(t, i, pts, inflow, clr); });
  Kokkos::DefaultExecutionSpace().fence("ofk_twr_device");
}

// SetDisturbedInflow :3391-3397: dot_product(ReKi, R8Ki) is evaluated in double, then stored to ReKi
template <class R>
void skew_t(int n, R* a, const double* x) {
  for (int i = 0; i < n; ++i) {
    double s = 0.0;
    s = s + static_cast<double>(a[3 * i]) * x[0];
    s = s + static_cast<double>(a[3 * i + 1]) * x[1];
    s = s + static_cast<double>(a[3 * i + 2]) * x[2];
    for (int c = 0; c < 3; ++c) a[3 * i + c] = static_cast<R>(s * x[c]);
  }
}

void prepare(int nT, const double* pos, const double* disp, const double* ori3, const double* infl, const double* vel,
             double* P, double* Vr, double* O3) {
  prepare_t(nT, pos, disp, ori3, infl, vel, P, Vr, O3);
}
void prepare(int nT, const float* pos, const double* disp, const double* ori3, const float* infl, const float* vel,
             float* P, float* Vr, float* O3) {
  prepare_t(nT, pos, disp, ori3, infl, vel, P, Vr, O3);
}
void run_host(const Tower<double>& t, int n, const double* pts, double* inflow, double* clr, bool par) {
  run_host_t(t, n, pts, inflow, clr, par);
}
void run_host(const Tower<float>& t, int n, const float* pts, float* inflow, float* clr, bool par) {
  run_host_t(t, n, pts, inflow, clr, par);
}
void run_device(const Tower<double>& t, int n, const double* pts, double* inflow, double* clr) {
  run_device_t(t, n, pts, inflow, clr);
}
void run_device(const Tower<float>& t, int n, const float* pts, float* inflow, float* clr) {
  run_device_t(t, n, pts, inflow, clr);
}
void skew(int n, double* inflow, const double* xhat) { skew_t(n, inflow, xhat); }
void skew(int n, float* inflow, const double* xhat) { skew_t(n, inflow, xhat); }

}  // namespace OFK_TWR_NS
}  // namespace ofk_twr

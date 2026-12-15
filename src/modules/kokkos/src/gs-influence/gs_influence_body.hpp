// Unit gs-influence: THE body (architecture.md §2). Pin 12fa3fc AeroDyn.f90:
//   one blade node (GSInfl :6605-6738): for every member in order, getLocalGSProps (:6832-6901) with
//   GSInfl_NearestLine2Element (:6907-7043) / GSInfl_NearestPoint (:7052-7192), CalculateGSInfluence
//   (:6744-6828), the two matmuls, the |v|^6 partition-of-unity blend of the potential flow and the
//   root-sum-square of the shadow; then the add into DisturbedInflow;
//   the loads (ADGS_CalcOutput :5922-5978).
// The pin's operation order, every guard kept literally:
//   - DOT_PRODUCT and the inline MATMUL as gfortran expands them: s = 0, then s = s + a(i)*b(i) in i order;
//   - x**2 as x*x; left-to-right * and /; unary minus applied to the whole product (exact either way);
//   - dot_product(v_pot,v_pot) ** (0.5_ReKi*GSBlendExp): a REAL exponent (3.0 after folding), so libm pow,
//     not x*x*x (gcc folds pow(x,c) to multiplications only for c in {-1,0,0.5,1,2} without -ffast-math);
//   - the searches keep element / member-node order and the first minimum (`dist < min_dist`, :6995, :7108);
//   - r_GSBlade is the LAST on-element element's (:6992 runs for every on-element element; the clearance
//     :6875 uses it) even when another element is the nearest (as tower audit #24);
//   - the node snap in single precision: REAL(elem_position, SiKi) + EqualRealNos4 (:6973-6979);
//   - mixed kinds: Position + TranslationDisp summed in double, rounded to ReKi (:6956, :7101, :5954);
//     NearestPoint's r_GSBlade is (BNP - Position) [ReKi] - TranslationDisp [double] (:7127); its member axis
//     is (Pos+Disp)(nB) - (Pos+Disp)(nA) in double, rounded to ReKi (:7144);
//   - min(m%GSClrnc, GSClrnc) (:6685) and max(u, -0.5) (:6816) as gfortran's MIN_EXPR/MAX_EXPR on x86
//     (first operand if the comparison holds, else the second: L0 nonfinite cases);
//   - the GS strike (:6878, :6682): the member loop stops at the first member with clearance <= 0; the
//     clearance returned is then the minimum over the members before it (HUGE if none).
// Where this differs from the tower body (tower_influence_body.hpp), by the pin's own expressions:
//   - diameter 2*R interpolated as (ep2*2)*R1 + (ep*2)*R2 (:7002), per member slot, not per global node;
//   - NearestPoint always tapers (no option 2a; any member node), axis from the adjacent element (:7137-7146),
//     not from Orientation;
//   - potential flow and shadow returned separately (:6819-6825) and blended across members (:6698-6726).
// equal_real_nos, dot3, frame and the potential/shadow formulas are textually the tower body's (same pin
// expressions); they are repeated here, not shared, so that this unit does not edit tower-influence/.
// No FMA in any TU of this unit (both modes are class B on host; ofk_kernels.cmake).
//
// Included once per mode TU, inside a mode namespace (ODR, architecture.md §3).
#pragma once

#include "gs_influence_common.hpp"

#include <Kokkos_Core.hpp>

#if !defined(OFK_GS_NS)
#error "gs_influence_body.hpp is included only from a mode TU that defines OFK_GS_NS"
#endif

namespace ofk_gs {
namespace OFK_GS_NS {

KOKKOS_INLINE_FUNCTION constexpr float huge_of(float) { return 3.40282346638528859811704183484516925e+38f; }
KOKKOS_INLINE_FUNCTION constexpr double huge_of(double) { return 1.79769313486231570814527423731704357e+308; }
// EqualRealNos Tol = 100*EPSILON/2 (NWTC_Num.f90:1624, :1658); exact in both kinds
KOKKOS_INLINE_FUNCTION constexpr float tol_of(float) { return 100.0f * 1.1920928955078125e-7f / 2.0f; }
KOKKOS_INLINE_FUNCTION constexpr double tol_of(double) { return 100.0 * 2.220446049250313080847263336181640625e-16 / 2.0; }
// the literal 0.01_ReKi (:6893) in each kind
KOKKOS_INLINE_FUNCTION constexpr float c001_of(float) { return 0.01f; }
KOKKOS_INLINE_FUNCTION constexpr double c001_of(double) { return 0.01; }

// NWTC_Num EqualRealNos4 / EqualRealNos8 (:1613-1675)
template <class R>
KOKKOS_INLINE_FUNCTION bool equal_real_nos(R a, R b) {
  const R s = Kokkos::fabs(a + b);
  const R fraction = (s > R(1)) ? s : R(1);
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

// The local frame of both options (:7010-7033 and :7148-7188): theta_GS_trans(:,1:2) from the relative wind V
// and the member axis th3; den = 0 (EqualRealNos) gives the degenerate frame theta_GS_trans = 0.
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

// CalculateGSInfluence (:6744-6828): v_pot and v_shad in the member-local frame
template <class R>
KOKKOS_INLINE_FUNCTION void influence(const GS<R>& g, R xbar_in, R ybar, R zbar, R W, R Cd, R TI, R* vp, R* vs) {
  R uS = R(0), uP = R(0), vP = R(0);
  R xbar = xbar_in;
  if (Kokkos::fabs(zbar) < R(1) && g.potent != 0) {
    if (g.potent == 1) {  // GSPotent_baseline
      const R s = xbar * xbar + ybar * ybar;
      const R denom = s * s;
      uP = (-(xbar * xbar) + ybar * ybar) / denom;
      vP = (-((R(2) * xbar) * ybar)) / denom;
    } else if (g.potent == 2) {  // GSPotent_Bak
      xbar = xbar + g.c01;
      const R s = xbar * xbar + ybar * ybar;
      R denom = s * s;
      uP = (-(xbar * xbar) + ybar * ybar) / denom;
      vP = (-((R(2) * xbar) * ybar)) / denom;
      denom = g.twoPi * (xbar * xbar + ybar * ybar);
      uP = uP + (Cd * xbar) / denom;
      vP = vP + (Cd * ybar) / denom;
      xbar = xbar - g.c01;
    }
  }
  if (g.shadow == 1) {  // GSShadow_Powles
    if (xbar > R(0) && Kokkos::fabs(zbar) < R(1)) {
      const R denom = Kokkos::sqrt(Kokkos::sqrt(xbar * xbar + ybar * ybar));
      if (Kokkos::fabs(ybar) < denom) {
        const R c = Kokkos::cos((g.piBy2 * ybar) / denom);
        uS = -((Cd / denom) * (c * c));
      }
    }
  } else if (g.shadow == 2) {  // GSShadow_Eames
    if (xbar > R(0) && Kokkos::fabs(zbar) < R(1)) {
      R e = ybar / (TI * xbar);
      e = e * e;
      const R denom = (TI * xbar) * Kokkos::sqrt(g.twoPi);
      uS = -((Cd / denom) * Kokkos::exp(-(R(0.5) * e)));
    }
  }
  uS = (uS > R(-0.5)) ? uS : R(-0.5);  // max(u_GSShadow, -0.5_ReKi) (:6816)
  vp[0] = uP * W;
  vp[1] = vP * W;
  vp[2] = R(0);
  vs[0] = uS * W;
  vs[1] = R(0);
  vs[2] = R(0);
}

// getLocalGSProps (:6832-6901) for member m: frame, W, xbar/ybar/zbar, Cd, TI, clearance, DisturbInflow
template <class R>
KOKKOS_INLINE_FUNCTION void member_props(const GS<R>& g, int m, const R* b, R* th1, R* th2, R* th3, R& W, R& xbar,
                                         R& ybar, R& zbar, R& Cd, R& TI, R& clr, bool& disturb) {
  R r[3] = {R(0), R(0), R(0)};  // r_GSBlade as the pin leaves it
  R D = R(0);
  const int o = g.off[m];
  const int nE = g.off[m + 1] - o - 1;

  // option 1: nearest line2 element of this member (GSInfl_NearestLine2Element)
  bool found = false;
  R min_dist = huge_of(R(0));
  for (int e = 0; e < nE; ++e) {
    const int n1 = g.idx[o + e] - 1, n2 = g.idx[o + e + 1] - 1;
    const R* p1 = g.P + 3 * n1;
    const R* p2 = g.P + 3 * n2;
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
        for (int c = 0; c < 3; ++c) V[c] = g.Vr[3 * n1 + c] * ep2 + g.Vr[3 * n2 + c] * ep;
        D = (ep2 * R(2)) * g.Rm[o + e] + (ep * R(2)) * g.Rm[o + e + 1];
        Cd = ep2 * g.Cd[o + e] + ep * g.Cd[o + e + 1];
        TI = ep2 * g.TI[o + e] + ep * g.TI[o + e + 1];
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

  if (!found) {  // option 2: nearest node of this member (GSInfl_NearestPoint)
    R min_d = huge_of(R(0));
    int jm = 0;  // member-local node, 1-based, 0 = none
    for (int j = 0; j <= nE; ++j) {
      const int n = g.idx[o + j] - 1;
      for (int c = 0; c < 3; ++c) r[c] = b[c] - g.P[3 * n + c];
      const R dist = dot3(r, r);
      if (dist < min_d) {
        min_d = dist;
        jm = j + 1;
      }
    }
    if (jm == 0) jm = 1;  // (:7119-7123; the verbose-level print is not reproduced)
    const int n1 = g.idx[o + jm - 1] - 1;
    for (int c = 0; c < 3; ++c)
      r[c] = static_cast<R>(static_cast<double>(b[c] - g.Pos[3 * n1 + c]) - g.Disp[3 * n1 + c]);
    R V[3];
    for (int c = 0; c < 3; ++c) V[c] = g.Vr[3 * n1 + c];
    D = R(2) * g.Rm[o + jm - 1];
    Cd = g.Cd[o + jm - 1];
    TI = g.TI[o + jm - 1];
    int nA, nB;
    if (jm == nE + 1) {
      nA = g.idx[o + jm - 2] - 1;
      nB = g.idx[o + jm - 1] - 1;
    } else {
      nA = g.idx[o + jm - 1] - 1;
      nB = g.idx[o + jm] - 1;
    }
    R z[3];
    for (int c = 0; c < 3; ++c)
      z[c] = static_cast<R>((static_cast<double>(g.Pos[3 * nB + c]) + g.Disp[3 * nB + c]) -
                            (static_cast<double>(g.Pos[3 * nA + c]) + g.Disp[3 * nA + c]));
    const R nz = Kokkos::sqrt(dot3(z, z));  // TwoNorm(zaxis)
    for (int c = 0; c < 3; ++c) th3[c] = z[c] / nz;
    if (frame(V, th1, th2, th3, W)) {
      zbar = (R(2) / D) * dot3(r, th3);
      if (Kokkos::fabs(zbar) < R(1)) {
        const R cosTaper = Kokkos::cos(g.piBy2 * zbar);
        xbar = ((R(2) / D) * dot3(r, th1)) / cosTaper;
        ybar = ((R(2) / D) * dot3(r, th2)) / cosTaper;
      } else {
        xbar = R(1);
        ybar = R(0);
      }
    } else {
      xbar = R(1);
      ybar = R(0);
      zbar = R(0);
    }
  }

  clr = Kokkos::sqrt(dot3(r, r)) - R(0.5) * D;  // (:6875)
  if (clr > R(20) * D) {
    disturb = false;
  } else if (clr <= c001_of(R(0)) * D) {
    disturb = false;
  } else {
    disturb = true;
  }
}

// One blade node of GSInfl (:6667-6732). Returns the strike flag; on a strike, inflow is not touched and clr is
// the clearance minimum over the members before the striking one.
template <class R>
KOKKOS_INLINE_FUNCTION int gs_point(const GS<R>& g, const R* b, R* inflow, R& clrOut) {
  R ws[3] = {R(0), R(0), R(0)}, wt = R(0), ss[3] = {R(0), R(0), R(0)}, sq = R(0);
  R gc = huge_of(R(0));  // m%GSClrnc(j,k) = HUGE(1.0_ReKi) (:6676)
  for (int m = 0; m < g.nMem; ++m) {
    R th1[3] = {R(0), R(0), R(0)}, th2[3] = {R(0), R(0), R(0)}, th3[3] = {R(0), R(0), R(0)};
    R W = R(0), xbar = R(0), ybar = R(0), zbar = R(0), Cd = R(0), TI = R(0), c = R(0);
    bool disturb = false;
    member_props(g, m, b, th1, th2, th3, W, xbar, ybar, zbar, Cd, TI, c, disturb);
    if (c <= R(0)) {  // getLocalGSProps :6878 then GSInfl :6682-6683: fatal, return before :6685
      clrOut = gc;
      return 1;
    }
    gc = (gc < c) ? gc : c;  // min( m%GSClrnc(j,k), GSClrnc ) (:6685)
    if (disturb) {
      R vp[3], vs[3];
      influence(g, xbar, ybar, zbar, W, Cd, TI, vp, vs);
      R gp[3], gq[3];
      for (int k = 0; k < 3; ++k) {  // matmul( theta_GS_trans, v ) (:6691-6692)
        R s = R(0);
        s = s + th1[k] * vp[0];
        s = s + th2[k] * vp[1];
        s = s + th3[k] * vp[2];
        gp[k] = s;
        R t = R(0);
        t = t + th1[k] * vs[0];
        t = t + th2[k] * vs[1];
        t = t + th3[k] * vs[2];
        gq[k] = t;
      }
      const R w = Kokkos::pow(dot3(gp, gp), R(3));  // dot_product(v_pot,v_pot) ** (0.5_ReKi*GSBlendExp) (:6698)
      for (int k = 0; k < 3; ++k) ws[k] = ws[k] + w * gp[k];
      wt = wt + w;
      for (int k = 0; k < 3; ++k) ss[k] = ss[k] + gq[k];
      sq = sq + dot3(gq, gq);
    }
  }
  R vr[3] = {R(0), R(0), R(0)};
  if (g.potent != 0) {
    if (wt > R(0)) {
      for (int k = 0; k < 3; ++k) vr[k] = vr[k] + ws[k] / wt;
    }
  }
  if (g.shadow != 0) {
    const R nrm = Kokkos::sqrt(dot3(ss, ss));  // TwoNorm( v_shad_sum )
    if (nrm > R(0)) {
      const R rs = Kokkos::sqrt(sq);
      for (int k = 0; k < 3; ++k) vr[k] = vr[k] + (rs * ss[k]) / nrm;
    }
  }
  for (int k = 0; k < 3; ++k) inflow[k] = inflow[k] + vr[k];  // (:6732), also when vr = 0 (-0 + 0 = +0)
  clrOut = gc;
  return 0;
}

template <class R>
KOKKOS_INLINE_FUNCTION void point_update(const GS<R>& g, int i, const R* pts, R* inflow, R* clr, int* flag) {
  const R b[3] = {pts[3 * i], pts[3 * i + 1], pts[3 * i + 2]};
  R c = R(0);
  flag[i] = gs_point(g, b, inflow + 3 * i, c);
  clr[i] = c;
}

template <class R>
void prepare_t(int nG, const R* pos, const double* disp, const R* infl, const R* vel, R* P, R* Vr) {
  for (int k = 0; k < 3 * nG; ++k) {
    P[k] = static_cast<R>(static_cast<double>(pos[k]) + disp[k]);  // real(Position + TranslationDisp, ReKi)
    Vr[k] = infl[k] - vel[k];                                      // GSInflow%InflowVel - TranslationVel
  }
}

template <class R>
void run_host_t(const GS<R>& g, int n, const R* pts, R* inflow, R* clr, int* flag, bool par) {
  if (par) {
    Kokkos::parallel_for("ofk_gs_host", Kokkos::RangePolicy<Kokkos::DefaultHostExecutionSpace>(0, n),
                         [=](const int i) { point_update(g, i, pts, inflow, clr, flag); });
    Kokkos::DefaultHostExecutionSpace().fence("ofk_gs_host");
  } else {
    for (int i = 0; i < n; ++i) point_update(g, i, pts, inflow, clr, flag);
  }
}

template <class R>
void run_device_t(const GS<R>& g, int n, const R* pts, R* inflow, R* clr, int* flag) {
  Kokkos::parallel_for(
      "ofk_gs_device", Kokkos::RangePolicy<Kokkos::DefaultExecutionSpace>(0, n),
      KOKKOS_LAMBDA(const int i) { point_update(g, i, pts, inflow, clr, flag); });
  Kokkos::DefaultExecutionSpace().fence("ofk_gs_device");
}

// ADGS_CalcOutput (:5946-5976) after the zeroing (done by the shim): members in order, elements in order
template <class R>
void load_t(const GS<R>& g, R density, R* F) {
  for (int m = 0; m < g.nMem; ++m) {
    const int o = g.off[m];
    const int nE = g.off[m + 1] - o - 1;
    for (int j = 0; j < nE; ++j) {
      const int j1 = g.idx[o + j] - 1, j2 = g.idx[o + j + 1] - 1;
      const R* p1 = g.P + 3 * j1;
      const R* p2 = g.P + 3 * j2;
      R k[3] = {p2[0] - p1[0], p2[1] - p1[1], p2[2] - p1[2]};
      const R dl = Kokkos::sqrt(dot3(k, k));
      if (dl == R(0)) continue;
      for (int c = 0; c < 3; ++c) k[c] = k[c] / dl;
      R q1[3], q2[3];
      {
        R V[3] = {g.Vr[3 * j1], g.Vr[3 * j1 + 1], g.Vr[3 * j1 + 2]};
        const R d = dot3(V, k);
        for (int c = 0; c < 3; ++c) V[c] = V[c] - d * k[c];
        const R Vm = Kokkos::sqrt(dot3(V, V));
        const R s = ((((g.Cd[o + j] * density) * g.Rm[o + j]) * R(0.5)) * dl) * Vm;
        for (int c = 0; c < 3; ++c) q1[c] = s * V[c];
      }
      {
        R V[3] = {g.Vr[3 * j2], g.Vr[3 * j2 + 1], g.Vr[3 * j2 + 2]};
        const R d = dot3(V, k);
        for (int c = 0; c < 3; ++c) V[c] = V[c] - d * k[c];
        const R Vm = Kokkos::sqrt(dot3(V, V));
        const R s = ((((g.Cd[o + j + 1] * density) * g.Rm[o + j + 1]) * R(0.5)) * dl) * Vm;
        for (int c = 0; c < 3; ++c) q2[c] = s * V[c];
      }
      for (int c = 0; c < 3; ++c) F[3 * j1 + c] = F[3 * j1 + c] + q1[c];
      for (int c = 0; c < 3; ++c) F[3 * j2 + c] = F[3 * j2 + c] + q2[c];
    }
  }
}

void prepare(int nG, const double* pos, const double* disp, const double* infl, const double* vel, double* P,
             double* Vr) {
  prepare_t(nG, pos, disp, infl, vel, P, Vr);
}
void prepare(int nG, const float* pos, const double* disp, const float* infl, const float* vel, float* P, float* Vr) {
  prepare_t(nG, pos, disp, infl, vel, P, Vr);
}
void run_host(const GS<double>& g, int n, const double* pts, double* inflow, double* clr, int* flag, bool par) {
  run_host_t(g, n, pts, inflow, clr, flag, par);
}
void run_host(const GS<float>& g, int n, const float* pts, float* inflow, float* clr, int* flag, bool par) {
  run_host_t(g, n, pts, inflow, clr, flag, par);
}
void run_device(const GS<double>& g, int n, const double* pts, double* inflow, double* clr, int* flag) {
  run_device_t(g, n, pts, inflow, clr, flag);
}
void run_device(const GS<float>& g, int n, const float* pts, float* inflow, float* clr, int* flag) {
  run_device_t(g, n, pts, inflow, clr, flag);
}
void load(const GS<double>& g, double density, double* force) { load_t(g, density, force); }
void load(const GS<float>& g, float density, float* force) { load_t(g, density, force); }

}  // namespace OFK_GS_NS
}  // namespace ofk_gs

// Unit wake-convection: the kernels K1-K7 (one body, two mode TUs; decision D2 makes both class B:
// both TUs are compiled without FMA contraction and keep the Fortran's serial mean order).
// Included by wake_convection_strict.cpp / wake_convection_fast.cpp with OFK_WC_NS set.
// Every loop range is the pin's (FVW.f90 / FVW_Subs.f90 @ 12fa3fc, line numbers below); indices are
// Fortran indices (F3/F2 subtract the lower bounds). Elementwise statements: one MDRange launch per pin
// array statement over its section; no fusion in this phase (F3, C1, C2, C3 not applied).
#ifndef OFK_WC_NS
#error "define OFK_WC_NS (strict or fast) before including wake_convection_body.hpp"
#endif

#include "wake_convection_common.hpp"

#include <algorithm>

namespace ofk_wc {
namespace OFK_WC_NS {

namespace {

// One parallel launch over the Fortran box [i0,i1]x[j0,j1]x[k0,k1] (inclusive); empty boxes launch nothing.
template <class F>
inline void box(const char* name, int i0, int i1, int j0, int j1, int k0, int k1, const F& f) {
  if (i1 < i0 || j1 < j0 || k1 < k0) return;
  using Pol = Kokkos::MDRangePolicy<Exec, Kokkos::Rank<3, Kokkos::Iterate::Left, Kokkos::Iterate::Left>,
                                    Kokkos::IndexType<int>>;
  Kokkos::parallel_for(name, Pol({i0, j0, k0}, {i1 + 1, j1 + 1, k1 + 1}),
                       [=](const int i, const int j, const int k) { f(i, j, k); });
}
// Columns (i, j) in parallel; f runs the column's serial loop (in-place descending shifts, K5).
template <class F>
inline void columns(const char* name, int i0, int i1, int j0, int j1, const F& f) {
  if (i1 < i0 || j1 < j0) return;
  using Pol = Kokkos::MDRangePolicy<Exec, Kokkos::Rank<2, Kokkos::Iterate::Left, Kokkos::Iterate::Left>,
                                    Kokkos::IndexType<int>>;
  Kokkos::parallel_for(name, Pol({i0, j0}, {i1 + 1, j1 + 1}), [=](const int i, const int j) { f(i, j); });
}

}  // namespace

// ---- K1a: FVW_CalcContStateDeriv, FVW.f90:846-970 minus WakeInducedVelocities (called by the shim).
// mW = the misc wings (size(m%W), the means' loops); dxdt sized p%nWings. bFree = (t >= p%FreeWakeStart),
// evaluated in Fortran (audit C13).
void ccsd_r(const Par& p, const std::vector<WingM>& mW, int nNW, int nFW, const StateX& dxdt, int bFree) {
  if (bFree) {
    constexpr int nNWFreeAvg = 20;  // FVW.f90:825
    const int nNWEff = std::min(nNW, p.nNWFree);
    const int nFWEff = std::min(nFW, p.nFWFree);
    const int nNWEffEnd = std::max(nNWEff - nNWFreeAvg, 2);
    // Means: serial, Fortran order iW -> j -> k, 3-vector accumulated per point, / real(nP) (C7)
    ReKi VmeanNWFree[3] = {0, 0, 0};
    if (nNWEff > 0) {  // :858-866
      int nP = 0;
      for (const WingM& w : mW)
        for (int j = nNWEffEnd; j <= nNWEff + 1; ++j)
          for (int k = 1; k <= static_cast<int>(w.VindNW.v.extent(1)); ++k) {
            for (int c = 0; c < 3; ++c) VmeanNWFree[c] = VmeanNWFree[c] + w.VindNW(c + 1, k, j);
            ++nP;
          }
      for (int c = 0; c < 3; ++c) VmeanNWFree[c] = VmeanNWFree[c] / static_cast<ReKi>(nP);
    }
    // Frozen NW (:868-879): UiScale with the integer j and integer denominators converted left to right
    // (C5); the denominator is 0 when nNWMax+1 == nNWFree+2 (C4): IEEE Inf/NaN, as the pin.
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const WingM w = mW[iW - 1];
      const ReKi a = p.kFrozenNWEnd - p.kFrozenNWStart;
      const ReKi den = static_cast<ReKi>(p.nNWMax + 1 - (p.nNWFree + 2));
      const ReKi b = static_cast<ReKi>(p.nNWMax + 1), cc = static_cast<ReKi>(p.nNWFree + 2);
      const ReKi kS = p.kFrozenNWStart, kE = p.kFrozenNWEnd;
      const ReKi V0 = VmeanNWFree[0], V1 = VmeanNWFree[1], V2 = VmeanNWFree[2];
      columns("ofk_wc_frozen_nw", 1, static_cast<int>(w.VindNW.v.extent(1)), p.nNWFree + 2, p.nNWMax + 1,
              [=](int k, int j) {
                const ReKi UiScale = (a * static_cast<ReKi>(j) + b * kS - cc * kE) / den;
                w.VindNW(1, k, j) = V0 * UiScale;
                w.VindNW(2, k, j) = V1 * UiScale;
                w.VindNW(3, k, j) = V2 * UiScale;
              });
    }
    ReKi VmeanNW[3] = {0, 0, 0};
    if (nNW > 1) {  // :882-890
      int nP = 0;
      for (const WingM& w : mW)
        for (int j = 2; j <= nNW + 1; ++j)
          for (int k = 1; k <= static_cast<int>(w.VindNW.v.extent(1)); ++k) {
            for (int c = 0; c < 3; ++c) VmeanNW[c] = VmeanNW[c] + w.VindNW(c + 1, k, j);
            ++nP;
          }
      for (int c = 0; c < 3; ++c) VmeanNW[c] = VmeanNW[c] / static_cast<ReKi>(nP);
    }
    // VmeanNWFixed (:893-899) feeds only DEV_VERSION prints: not computed (C6).
    ReKi VmeanFWFree[3] = {0, 0, 0};
    if (nFWEff > 0) {  // :902-909
      int nP = 0;
      for (const WingM& w : mW)
        for (int j = 1; j <= nFWEff; ++j)
          for (int k = 1; k <= static_cast<int>(w.VindFW.v.extent(1)); ++k) {
            for (int c = 0; c < 3; ++c) VmeanFWFree[c] = VmeanFWFree[c] + w.VindFW(c + 1, k, j);
            ++nP;
          }
      for (int c = 0; c < 3; ++c) VmeanFWFree[c] = VmeanFWFree[c] / static_cast<ReKi>(nP);
    } else {  // :910-923 (C8)
      if (p.nNWMax == p.nNWFree) {
        for (int c = 0; c < 3; ++c) VmeanFWFree[c] = VmeanNW[c];
      } else {
        for (int c = 0; c < 3; ++c) VmeanFWFree[c] = VmeanNWFree[c] * p.kFrozenNWEnd;
      }
      for (int iW = 1; iW <= p.nWings; ++iW) {
        const F3 V = mW[iW - 1].VindFW;
        const ReKi M0 = VmeanFWFree[0], M1 = VmeanFWFree[1], M2 = VmeanFWFree[2];
        box("ofk_wc_fw_row1", 1, 3, 1, FWnSpan + 1, 1, 1,
            [=](int c, int s, int a) { V(c, s, a) = c == 1 ? M0 : c == 2 ? M1 : M2; });
      }
    }
    // Non-free FW (:926-930); writes row 1 when nFWMax = 0 (C9)
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const F3 V = mW[iW - 1].VindFW;
      const ReKi M0 = VmeanFWFree[0], M1 = VmeanFWFree[1], M2 = VmeanFWFree[2];
      box("ofk_wc_fw_frozen", 1, 3, 1, FWnSpan + 1, p.nFWFree + 1, p.nFWMax + 1,
          [=](int c, int s, int a) { V(c, s, a) = c == 1 ? M0 : c == 2 ? M1 : M2; });
    }
    // dxdt = Vwnd + Vind on the active rows only (:951-954, C10)
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const WingM w = mW[iW - 1];
      const F3 dN = dxdt[iW - 1].rNW, dF = dxdt[iW - 1].rFW;
      box("ofk_wc_dxdt_nw", 1, 3, 1, p.nSpan[iW - 1] + 1, 1, nNW + 1,
          [=](int c, int s, int a) { dN(c, s, a) = w.VwndNW(c, s, a) + w.VindNW(c, s, a); });
      box("ofk_wc_dxdt_fw", 1, 3, 1, FWnSpan + 1, 1, nFW + 1,
          [=](int c, int s, int a) { dF(c, s, a) = w.VwndFW(c, s, a) + w.VindFW(c, s, a); });
    }
  } else {  // :962-965
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const WingM w = mW[iW - 1];
      const F3 dN = dxdt[iW - 1].rNW, dF = dxdt[iW - 1].rFW;
      box("ofk_wc_dxdt_nw", 1, 3, 1, p.nSpan[iW - 1] + 1, 1, nNW + 1,
          [=](int c, int s, int a) { dN(c, s, a) = w.VwndNW(c, s, a); });
      box("ofk_wc_dxdt_fw", 1, 3, 1, FWnSpan + 1, 1, nFW + 1,
          [=](int c, int s, int a) { dF(c, s, a) = w.VwndFW(c, s, a); });
    }
  }
  // First NW rows do not convect (:968-970, C12): rows 1:iNWStart-1 over the whole span extent
  for (int iW = 1; iW <= p.nWings; ++iW) {
    const F3 dN = dxdt[iW - 1].rNW;
    box("ofk_wc_dxdt_first", 1, 3, dN.lb(1), dN.ub(1), 1, p.iNWStart - 1,
        [=](int c, int s, int a) { dN(c, s, a) = ReKi(0); });
  }
}

// ---- K1b: Eps rates (FVW.f90:983-1007, C11). method = p%WakeRegMethod: 1 constant (zero), 2 stretching
// (nothing), 3 age (visc_fact/Eps on the whole allocated arrays from iNWStart), other: nothing (the shim sets
// the error). Then rows 1:iNWStart of Eps_NW are zeroed in every case.
void ccsd_eps(const Par& p, const StateX& x, const StateX& dxdt, int method, ReKi visc_fact) {
  for (int iW = 1; iW <= p.nWings; ++iW) {
    const F3 dN = dxdt[iW - 1].eNW, dF = dxdt[iW - 1].eFW;
    if (method == 1) {
      box("ofk_wc_eps_c_nw", 1, 3, dN.lb(1), dN.ub(1), dN.lb(2), dN.ub(2), [=](int c, int s, int a) { dN(c, s, a) = ReKi(0); });
      box("ofk_wc_eps_c_fw", 1, 3, dF.lb(1), dF.ub(1), dF.lb(2), dF.ub(2), [=](int c, int s, int a) { dF(c, s, a) = ReKi(0); });
    } else if (method == 3) {
      const F3 xN = x[iW - 1].eNW, xF = x[iW - 1].eFW;
      // sections conform in the pin; the RHS is indexed at the same position within x's section
      const int oNs = xN.lb(1) - dN.lb(1), oFs = xF.lb(1) - dF.lb(1), oFa = xF.lb(2) - dF.lb(2);
      const int iNW = p.iNWStart;
      box("ofk_wc_eps_a_nw", 1, 3, dN.lb(1), dN.ub(1), iNW, dN.ub(2),
          [=](int c, int s, int a) { dN(c, s, a) = visc_fact / xN(c, s + oNs, a); });
      box("ofk_wc_eps_a_fw", 1, 3, dF.lb(1), dF.ub(1), dF.lb(2), dF.ub(2),
          [=](int c, int s, int a) { dF(c, s, a) = visc_fact / xF(c, s + oFs, a + oFa); });
    }
  }
  for (int iW = 1; iW <= p.nWings; ++iW) {
    const F3 dN = dxdt[iW - 1].eNW;
    // Clamped to the array: with nNWPanels = 0 (nNWMax = 1) and WakeAtTE (iNWStart = 2) the pin writes Eps_NW(:,:,2)
    // out of bounds (FVW.f90:1006; card audit C28). The port does not reproduce the out-of-bounds write.
    box("ofk_wc_eps_first", 1, 3, dN.lb(1), dN.ub(1), 1, std::min(p.iNWStart, dN.ub(2)),
        [=](int c, int s, int a) { dN(c, s, a) = ReKi(0); });
  }
}

namespace {
// The active sections of the Euler / RK4 statements (FVW.f90:1086-1090, 1214-1312): r_NW points
// 1:nNW+1, Eps_NW panels 1:nNW, FW only when nFW > 0. f(dst, a, b) per array, called in pin statement order.
template <class G>
inline void active(const Par& p, int iW, int nNW, int nFW, const G& g) {
  const int nS = p.nSpan[iW - 1];
  g(0, nS + 1, nNW + 1);  // r_NW
  g(1, nS, nNW);          // Eps_NW
  if (nFW > 0) {
    g(2, FWnSpan + 1, nFW + 1);  // r_FW
    g(3, FWnSpan, nFW);          // Eps_FW
  }
}
inline const F3& arr(const WingX& w, int which) {
  return which == 0 ? w.rNW : which == 1 ? w.eNW : which == 2 ? w.rFW : w.eFW;
}
}  // namespace

// ---- K2: Euler update (FVW.f90:1085-1092, C14): x = x + dt*dxdt, no contraction.
void euler(const Par& p, int nNW, int nFW, const StateX& x, const StateX& d, ReKi dt) {
  for (int iW = 1; iW <= p.nWings; ++iW)
    active(p, iW, nNW, nFW, [&](int which, int ns, int na) {
      const F3 X = arr(x[iW - 1], which), D = arr(d[iW - 1], which);
      box("ofk_wc_euler", 1, 3, 1, ns, 1, na, [=](int c, int s, int a) { X(c, s, a) = X(c, s, a) + dt * D(c, s, a); });
    });
}

// ---- K3: RK4 stage arithmetic (FVW.f90:1213-1283, C15/C16). stage 1, 2: k = dt*dxdt, x_tmp = x + 0.5*k;
// stage 3: k = dt*dxdt, x_tmp = x + k; stage 4: k = dt*dxdt only. Per wing: the four k statements, then
// the four x_tmp statements (pin order).
void rk4_stage(const Par& p, int nNW, int nFW, int stage, const StateX& x, const StateX& d, const StateX& k,
                      const StateX& xt, ReKi dt) {
  const ReKi half = ReKi(0.5);  // default-kind 0.5: exact in either kind
  for (int iW = 1; iW <= p.nWings; ++iW) {
    active(p, iW, nNW, nFW, [&](int which, int ns, int na) {
      const F3 K = arr(k[iW - 1], which), D = arr(d[iW - 1], which);
      box("ofk_wc_rk4_k", 1, 3, 1, ns, 1, na, [=](int c, int s, int a) { K(c, s, a) = dt * D(c, s, a); });
    });
    if (stage == 4) continue;
    active(p, iW, nNW, nFW, [&](int which, int ns, int na) {
      const F3 K = arr(k[iW - 1], which), X = arr(x[iW - 1], which), T = arr(xt[iW - 1], which);
      if (stage == 3)
        box("ofk_wc_rk4_x", 1, 3, 1, ns, 1, na, [=](int c, int s, int a) { T(c, s, a) = X(c, s, a) + K(c, s, a); });
      else
        box("ofk_wc_rk4_x", 1, 3, 1, ns, 1, na, [=](int c, int s, int a) { T(c, s, a) = X(c, s, a) + half * K(c, s, a); });
    });
  }
}

// ---- K3 final (FVW.f90:1286-1313): dxdt = (k1 + 2 k2 + 2 k3 + k4)/6 left to right; x = x + dxdt;
// dxdt = dxdt/dt. Three passes, as the pin's three loops.
void rk4_final(const Par& p, int nNW, int nFW, const StateX& x, const StateX& d, const StateX& k1,
                      const StateX& k2, const StateX& k3, const StateX& k4, ReKi dt) {
  const ReKi two = ReKi(2), six = ReKi(6);
  for (int iW = 1; iW <= p.nWings; ++iW)
    active(p, iW, nNW, nFW, [&](int which, int ns, int na) {
      const F3 D = arr(d[iW - 1], which), A = arr(k1[iW - 1], which), B = arr(k2[iW - 1], which),
               C = arr(k3[iW - 1], which), E = arr(k4[iW - 1], which);
      box("ofk_wc_rk4_comb", 1, 3, 1, ns, 1, na,
          [=](int c, int s, int a) { D(c, s, a) = (A(c, s, a) + two * B(c, s, a) + two * C(c, s, a) + E(c, s, a)) / six; });
    });
  for (int iW = 1; iW <= p.nWings; ++iW)
    active(p, iW, nNW, nFW, [&](int which, int ns, int na) {
      const F3 X = arr(x[iW - 1], which), D = arr(d[iW - 1], which);
      box("ofk_wc_rk4_upd", 1, 3, 1, ns, 1, na, [=](int c, int s, int a) { X(c, s, a) = X(c, s, a) + D(c, s, a); });
    });
  for (int iW = 1; iW <= p.nWings; ++iW)
    active(p, iW, nNW, nFW, [&](int which, int ns, int na) {
      const F3 D = arr(d[iW - 1], which);
      box("ofk_wc_rk4_div", 1, 3, 1, ns, 1, na, [=](int c, int s, int a) { D(c, s, a) = D(c, s, a) / dt; });
    });
}

// ---- K4: FVW_ContStates_Interp (FVW.f90:1046-1053, C2/C23): whole arrays (the shim checks that x has the
// shapes of states(1) and states(2); otherwise it runs the pin's statements). 1_ReKi is an integer literal:
// 1 - fact in ReKi; fact computed in Fortran from DbKi times (C3).
void interp(const Par& p, const StateX& s1, const StateX& s2, const StateX& x, ReKi fact) {
  const ReKi om = ReKi(1) - fact;
  for (int iW = 1; iW <= p.nWings; ++iW) {
    const WingX &A = s1[iW - 1], &B = s2[iW - 1], &X = x[iW - 1];
    auto lin3 = [&](const F3& Xa, const F3& Aa, const F3& Ba) {
      const UView3 xv = Xa.v, av = Aa.v, bv = Ba.v;
      box("ofk_wc_interp3", 0, static_cast<int>(xv.extent(0)) - 1, 0, static_cast<int>(xv.extent(1)) - 1, 0,
          static_cast<int>(xv.extent(2)) - 1,
          [=](int i, int j, int k) { xv(i, j, k) = om * av(i, j, k) + fact * bv(i, j, k); });
    };
    auto lin2 = [&](const F2& Xa, const F2& Aa, const F2& Ba) {
      const UView2 xv = Xa.v, av = Aa.v, bv = Ba.v;
      box("ofk_wc_interp2", 0, static_cast<int>(xv.extent(0)) - 1, 0, static_cast<int>(xv.extent(1)) - 1, 0, 0,
          [=](int i, int j, int) { xv(i, j) = om * av(i, j) + fact * bv(i, j); });
    };
    lin3(X.rNW, A.rNW, B.rNW);
    lin3(X.rFW, A.rFW, B.rFW);
    lin3(X.eNW, A.eNW, B.eNW);
    lin3(X.eFW, A.eFW, B.eFW);
    lin2(X.gNW, A.gNW, B.gNW);
    lin2(X.gFW, A.gFW, B.gFW);
  }
}

// ---- K5: PropagateWake (FVW_Subs.f90:337-395, C17-C20): parallel over columns, the in-place descending
// shift serial inside each column; sentinels after the shifts, as the pin. sent = -999.9_ReKi from Fortran.
void propagate(const Par& p, const StateX& x, const StateX& d, ReKi sent) {
  const int nFWMax = p.nFWMax, nNWMax = p.nNWMax, iS = p.iNWStart;
  for (int iW = 1; iW <= p.nWings; ++iW) {  // r_FW: ages nFWMax+1..2, row 1 nullified (:337-344)
    const F3 r = x[iW - 1].rFW;
    columns("ofk_wc_prop_rfw", 1, 3, 1, FWnSpan + 1, [=](int c, int s) {
      for (int a = nFWMax + 1; a >= 2; --a) r(c, s, a) = r(c, s, a - 1);
      r(c, s, 1) = sent;
    });
  }
  if (nFWMax > 0) {  // Gamma_FW / Eps_FW (:345-356)
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const F2 g = x[iW - 1].gFW;
      const F3 e = x[iW - 1].eFW;
      columns("ofk_wc_prop_efw", e.lb(0), e.ub(0), 1, FWnSpan, [=](int c, int s) {
        for (int a = nFWMax; a >= 2; --a) e(c, s, a) = e(c, s, a - 1);
      });
      columns("ofk_wc_prop_gfw", 1, 1, 1, FWnSpan, [=](int, int s) {
        for (int a = nFWMax; a >= 2; --a) g(s, a) = g(s, a - 1);
      });
      // Gamma_FW(1, 1:FWnSpan-1) = -999.9: swapped indices in the pin, an empty range with FWnSpan = 1 (C19).
      // Kept literally (a no-op); do not "fix".
      for (int j = 1; j <= FWnSpan - 1; ++j) g(1, j) = sent;
    }
  }
  for (int iW = 1; iW <= p.nWings; ++iW) {  // r_NW (:358-365)
    const F3 r = x[iW - 1].rNW;
    columns("ofk_wc_prop_rnw", 1, 3, 1, p.nSpan[iW - 1] + 1, [=](int c, int s) {
      for (int a = nNWMax + 1; a >= iS + 1; --a) r(c, s, a) = r(c, s, a - 1);
    });
    box("ofk_wc_prop_rnw0", 1, 3, r.lb(1), r.ub(1), 1, iS, [=](int c, int s, int a) { r(c, s, a) = sent; });
  }
  if (nNWMax > 1) {  // Gamma_NW / Eps_NW (:366-376)
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const F2 g = x[iW - 1].gNW;
      const F3 e = x[iW - 1].eNW;
      const int nS = p.nSpan[iW - 1];
      columns("ofk_wc_prop_enw", e.lb(0), e.ub(0), 1, nS, [=](int c, int s) {
        for (int a = nNWMax; a >= iS + 1; --a) e(c, s, a) = e(c, s, a - 1);
      });
      columns("ofk_wc_prop_gnw", 1, 1, 1, nS, [=](int, int s) {
        for (int a = nNWMax; a >= iS + 1; --a) g(s, a) = g(s, a - 1);
      });
      box("ofk_wc_prop_gnw0", g.lb(0), g.ub(0), 1, iS, 1, 1, [=](int s, int a, int) { g(s, a) = sent; });
    }
  }
  for (int iW = 1; iW <= p.nWings; ++iW) {  // m%dxdt%r_FW, no sentinel (:380-386)
    const F3 r = d[iW - 1].rFW;
    columns("ofk_wc_prop_dfw", 1, 3, 1, FWnSpan + 1, [=](int c, int s) {
      for (int a = nFWMax + 1; a >= 2; --a) r(c, s, a) = r(c, s, a - 1);
    });
  }
  for (int iW = 1; iW <= p.nWings; ++iW) {  // m%dxdt%r_NW, rows 1:iNWStart zeroed (:387-393)
    const F3 r = d[iW - 1].rNW;
    columns("ofk_wc_prop_dnw", 1, 3, 1, p.nSpan[iW - 1] + 1, [=](int c, int s) {
      for (int a = nNWMax + 1; a >= iS + 1; --a) r(c, s, a) = r(c, s, a - 1);
    });
    box("ofk_wc_prop_dnw0", 1, 3, r.lb(1), r.ub(1), 1, iS, [=](int c, int s, int a) { r(c, s, a) = ReKi(0); });
  }
}

// ---- K6: FakeGroundEffect (FVW_Subs.f90:1681-1705, C21): strict <, active rows; integer counts (exact in
// any order). ground and above come from Fortran (1.e-4_ReKi, zGroundPush registry default: C27).
void ground(const Par& p, int nNW, int nFW, const StateX& x, ReKi g, ReKi above, int& nBelow, int& nBelowFW) {
  using Pol = Kokkos::MDRangePolicy<Exec, Kokkos::Rank<2, Kokkos::Iterate::Left, Kokkos::Iterate::Left>,
                                    Kokkos::IndexType<int>>;
  int nNWb = 0, nFWb = 0;
  for (int iW = 1; iW <= p.nWings; ++iW) {
    const F3 r = x[iW - 1].rNW;
    const int nS = p.nSpan[iW - 1];
    if (nNW + 1 < 1 || nS + 1 < 1) continue;
    int n = 0;
    Kokkos::parallel_reduce("ofk_wc_ground_nw", Pol({1, 1}, {nS + 2, nNW + 2}),
                            [=](const int s, const int a, int& acc) {
                              if (r(3, s, a) < g) {
                                r(3, s, a) = above;
                                ++acc;
                              }
                            }, n);
    nNWb += n;
  }
  if (nFW > 0) {
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const F3 r = x[iW - 1].rFW;
      int n = 0;
      Kokkos::parallel_reduce("ofk_wc_ground_fw", Pol({1, 1}, {FWnSpan + 2, nFW + 2}),
                              [=](const int s, const int a, int& acc) {
                                if (r(3, s, a) < g) {
                                  r(3, s, a) = above;
                                  ++acc;
                                }
                              }, n);
      nFWb += n;
    }
  }
  nBelow = nNWb + nFWb;
  nBelowFW = nFWb;
}

// ---- K7: the NW/FW part of SetRequestedWindPoints (FVW_Subs.f90:592-605) and DistributeRequestedWind_NWFW
// (:676-695), C26: every row 1:nNWMax+1 (existing or not), column-major reshape at fixed offsets after the
// LL control points. rw(c, q) = rw[(c-1) + ld*(q-1)]. iP is the last column used before the NW block.
long long windpack(const Par& p, const StateX& x, ReKi* rw, long long ld, long long iP) {
  for (int iW = 1; iW <= p.nWings; ++iW) {
    const F3 r = x[iW - 1].rNW;
    const long long base = iP, n1 = p.nSpan[iW - 1] + 1;
    box("ofk_wc_pack_nw", 1, 3, 1, static_cast<int>(n1), 1, p.nNWMax + 1,
        [=](int c, int s, int a) { rw[(c - 1) + ld * (base + s - 1 + n1 * (a - 1))] = r(c, s, a); });
    iP += n1 * (p.nNWMax + 1);
  }
  if (p.nFWMax > 0) {
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const F3 r = x[iW - 1].rFW;
      const long long base = iP, n1 = FWnSpan + 1;
      box("ofk_wc_pack_fw", 1, 3, 1, FWnSpan + 1, 1, p.nFWMax + 1,
          [=](int c, int s, int a) { rw[(c - 1) + ld * (base + s - 1 + n1 * (a - 1))] = r(c, s, a); });
      iP += n1 * (p.nFWMax + 1);
    }
  }
  return iP;
}
void windunpack(const Par& p, const std::vector<WingM>& mW, const ReKi* vw, long long ld, long long iP) {
  for (int iW = 1; iW <= p.nWings; ++iW) {
    const F3 v = mW[iW - 1].VwndNW;
    const long long base = iP, n1 = p.nSpan[iW - 1] + 1;
    box("ofk_wc_unpack_nw", 1, 3, 1, static_cast<int>(n1), 1, p.nNWMax + 1,
        [=](int c, int s, int a) { v(c, s, a) = vw[(c - 1) + ld * (base + s - 1 + n1 * (a - 1))]; });
    iP += n1 * (p.nNWMax + 1);
  }
  if (p.nFWMax > 0) {
    for (int iW = 1; iW <= p.nWings; ++iW) {
      const F3 v = mW[iW - 1].VwndFW;
      const long long base = iP, n1 = FWnSpan + 1;
      box("ofk_wc_unpack_fw", 1, 3, 1, FWnSpan + 1, 1, p.nFWMax + 1,
          [=](int c, int s, int a) { v(c, s, a) = vw[(c - 1) + ld * (base + s - 1 + n1 * (a - 1))]; });
      iP += n1 * (p.nFWMax + 1);
    }
  }
}

}  // namespace OFK_WC_NS
}  // namespace ofk_wc

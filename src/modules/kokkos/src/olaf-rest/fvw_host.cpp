// Unit olaf-rest, sub-unit S2 fvw-step-host (notes/olaf-rest-placement.md; card tests/olaf-rest/unit.md): the
// O(nSpan) per-step host routines of OLAF on the benchmark path, plain C++, serial (no Kokkos), on the generated type
// views (types/FVW_Views.hpp, decision #17). Class B in both modes: the pin's order of operations, no FMA (default
// -ffp-contract=off of ofk_kernels). No handle, no state between calls (A6, A7).
// Default-kind literals: OpenFAST compiles double precision with -fdefault-real-8, so a default-kind literal has the
// kind of ReKi in both builds; OFK_LIT gives the literal in that kind (float literal in single precision, so no
// double rounding). Every file:line is on the pin 12fa3fc, modules/aerodyn/src/.
#include "fvw_host.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <exception>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "types/FVW_Views.hpp"

namespace {
namespace V = ofk::types::FVW;
using ReKi = ofk::types::ReKi;
constexpr int FWnSpan = 1;  // FVW_Subs.f90:59

template <class T>
constexpr T lit(float f, double d) {
  if constexpr (std::is_same_v<T, float>) return f;
  else return static_cast<T>(d);
}
#define OFK_LIT(x) lit<ReKi>(x##f, x)

void need(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
}
template <class F>
int guarded(const char* what, F&& f) {
  try {
    f();
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "ofk_fvwh_%s: %s (running the Fortran body)\n", what, e.what());
  } catch (...) {
    std::fprintf(stderr, "ofk_fvwh_%s: unknown exception (running the Fortran body)\n", what);
  }
  return 1;
}

int nspan(const V::FVW_ParameterType& p, int iW) {
  auto W = p.W();
  return W(W.lbound(0) + iW - 1).nSpan();
}
template <class A>
auto wing(const A& W, int iW) {
  return W(W.lbound(0) + iW - 1);
}
template <class A>
void need_w(const A& W, int n, const char* what) {
  need(W.allocated() && W.extent(0) >= n, what);
}

// gfortran's minloc(a(1:n), 1): the first index of the minimum (no NaN in the inputs of PlaceTipRoot)
int minloc1(const std::vector<ReKi>& a) {
  int k = 0;
  for (int i = 1; i < (int)a.size(); ++i)
    if (a[i] < a[k]) k = i;
  return k + 1;
}

// PlaceTipRoot (FVW_VortexTools.f90:129-185) with GammaTrailed (:102-112) and CurvilinearDist (:115-124).
// Gb(i) = Gamma_b(i), i = 1..n; X(c, i) = xV(c, i), i = 1..n+1; E1(i) = Eps(1, i), i = 1..n.
// Gamma_max is intent(out) and not set when n <= 2: the caller's value stays (G-S2-1).
template <class FG, class FX, class FE>
void place_tip_root(int n, const FG& Gb, const FX& X, const FE& E1, int& iRoot, int& iTip, ReKi& Gamma_max,
                    ReKi& EpsTip, ReKi& EpsRoot) {
  if (n > 2) {
    Gamma_max = Gb(1);
    for (int i = 2; i <= n; ++i)
      if (Gb(i) > Gamma_max) Gamma_max = Gb(i);
    std::vector<ReKi> s(n + 1), Gt(n + 1);
    s[0] = 0;
    for (int i = 2; i <= n + 1; ++i) {
      const ReKi dx = X(1, i) - X(1, i - 1), dy = X(2, i) - X(2, i - 1), dz = X(3, i) - X(3, i - 1);
      s[i - 1] = s[i - 2] + std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    if (iTip < 0) {
      Gt[0] = Gb(1);
      Gt[n] = -Gb(n);
      for (int i = 2; i <= n; ++i) Gt[i - 1] = Gb(i) - Gb(i - 1);
      ReKi sa = 0;
      for (int i = 0; i <= n; ++i) sa = sa + std::fabs(Gt[i]);
      if (sa / ReKi(n + 1) < OFK_LIT(1e-6)) {
        iTip = n + 1;
        iRoot = 1;
      } else {
        std::vector<ReKi> d(n + 1);
        const ReKi c10 = OFK_LIT(0.15) * s[n], c90 = OFK_LIT(0.85) * s[n];
        for (int i = 0; i <= n; ++i) d[i] = std::fabs(s[i] - c10);
        const int i10 = minloc1(d);
        for (int i = 0; i <= n; ++i) d[i] = std::fabs(s[i] - c90);
        const int i90 = minloc1(d);
        ReKi a = 0, b = 0;
        for (int i = i90; i <= n + 1; ++i) a = a + Gt[i - 1] * s[i - 1];
        for (int i = i90; i <= n + 1; ++i) b = b + Gt[i - 1];
        const ReKi rTip = a / b;
        a = 0; b = 0;
        for (int i = 1; i <= i10; ++i) a = a + Gt[i - 1] * s[i - 1];
        for (int i = 1; i <= i10; ++i) b = b + Gt[i - 1];
        const ReKi rRoot = a / b;
        for (int i = 0; i <= n; ++i) d[i] = std::fabs(rTip - s[i]);
        iTip = minloc1(d);
        for (int i = 0; i <= n; ++i) d[i] = std::fabs(rRoot - s[i]);
        iRoot = minloc1(d);
        iTip = std::max(std::min(iTip, n + 1), i90);
        iRoot = std::min(std::max(iRoot, 1), i10);
      }
    }
    need(iTip >= 1 && iTip <= n + 1 && iRoot >= 1 && iRoot <= n + 1, "iTip/iRoot out of range");
    const ReKi rTip = s[iTip - 1], rRoot = s[iRoot - 1];
    const int iTipPanel = std::max(std::min(iTip, n), 1);
    const int iRootPanel = std::min(std::max(iRoot, 1), n);
    ReKi a = 0;
    for (int i = iTipPanel; i <= n; ++i) a = a + E1(i);
    EpsTip = a / ReKi(n - iTipPanel + 1);
    a = 0;
    for (int i = 1; i <= iRootPanel; ++i) a = a + E1(i);
    EpsRoot = a / ReKi(iRootPanel);
    const ReKi lTip = (s[n] - rTip) / OFK_LIT(3.14);
    const ReKi lRoot = (rRoot) / OFK_LIT(3.14);
    EpsTip = OFK_LIT(1.3) * (lTip + EpsTip);
    EpsRoot = OFK_LIT(1.7) * (lRoot + EpsRoot);
  } else {
    iTip = n + 1;
    iRoot = 1;
    EpsTip = E1(iTip - 1);
    EpsRoot = E1(iRoot);
  }
}

// TwoNorm (NWTC_Num.f90:6461-6472 and its R4 twin): sqrt(dot_product(v,v)), dot_product summed from 0 in order
inline ReKi two_norm(const ReKi v[3]) {
  ReKi a = 0;
  a = a + v[0] * v[0];
  a = a + v[1] * v[1];
  a = a + v[2] * v[2];
  return std::sqrt(a);
}
// Cross_Product (NWTC_Num.f90:519-576)
inline void cross(const ReKi a[3], const ReKi b[3], ReKi c[3]) {
  c[0] = a[1] * b[2] - a[2] * b[1];
  c[1] = a[2] * b[0] - a[0] * b[2];
  c[2] = a[0] * b[1] - a[1] * b[0];
}
// EqualRealNos4/8 (NWTC_Num.f90:1613-1678), Tol = 100*EPSILON/2 (exact)
inline bool equal_real(ReKi a, ReKi b) {
  const ReKi tol = ReKi(100) * std::numeric_limits<ReKi>::epsilon() / ReKi(2);
  const ReKi fr = std::max(std::fabs(a + b), ReKi(1));
  return std::fabs(a - b) <= fr * tol;
}
inline ReKi interp_lin0(ReKi x, ReKi x0, ReKi x1, ReKi f0, ReKi f1) {  // InterpArray's (NWTC_Num.f90:4063-4071)
  if (equal_real(x0, x1)) return f0;
  return (x - x1) / (x0 - x1) * f0 + (x - x0) / (x1 - x0) * f1;
}
// InterpArray (NWTC_Num.f90:4034-4072): xk(i), yk(i), i = 1..nk; xn(i), i = 1..nn; yn(i) written
template <class XK, class YK, class XN, class YN>
void interp_array(int nk, const XK& xk, const YK& yk, int nn, const XN& xn, const YN& yn) {
  for (int i = 1; i <= nn; ++i) {
    const ReKi x = xn(i);
    int it = 1;
    ReKi best = std::fabs(x - xk(1));
    for (int j = 2; j <= nk; ++j) {
      const ReKi d = std::fabs(x - xk(j));
      if (d < best) { best = d; it = j; }
    }
    ReKi y;
    if (it == nk) {
      if (xk(it) > x) y = interp_lin0(x, xk(it - 1), xk(it), yk(it - 1), yk(it));
      else y = yk(nk);
    } else if (xk(it) < x) {
      y = interp_lin0(x, xk(it), xk(it + 1), yk(it), yk(it + 1));
    } else if (it == 1) {
      y = yk(1);
    } else {
      y = interp_lin0(x, xk(it - 1), xk(it), yk(it - 1), yk(it));
    }
    yn(i) = y;
  }
}

// MATMUL(M, v) of an explicit-shape R8Ki(3,3) and a ReKi(3) (FVW_AeroOuts, AlphaVrel_Generic): gfortran inlines it
// (sizes known at compile time) as c(i) = 0; c(i) = c(i) + M(i,k)*v(k), k = 1..3, in R8Ki; the result rounds once
// to ReKi on assignment.
inline void matmul3(const ofk::types::R8Ki* M, const ReKi v[3], ReKi out[3]) {
  using R8 = ofk::types::R8Ki;
  for (int i = 0; i < 3; ++i) {
    R8 c = 0;
    for (int k = 0; k < 3; ++k) c = c + M[i + 3 * k] * static_cast<R8>(v[k]);
    out[i] = static_cast<ReKi>(c);
  }
}

}  // namespace

extern "C" {

int ofk_fvwh_enabled() {
  const char* v = std::getenv("OFK_FVWH");
  return (v && std::strcmp(v, "fortran") == 0) ? 0 : 1;
}

// Map_LL_NW (FVW_Subs.f90:191-254). The ShedScale block is `if(.false.)` on the pin: not ported.
int ofk_fvwh_map_ll_nw(void* ph, void* mh, void* zh, void* xh) {
  return guarded("map_ll_nw", [&] {
    V::FVW_ParameterType p(ph);
    V::FVW_MiscVarType m(mh);
    V::FVW_ConstraintStateType z(zh);
    V::FVW_ContinuousStateType x(xh);
    const int nW = p.nWings(), i0 = p.iNWStart();
    auto mW = m.W();
    auto zW = z.W();
    auto xW = x.W();
    need_w(mW, nW, "size(m%W) < nWings");
    need_w(zW, nW, "size(z%W) < nWings");
    need_w(xW, nW, "size(x%W) < nWings");
    // checks before any write
    for (int iW = 1; iW <= nW; ++iW) {
      const int ns = nspan(p, iW);
      auto r = wing(xW, iW).r_NW();
      auto g = wing(xW, iW).Gamma_NW();
      auto rl = wing(mW, iW).r_LL();
      auto gl = wing(zW, iW).Gamma_LL();
      const int k0 = p.WakeAtTE() ? i0 - 1 : i0;
      need(r.lbound(0) <= 1 && r.ubound(0) >= 3 && r.lbound(1) <= 1 && r.ubound(1) >= ns + 1 && r.lbound(2) <= k0 &&
               r.ubound(2) >= i0,
           "x%W%r_NW bounds");
      need(rl.lbound(0) <= 1 && rl.ubound(0) >= 3 && rl.lbound(1) <= 1 && rl.ubound(1) >= ns + 1 && rl.lbound(2) <= 1 &&
               rl.ubound(2) >= 2,
           "m%W%r_LL bounds");
      need(gl.lbound(0) <= 1 && gl.ubound(0) >= ns, "z%W%Gamma_LL bounds");
      const int g0 = p.WakeAtTE() ? i0 - 1 : i0, g1 = (p.nNWMax() > i0 - 1) ? i0 : i0 - 1;
      if (p.WakeAtTE() || p.nNWMax() > i0 - 1)
        need(g.lbound(0) <= 1 && g.ubound(0) >= ns && g.lbound(1) <= g0 && g.ubound(1) >= g1, "x%W%Gamma_NW bounds");
    }
    if (p.WakeAtTE()) {
      for (int iW = 1; iW <= nW; ++iW) {
        auto r = wing(xW, iW).r_NW();
        auto rl = wing(mW, iW).r_LL();
        for (int iSpan = 1; iSpan <= nspan(p, iW) + 1; ++iSpan)
          for (int c = 1; c <= 3; ++c) {
            r(c, iSpan, i0 - 1) = rl(c, iSpan, 1);
            r(c, iSpan, i0) = rl(c, iSpan, 2);
          }
      }
      for (int iW = 1; iW <= nW; ++iW) {
        auto g = wing(xW, iW).Gamma_NW();
        auto gl = wing(zW, iW).Gamma_LL();
        for (int iSpan = 1; iSpan <= nspan(p, iW); ++iSpan) g(iSpan, i0 - 1) = gl(iSpan);
      }
    } else {
      for (int iW = 1; iW <= nW; ++iW) {
        auto r = wing(xW, iW).r_NW();
        auto rl = wing(mW, iW).r_LL();
        for (int iSpan = 1; iSpan <= nspan(p, iW) + 1; ++iSpan)
          for (int c = 1; c <= 3; ++c) r(c, iSpan, i0) = rl(c, iSpan, 1);
      }
    }
    if (p.nNWMax() > i0 - 1) {
      for (int iW = 1; iW <= nW; ++iW) {
        auto g = wing(xW, iW).Gamma_NW();
        auto gl = wing(zW, iW).Gamma_LL();
        for (int iSpan = 1; iSpan <= nspan(p, iW); ++iSpan) g(iSpan, i0) = gl(iSpan);
      }
    }
  });
}

// Map_NW_FW (FVW_Subs.f90:257-322). The two local arrays Gamma_t, sCoord are allocated and freed unused on the pin:
// not ported. `if (.false.) print*` dropped.
int ofk_fvwh_map_nw_fw(void* ph, void* mh, void* xh) {
  return guarded("map_nw_fw", [&] {
    V::FVW_ParameterType p(ph);
    V::FVW_MiscVarType m(mh);
    V::FVW_ContinuousStateType x(xh);
    if (p.nFWMax() <= 0) return;
    const int nW = p.nWings(), nNW = m.nNW(), nNWMax = p.nNWMax();
    auto mW = m.W();
    auto xW = x.W();
    need_w(mW, nW, "size(m%W) < nWings");
    need_w(xW, nW, "size(x%W) < nWings");
    const bool full = (nNW == nNWMax);
    for (int iW = 1; iW <= nW; ++iW) {
      const int n = nspan(p, iW);
      auto w = wing(xW, iW);
      auto r = w.r_NW();
      auto g = w.Gamma_NW();
      auto e = w.Eps_NW();
      auto rf = w.r_FW();
      need(r.lbound(0) <= 1 && r.ubound(0) >= 3 && r.lbound(1) <= 1 && r.ubound(1) >= n + 1 && r.ubound(2) >= nNWMax + 1 &&
               r.lbound(2) <= nNWMax + 1,
           "x%W%r_NW bounds");
      need(rf.lbound(0) <= 1 && rf.ubound(0) >= 3 && rf.lbound(1) <= 1 && rf.ubound(1) >= FWnSpan + 1 &&
               rf.lbound(2) <= 1 && rf.ubound(2) >= 1,
           "x%W%r_FW bounds");
      if (full) {
        auto gf = w.Gamma_FW();
        auto ef = w.Eps_FW();
        // PlaceTipRoot's explicit-shape dummies: Gamma_b(n), xV(3,n+1), Eps(3,n), by sequence association
        need(g.extent(0) >= n && e.extent(0) == 3 && e.extent(1) >= n && r.extent(0) == 3 && r.extent(1) >= n + 1,
             "PlaceTipRoot actual arguments smaller than its dummies");
        need(g.lbound(1) <= nNW && g.ubound(1) >= nNW && e.lbound(2) <= nNW && e.ubound(2) >= nNW && r.lbound(2) <= nNW,
             "column m%nNW out of bounds");
        need(gf.lbound(0) <= 1 && gf.ubound(0) >= FWnSpan && gf.lbound(1) <= 1 && gf.ubound(1) >= 1 &&
                 ef.lbound(0) <= 1 && ef.ubound(0) >= 3 && ef.lbound(1) <= 1 && ef.ubound(1) >= FWnSpan &&
                 ef.lbound(2) <= 1 && ef.ubound(2) >= 1,
             "x%W%Gamma_FW/Eps_FW bounds");
      }
    }
    if (full) {
      std::vector<ReKi> FWGamma(nW, ReKi(0));
      for (int iW = 1; iW <= nW; ++iW) {
        const int n = nspan(p, iW);
        auto mw = wing(mW, iW);
        auto w = wing(xW, iW);
        if (p.FullCircStart() > 0 && m.nFW() < 3) {
          mw.iTip() = -1;
          mw.iRoot() = -1;
        }
        auto g = w.Gamma_NW();
        auto r = w.r_NW();
        auto e = w.Eps_NW();
        const int g0 = g.lbound(0), r1 = r.lbound(1), e1 = e.lbound(1);
        auto Gb = [&](int i) { return g(g0 + i - 1, nNW); };
        auto X = [&](int c, int i) { return r(c, r1 + i - 1, nNW); };
        auto E1 = [&](int i) { return e(1, e1 + i - 1, nNW); };
        int iRoot = mw.iRoot(), iTip = mw.iTip();
        ReKi EpsTip = 0, EpsRoot = 0;
        place_tip_root(n, Gb, X, E1, iRoot, iTip, FWGamma[iW - 1], EpsTip, EpsRoot);
        mw.iRoot() = iRoot;
        mw.iTip() = iTip;
        auto gf = w.Gamma_FW();
        auto ef = w.Eps_FW();
        for (int k = 1; k <= FWnSpan; ++k) gf(k, 1) = FWGamma[iW - 1];
        for (int k = 1; k <= FWnSpan; ++k) ef(3, k, 1) = EpsTip;
        for (int k = 1; k <= FWnSpan; ++k) ef(2, k, 1) = EpsRoot;
        for (int k = 1; k <= FWnSpan; ++k) ef(1, k, 1) = EpsTip;
      }
    }
    for (int iW = 1; iW <= nW; ++iW) {
      int iTip, iRoot;
      if (full) {
        iTip = wing(mW, iW).iTip();
        iRoot = wing(mW, iW).iRoot();
      } else {
        iRoot = 1;
        iTip = nspan(p, iW) + 1;
      }
      auto w = wing(xW, iW);
      auto r = w.r_NW();
      auto rf = w.r_FW();
      need(iRoot >= r.lbound(1) && iRoot <= r.ubound(1) && iTip >= r.lbound(1) && iTip <= r.ubound(1),
           "iTip/iRoot out of the bounds of r_NW");
      for (int c = 1; c <= 3; ++c) rf(c, 1, 1) = r(c, iRoot, nNWMax + 1);
      for (int c = 1; c <= 3; ++c) rf(c, FWnSpan + 1, 1) = r(c, iTip, nNWMax + 1);
    }
  });
}

// DistributeRequestedWind_LL (FVW_Subs.f90:642-665). V_wind: the routine's assumed-shape dummy (contiguous).
int ofk_fvwh_wind_ll(const ReKi* V_wind, int ld, int ncol, void* ph, void* mh) {
  return guarded("wind_ll", [&] {
    V::FVW_ParameterType p(ph);
    V::FVW_MiscVarType m(mh);
    const int nW = p.nWings();
    auto mW = m.W();
    need_w(mW, nW, "size(m%W) < nWings");
    long long tot = 0;
    for (int iW = 1; iW <= nW; ++iW) {
      auto v = wing(mW, iW).Vwnd_CP();
      const int ns = nspan(p, iW);
      need(v.lbound(0) <= 1 && v.ubound(0) >= 3 && v.lbound(1) <= 1 && v.ubound(1) >= ns, "m%W%Vwnd_CP bounds");
      tot += ns;
    }
    need(ld >= 3 && tot <= ncol, "V_wind smaller than the LL control points");
    long long iP_end = 0;
    for (int iW = 1; iW <= nW; ++iW) {
      auto v = wing(mW, iW).Vwnd_CP();
      const int ns = nspan(p, iW);
      const long long iP_start = iP_end + 1;
      iP_end = iP_start - 1 + ns;
      for (int k = 1; k <= ns; ++k)
        for (int c = 1; c <= 3; ++c) v(c, k) = V_wind[(c - 1) + (long long)ld * (iP_start - 1 + k - 1)];
    }
  });
}

// Wings_Panelling (FVW_Wings.f90:129-237). mh(iW): handles of Meshes(iW). Mixed kinds as on the pin: Position (ReKi) +
// TranslationDisp (R8Ki) and DP*Orientation (R8Ki) are evaluated in R8Ki and rounded once to ReKi.
int ofk_fvwh_wings_panelling(void** mh, int nMesh, void* ph, void* mmh) {
  // Single precision: the pin's binary does not round P_ref (R8Ki sum stored as ReKi) the same way in every component
  // (gfortran 12.3 -O3 reuses the unrounded sum in some lanes; card "SP quirk"), so the C++ declines silently and the
  // shim runs the pin's body. Double precision: P_ref is exact in R8Ki = ReKi, no quirk.
  if constexpr (std::is_same_v<ReKi, float>) return 1;
  return guarded("wings_panelling", [&] {
    using R8 = ofk::types::R8Ki;
    V::FVW_ParameterType p(ph);
    V::FVW_MiscVarType m(mmh);
    const int nW = p.nWings();
    need(nMesh >= nW, "size(Meshes) < nWings");
    auto mW = m.W();
    auto pW = p.W();
    need_w(mW, nW, "size(m%W) < nWings");
    need_w(pW, nW, "size(p%W) < nWings");
    std::vector<ofk::types::MeshType> M;
    for (int iW = 1; iW <= nW; ++iW) {
      M.emplace_back(mh[iW - 1]);
      const int ns = wing(pW, iW).nSpan();
      auto pos = M.back().Position();
      auto td = M.back().TranslationDisp();
      auto ori = M.back().Orientation();
      auto tv = M.back().TranslationVel();
      auto pw = wing(pW, iW);
      auto w = wing(mW, iW);
      const int nk = pw.s_LL().extent(0), nn = pw.s_CP().extent(0);
      need(pos.allocated() && td.allocated() && ori.allocated() && tv.allocated(), "mesh fields not allocated");
      need(pos.lbound(1) <= 1 && pos.ubound(1) >= ns + 1 && td.ubound(1) >= ns + 1 && ori.ubound(2) >= ns + 1 &&
               ori.lbound(0) <= 2 && ori.ubound(0) >= 2,
           "mesh smaller than nSpan+1 nodes");
      need(pw.chord_LL().ubound(0) >= ns + 1 && nk >= 2 && tv.extent(1) >= nk, "p%W%chord_LL/s_LL sizes");
      need(w.LE().ubound(1) >= ns + 1 && w.TE().ubound(1) >= ns + 1 && w.r_LL().ubound(1) >= ns + 1 &&
               w.r_LL().extent(1) >= nk && w.r_LL().ubound(2) >= 2 && w.CP().extent(1) >= nn &&
               w.Vstr_CP().extent(1) >= nn && w.Tang().ubound(1) >= ns && w.Norm().ubound(1) >= ns &&
               w.dl().ubound(1) >= ns && w.Orth().ubound(1) >= ns && w.Area().ubound(0) >= ns &&
               w.diag_LL().ubound(0) >= ns,
           "m%W arrays smaller than the wing");
    }
    // --- LE and TE (:148-158)
    for (int iW = 1; iW <= nW; ++iW) {
      const auto& Mi = M[iW - 1];
      auto pos = Mi.Position();
      auto td = Mi.TranslationDisp();
      auto ori = Mi.Orientation();
      auto pw = wing(pW, iW);
      auto w = wing(mW, iW);
      auto ch = pw.chord_LL();
      auto LE = w.LE();
      auto TE = w.TE();
      for (int iSpan = 1; iSpan <= pw.nSpan() + 1; ++iSpan) {
        ReKi Pref[3];
        for (int c = 1; c <= 3; ++c) Pref[c - 1] = static_cast<ReKi>(static_cast<R8>(pos(c, iSpan)) + td(c, iSpan));
        const ReKi dle = -(ch(iSpan) / OFK_LIT(4.));
        const ReKi dte = +(OFK_LIT(3.) * ch(iSpan) / OFK_LIT(4.));
        for (int c = 1; c <= 3; ++c) {
          LE(c, iSpan) = static_cast<ReKi>(static_cast<R8>(Pref[c - 1]) + static_cast<R8>(dle) * ori(2, c, iSpan));
          TE(c, iSpan) = static_cast<ReKi>(static_cast<R8>(Pref[c - 1]) + static_cast<R8>(dte) * ori(2, c, iSpan));
        }
      }
    }
    // --- Panel vectors (:168-196)
    for (int iW = 1; iW <= nW; ++iW) {
      auto pw = wing(pW, iW);
      auto w = wing(mW, iW);
      auto LE = w.LE();
      auto TE = w.TE();
      auto Tang = w.Tang();
      auto Norm = w.Norm();
      auto dl = w.dl();
      auto Orth = w.Orth();
      auto Area = w.Area();
      auto diag = w.diag_LL();
      const int l0 = LE.lbound(0), t0 = TE.lbound(0);
      for (int iSpan = 1; iSpan <= pw.nSpan(); ++iSpan) {
        ReKi P1[3], P2[3], P3[3], P4[3], P5[3], P6[3], P7[3], P8[3], P9[3], P10[3], DP1[3], DP2[3], DP3[3];
        for (int c = 0; c < 3; ++c) {
          P1[c] = LE(l0 + c, iSpan);
          P4[c] = LE(l0 + c, iSpan + 1);
          P3[c] = TE(t0 + c, iSpan + 1);
          P2[c] = TE(t0 + c, iSpan);
        }
        for (int c = 0; c < 3; ++c) {
          P8[c] = (P1[c] + P4[c]) / ReKi(2);
          P6[c] = (P2[c] + P3[c]) / ReKi(2);
          P5[c] = (P1[c] + P2[c]) / ReKi(2);
          P7[c] = (P4[c] + P3[c]) / ReKi(2);
          P9[c] = OFK_LIT(0.75) * P1[c] + OFK_LIT(0.25) * P2[c];
          P10[c] = OFK_LIT(0.75) * P4[c] + OFK_LIT(0.25) * P3[c];
        }
        for (int c = 0; c < 3; ++c) {
          DP1[c] = P6[c] - P8[c];
          DP2[c] = P10[c] - P9[c];
          DP3[c] = P7[c] - P5[c];
        }
        ReKi T[3], N[3], O[3], A[3];
        const ReKi n1 = two_norm(DP1);
        for (int c = 0; c < 3; ++c) T[c] = DP1[c] / n1;
        for (int c = 0; c < 3; ++c) Tang(c + 1, iSpan) = T[c];
        cross(DP1, DP2, N);
        const ReKi nn = two_norm(N);
        for (int c = 0; c < 3; ++c) N[c] = N[c] / nn;
        for (int c = 0; c < 3; ++c) Norm(c + 1, iSpan) = N[c];
        for (int c = 0; c < 3; ++c) dl(c + 1, iSpan) = DP2[c];
        cross(N, T, O);
        for (int c = 0; c < 3; ++c) Orth(c + 1, iSpan) = O[c];
        cross(DP1, DP3, A);
        Area(iSpan) = two_norm(A);
        for (int c = 0; c < 3; ++c) DP3[c] = P1[c] - P3[c];
        diag(iSpan) = two_norm(DP3);
      }
    }
    // --- Lifting line panel (:198-216)
    for (int iW = 1; iW <= nW; ++iW) {
      auto pw = wing(pW, iW);
      auto w = wing(mW, iW);
      auto LE = w.LE();
      auto TE = w.TE();
      auto r = w.r_LL();
      for (int iSpan = 1; iSpan <= pw.nSpan() + 1; ++iSpan)
        for (int c = 1; c <= 3; ++c) {
          r(c, iSpan, 1) = TE(c, iSpan) * OFK_LIT(0.25) + LE(c, iSpan) * OFK_LIT(0.75);
          r(c, iSpan, 2) = p.WakeAtTE() ? TE(c, iSpan) : r(c, iSpan, 1);
        }
    }
    // --- Control points and structural velocity (:221-233): InterpArray on whole dimensions
    for (int iW = 1; iW <= nW; ++iW) {
      auto pw = wing(pW, iW);
      auto w = wing(mW, iW);
      auto sLL = pw.s_LL();
      auto sCP = pw.s_CP();
      auto r = w.r_LL();
      auto CP = w.CP();
      const int nk = sLL.extent(0), nn = sCP.extent(0);
      auto xk = [&](int i) { return sLL(sLL.lbound(0) + i - 1); };
      auto xn = [&](int i) { return sCP(sCP.lbound(0) + i - 1); };
      for (int c = 1; c <= 3; ++c) {
        auto yk = [&](int i) { return r(c, r.lbound(1) + i - 1, 1); };
        auto yn = [&](int i) -> ReKi& { return CP(c, CP.lbound(1) + i - 1); };
        interp_array(nk, xk, yk, nn, xn, yn);
      }
    }
    for (int iW = 1; iW <= nW; ++iW) {
      auto pw = wing(pW, iW);
      auto w = wing(mW, iW);
      auto sLL = pw.s_LL();
      auto sCP = pw.s_CP();
      auto tv = M[iW - 1].TranslationVel();
      auto V = w.Vstr_CP();
      const int nk = sLL.extent(0), nn = sCP.extent(0);
      auto xk = [&](int i) { return sLL(sLL.lbound(0) + i - 1); };
      auto xn = [&](int i) { return sCP(sCP.lbound(0) + i - 1); };
      for (int c = 1; c <= 3; ++c) {
        auto yk = [&](int i) { return tv(c, tv.lbound(1) + i - 1); };
        auto yn = [&](int i) -> ReKi& { return V(c, V.lbound(1) + i - 1); };
        interp_array(nk, xk, yk, nn, xn, yn);
      }
    }
  });
}

// AlphaVrel_Generic (FVW_Subs.f90:1785-1804)
int ofk_fvwh_alpha_vrel(const ofk::types::R8Ki* M_ag, const ReKi* Vstr, const ReKi* Vind, const ReKi* Vwnd,
                        const ReKi* KinVisc, const ReKi* Chord, ReKi* Vrel, ReKi* alpha, ReKi* Re) {
  ReKi Vtot_g[3], Vtot_a[3];
  for (int c = 0; c < 3; ++c) Vtot_g[c] = Vwnd[c] - Vstr[c] + Vind[c];
  matmul3(M_ag, Vtot_g, Vtot_a);
  *alpha = std::atan2(Vtot_a[0], Vtot_a[1]);
  *Vrel = std::sqrt(Vtot_a[0] * Vtot_a[0] + Vtot_a[1] * Vtot_a[1]);
  *Re = *Chord * *Vrel / *KinVisc;
  return 0;
}

// FVW_AeroOuts (FVW_Subs.f90:1719-1782); ErrStat/ErrMsg are set by the shim (the pin only clears them)
int ofk_fvwh_aero_outs(const ofk::types::R8Ki* M_sg, const ofk::types::R8Ki* M_ag, const ReKi* Vstr, const ReKi* Vind,
                       const ReKi* Vwnd, const ReKi* KinVisc, const ReKi* Chord, ReKi* AxInd, ReKi* TanInd, ReKi* Vrel,
                       ReKi* phi, ReKi* alpha, ReKi* Re, ReKi* Urel_s) {
  ReKi Vtot_g[3], Vtot_a[3], Vstr_s[3], Vind_s[3], Vwnd_s[3], Vtot_s[3], U[3];
  for (int c = 0; c < 3; ++c) Vtot_g[c] = Vwnd[c] - Vstr[c] + Vind[c];
  matmul3(M_ag, Vtot_g, Vtot_a);
  *alpha = std::atan2(Vtot_a[0], Vtot_a[1]);
  *Vrel = std::sqrt(Vtot_a[0] * Vtot_a[0] + Vtot_a[1] * Vtot_a[1]);
  *Re = *Chord * *Vrel / *KinVisc;
  matmul3(M_sg, Vstr, Vstr_s);
  matmul3(M_sg, Vind, Vind_s);
  matmul3(M_sg, Vwnd, Vwnd_s);
  for (int c = 0; c < 3; ++c) U[c] = Vwnd_s[c] - Vstr_s[c];
  for (int c = 0; c < 3; ++c) Vtot_s[c] = Vwnd_s[c] - Vstr_s[c] + Vind_s[c];
  for (int c = 0; c < 3; ++c) Urel_s[c] = U[c];
  *AxInd = equal_real(U[0], ReKi(0)) ? ReKi(0) : -Vind_s[0] / U[0];
  *TanInd = equal_real(U[1], ReKi(0)) ? ReKi(0) : Vind_s[1] / U[1];
  *phi = std::atan2(Vtot_s[0], Vtot_s[1]);
  return 0;
}

// LiftingLineInducedVelocities' PackLiftingLinePoints (FVW_Subs.f90:1601-1619), LatticeToPoints2D
// (FVW_VortexTools.f90:270-280). CPs: the routine's allocatable local, (ld, ncol). Returns nCPs in *nCPs.
int ofk_fvwh_pack_ll(void* ph, void* mh, int inductionAtCP, ReKi* CPs, int ld, int ncol, int* nCPs) {
  return guarded("pack_ll", [&] {
    V::FVW_ParameterType p(ph);
    V::FVW_MiscVarType m(mh);
    const int nW = p.nWings();
    auto mW = m.W();
    need_w(mW, nW, "size(m%W) < nWings");
    long long tot = 0;
    for (int iW = 1; iW <= nW; ++iW) {
      auto w = wing(mW, iW);
      if (inductionAtCP) {
        auto a = w.CP();
        need(a.lbound(0) <= 1 && a.ubound(0) >= 3, "m%W%CP bounds");
        tot += a.extent(1);
      } else {
        auto a = w.r_LL();
        need(a.lbound(0) <= 1 && a.ubound(0) >= 3 && a.lbound(2) <= 1 && a.ubound(2) >= 1, "m%W%r_LL bounds");
        tot += a.extent(1);
      }
    }
    need(ld >= 3 && tot <= ncol, "CPs smaller than the lifting-line points");
    long long h = 0;
    for (int iW = 1; iW <= nW; ++iW) {
      auto w = wing(mW, iW);
      if (inductionAtCP) {
        auto a = w.CP();
        for (int k = 0; k < a.extent(1); ++k, ++h)
          for (int c = 1; c <= 3; ++c) CPs[(c - 1) + (long long)ld * h] = a(c, a.lbound(1) + k);
      } else {
        auto a = w.r_LL();
        for (int k = 0; k < a.extent(1); ++k, ++h)
          for (int c = 1; c <= 3; ++c) CPs[(c - 1) + (long long)ld * h] = a(c, a.lbound(1) + k, 1);
      }
    }
    *nCPs = (int)h;
  });
}

// LiftingLineInducedVelocities' UnPackLiftingLineVelocities (FVW_Subs.f90:1623-1654), with VecToLattice2D
// (FVW_VortexTools.f90:234-243) and interpextrap_cp2node (:528-552). Uind: the routine's allocatable local.
int ofk_fvwh_unpack_ll(void* ph, void* mh, int inductionAtCP, const ReKi* Uind, int ld, int ncol) {
  return guarded("unpack_ll", [&] {
    V::FVW_ParameterType p(ph);
    V::FVW_MiscVarType m(mh);
    const int nW = p.nWings();
    auto mW = m.W();
    auto pW = p.W();
    need_w(mW, nW, "size(m%W) < nWings");
    need_w(pW, nW, "size(p%W) < nWings");
    long long tot = 0;
    for (int iW = 1; iW <= nW; ++iW) {
      auto w = wing(mW, iW);
      auto pw = wing(pW, iW);
      auto vc = w.Vind_CP();
      auto vl = w.Vind_LL();
      need(vc.lbound(0) <= 1 && vc.ubound(0) >= 3 && vl.lbound(0) <= 1 && vl.ubound(0) >= 3, "Vind_CP/Vind_LL bounds");
      if (inductionAtCP) {
        const int n = pw.s_CP().extent(0);
        need(vc.extent(1) >= n && n >= 1 && vl.extent(1) >= n + 1 && pw.s_LL().extent(0) >= n + 1,
             "interpextrap_cp2node sizes");
        if (n > 1) need(pw.s_CP().extent(0) >= 2, "s_CP size");
        tot += vc.extent(1);
      } else {
        need(vl.ubound(1) >= pw.nSpan() + 1 && vc.ubound(1) >= pw.nSpan() && vl.lbound(1) <= 1 && vc.lbound(1) <= 1,
             "Vind_LL/Vind_CP smaller than nSpan");
        tot += vl.extent(1);
      }
    }
    need(ld == 3 && tot <= ncol, "Uind smaller than the lifting-line points");
    long long h = 0;
    if (inductionAtCP) {
      for (int iW = 1; iW <= nW; ++iW) {
        auto vc = wing(mW, iW).Vind_CP();
        for (int k = 0; k < vc.extent(1); ++k, ++h)
          for (int c = 1; c <= 3; ++c) vc(c, vc.lbound(1) + k) = Uind[(c - 1) + (long long)ld * h];
      }
      for (int iW = 1; iW <= nW; ++iW) {
        auto pw = wing(pW, iW);
        auto w = wing(mW, iW);
        auto sCP = pw.s_CP();
        auto sLL = pw.s_LL();
        auto vc = w.Vind_CP();
        auto vl = w.Vind_LL();
        const int n = sCP.extent(0);
        auto xin = [&](int i) { return sCP(sCP.lbound(0) + i - 1); };
        auto xnew = [&](int i) { return sLL(sLL.lbound(0) + i - 1); };
        for (int c = 1; c <= 3; ++c) {
          auto yin = [&](int i) { return vc(c, vc.lbound(1) + i - 1); };
          auto ynew = [&](int i) -> ReKi& { return vl(c, vl.lbound(1) + i - 1); };
          // InterpArray(xin, yin, xnew(2:n), ynew(2:n))
          interp_array(n, xin, yin, n - 1, [&](int i) { return xnew(i + 1); }, [&](int i) -> ReKi& { return ynew(i + 1); });
          auto lin_extrap = [](ReKi x0, ReKi x1, ReKi y1, ReKi x2, ReKi y2) {
            const ReKi a = (x0 - x1) / (x0 - x2);
            return ReKi(1) / (ReKi(1) - a) * (y1 - a * y2);
          };
          if (n > 1) {
            ynew(1) = lin_extrap(xnew(1), xin(1), yin(1), xin(2), yin(2));
            ynew(n + 1) = lin_extrap(xnew(n + 1), xin(n), yin(n), xin(n - 1), yin(n - 1));
          } else {
            ynew(1) = yin(1);
            ynew(n + 1) = yin(n);
          }
        }
      }
    } else {
      for (int iW = 1; iW <= nW; ++iW) {
        auto vl = wing(mW, iW).Vind_LL();
        for (int k = 0; k < vl.extent(1); ++k, ++h)
          for (int c = 1; c <= 3; ++c) vl(c, vl.lbound(1) + k) = Uind[(c - 1) + (long long)ld * h];
      }
      for (int iW = 1; iW <= nW; ++iW) {
        auto w = wing(mW, iW);
        auto vl = w.Vind_LL();
        auto vc = w.Vind_CP();
        for (int iSpan = 1; iSpan <= nspan(p, iW); ++iSpan)
          for (int c = 1; c <= 3; ++c) vc(c, iSpan) = (vl(c, iSpan) + vl(c, iSpan + 1)) * OFK_LIT(0.5);
      }
    }
  });
}

}  // extern "C"

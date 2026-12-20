// Unit wake-convection: the C API (Fortran shims in FVW.f90 / FVW_Subs.f90 overlay), mode selection and the
// walk from registry objects to unmanaged views (types/FVW_Views.hpp, decision #17). Stateless: every call
// builds its views from the handles it is given and keeps nothing (A6/A7 by construction).
// Every entry returns 0 on success, 1 when an exception was caught (message on stderr; the shim sets
// ErrStat = ErrID_Fatal). Scalars that depend on Fortran kinds or literals come from the shim.
#include "wake_convection.hpp"

#include "common/ofk_runtime.hpp"
#include "types/FVW_Views.hpp"
#include "wake_convection_common.hpp"

#include <cstdio>
#include <exception>
#include <stdexcept>

namespace ofk_wc {
namespace strict {
void ccsd_r(const Par&, const std::vector<WingM>&, int, int, const StateX&, int);
void ccsd_eps(const Par&, const StateX&, const StateX&, int, ReKi);
void euler(const Par&, int, int, const StateX&, const StateX&, ReKi);
void rk4_stage(const Par&, int, int, int, const StateX&, const StateX&, const StateX&, const StateX&, ReKi);
void rk4_final(const Par&, int, int, const StateX&, const StateX&, const StateX&, const StateX&, const StateX&,
               const StateX&, ReKi);
void interp(const Par&, const StateX&, const StateX&, const StateX&, ReKi);
void propagate(const Par&, const StateX&, const StateX&, ReKi);
void ground(const Par&, int, int, const StateX&, ReKi, ReKi, int&, int&);
long long windpack(const Par&, const StateX&, ReKi*, long long, long long);
void windunpack(const Par&, const std::vector<WingM>&, const ReKi*, long long, long long);
}  // namespace strict
namespace fast {
void ccsd_r(const Par&, const std::vector<WingM>&, int, int, const StateX&, int);
void ccsd_eps(const Par&, const StateX&, const StateX&, int, ReKi);
void euler(const Par&, int, int, const StateX&, const StateX&, ReKi);
void rk4_stage(const Par&, int, int, int, const StateX&, const StateX&, const StateX&, const StateX&, ReKi);
void rk4_final(const Par&, int, int, const StateX&, const StateX&, const StateX&, const StateX&, const StateX&,
               const StateX&, ReKi);
void interp(const Par&, const StateX&, const StateX&, const StateX&, ReKi);
void propagate(const Par&, const StateX&, const StateX&, ReKi);
void ground(const Par&, int, int, const StateX&, ReKi, ReKi, int&, int&);
long long windpack(const Par&, const StateX&, ReKi*, long long, long long);
void windunpack(const Par&, const std::vector<WingM>&, const ReKi*, long long, long long);
}  // namespace fast

namespace {
namespace V = ofk::types::FVW;

F3 mk3(const ofk::types::Arr<ReKi, 3>& a) {
  F3 f;
  f.v = UView3(a.data(), a.extent(0), a.extent(1), a.extent(2));
  f.l0 = a.lbound(0);
  f.l1 = a.lbound(1);
  f.l2 = a.lbound(2);
  f.alloc = a.allocated();
  return f;
}
F2 mk2(const ofk::types::Arr<ReKi, 2>& a) {
  F2 f;
  f.v = UView2(a.data(), a.extent(0), a.extent(1));
  f.l0 = a.lbound(0);
  f.l1 = a.lbound(1);
  f.alloc = a.allocated();
  return f;
}

Par par(void* ph) {
  V::FVW_ParameterType p(ph);
  Par r;
  r.nWings = p.nWings();
  r.nNWMax = p.nNWMax();
  r.nNWFree = p.nNWFree();
  r.nFWMax = p.nFWMax();
  r.nFWFree = p.nFWFree();
  r.iNWStart = p.iNWStart();
  r.WakeRegMethod = p.WakeRegMethod();
  r.kFrozenNWStart = p.kFrozenNWStart();
  r.kFrozenNWEnd = p.kFrozenNWEnd();
  auto W = p.W();
  if (W.extent(0) < r.nWings) throw std::runtime_error("size(p%W) < p%nWings");
  for (int iW = 1; iW <= r.nWings; ++iW) r.nSpan.push_back(W(W.lbound(0) + iW - 1).nSpan());
  return r;
}

// x%W(1:nWings) (or a nested FVW_ContinuousStateType such as m%dxdt)
StateX states(const V::FVW_ContinuousStateType& x, int nWings) {
  auto W = x.W();
  if (!W.allocated() || W.extent(0) < nWings) throw std::runtime_error("FVW_ContinuousStateType%W smaller than p%nWings");
  StateX s;
  s.reserve(nWings);
  for (int iW = 1; iW <= nWings; ++iW) {
    V::Wng_ContinuousStateType w = W(W.lbound(0) + iW - 1);
    WingX a;
    a.rNW = mk3(w.r_NW());
    a.rFW = mk3(w.r_FW());
    a.eNW = mk3(w.Eps_NW());
    a.eFW = mk3(w.Eps_FW());
    a.gNW = mk2(w.Gamma_NW());
    a.gFW = mk2(w.Gamma_FW());
    s.push_back(a);
  }
  return s;
}
StateX states(void* xh, int nWings) { return states(V::FVW_ContinuousStateType(xh), nWings); }

// m%W(:): all of them (the means loop on size(m%W)); at least nWings
std::vector<WingM> misc(const V::FVW_MiscVarType& m, int nWings) {
  auto W = m.W();
  if (!W.allocated() || W.extent(0) < nWings) throw std::runtime_error("size(m%W) < p%nWings");
  std::vector<WingM> r;
  for (int i = 0; i < W.extent(0); ++i) {
    V::Wng_MiscVarType w = W(W.lbound(0) + i);
    WingM a;
    a.VindNW = mk3(w.Vind_NW());
    a.VindFW = mk3(w.Vind_FW());
    a.VwndNW = mk3(w.Vwnd_NW());
    a.VwndFW = mk3(w.Vwnd_FW());
    r.push_back(a);
  }
  return r;
}

bool strict_mode() { return ofk::mode() == ofk::Mode::strict; }

template <class F>
int guarded(const char* what, F&& f) {
  try {
    ofk::ensure_initialized();
    f();
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "ofk_wc_%s: %s\n", what, e.what());
  } catch (...) {
    std::fprintf(stderr, "ofk_wc_%s: unknown exception\n", what);
  }
  return 1;
}
}  // namespace
}  // namespace ofk_wc

using namespace ofk_wc;
#define OFK_WC_CALL(fn, ...) (strict_mode() ? strict::fn(__VA_ARGS__) : fast::fn(__VA_ARGS__))

extern "C" {

int ofk_wc_ccsd_r(void* ph, void* mh, void* dh, int bFree) {
  return guarded("ccsd_r", [&] {
    const Par p = par(ph);
    V::FVW_MiscVarType m(mh);
    const auto mW = misc(m, p.nWings);
    const StateX d = states(dh, p.nWings);
    OFK_WC_CALL(ccsd_r, p, mW, m.nNW(), m.nFW(), d, bFree);
  });
}

int ofk_wc_ccsd_eps(void* ph, void* xh, void* dh, const ReKi* visc_fact) {
  return guarded("ccsd_eps", [&] {
    const Par p = par(ph);
    const StateX d = states(dh, p.nWings);
    const StateX x = states(xh, p.nWings);
    OFK_WC_CALL(ccsd_eps, p, x, d, p.WakeRegMethod, *visc_fact);
  });
}

int ofk_wc_euler(void* ph, void* xh, void* mh, const ReKi* dt) {
  return guarded("euler", [&] {
    const Par p = par(ph);
    V::FVW_MiscVarType m(mh);
    const StateX x = states(xh, p.nWings);
    const StateX d = states(m.dxdt(), p.nWings);
    OFK_WC_CALL(euler, p, m.nNW(), m.nFW(), x, d, *dt);
  });
}

int ofk_wc_rk4_stage(void* ph, void* mh, int stage, void* xh, void* kh, void* th, const ReKi* dt) {
  return guarded("rk4_stage", [&] {
    if (stage < 1 || stage > 4) throw std::runtime_error("stage must be 1..4");
    const Par p = par(ph);
    V::FVW_MiscVarType m(mh);
    const StateX x = states(xh, p.nWings), k = states(kh, p.nWings);
    const StateX t = stage < 4 ? states(th, p.nWings) : StateX{};
    const StateX d = states(m.dxdt(), p.nWings);
    OFK_WC_CALL(rk4_stage, p, m.nNW(), m.nFW(), stage, x, d, k, t, *dt);
  });
}

int ofk_wc_rk4_final(void* ph, void* mh, void* xh, void* k1h, void* k2h, void* k3h, void* k4h, const ReKi* dt) {
  return guarded("rk4_final", [&] {
    const Par p = par(ph);
    V::FVW_MiscVarType m(mh);
    const StateX x = states(xh, p.nWings), d = states(m.dxdt(), p.nWings);
    const StateX k1 = states(k1h, p.nWings), k2 = states(k2h, p.nWings), k3 = states(k3h, p.nWings),
                 k4 = states(k4h, p.nWings);
    OFK_WC_CALL(rk4_final, p, m.nNW(), m.nFW(), x, d, k1, k2, k3, k4, *dt);
  });
}

int ofk_wc_interp(void* ph, void* s1h, void* s2h, void* xh, const ReKi* fact) {
  return guarded("interp", [&] {
    const Par p = par(ph);
    const StateX s1 = states(s1h, p.nWings), s2 = states(s2h, p.nWings), x = states(xh, p.nWings);
    OFK_WC_CALL(interp, p, s1, s2, x, *fact);
  });
}

int ofk_wc_propagate(void* ph, void* mh, void* xh, const ReKi* sentinel) {
  return guarded("propagate", [&] {
    const Par p = par(ph);
    V::FVW_MiscVarType m(mh);
    const StateX x = states(xh, p.nWings), d = states(m.dxdt(), p.nWings);
    OFK_WC_CALL(propagate, p, x, d, *sentinel);
  });
}

int ofk_wc_ground(void* ph, void* xh, void* mh, const ReKi* ground, const ReKi* above, int* nBelow, int* nBelowFW) {
  return guarded("ground", [&] {
    const Par p = par(ph);
    V::FVW_MiscVarType m(mh);
    const StateX x = states(xh, p.nWings);
    OFK_WC_CALL(ground, p, m.nNW(), m.nFW(), x, *ground, *above, *nBelow, *nBelowFW);
  });
}

int ofk_wc_windpack(void* ph, void* xh, ReKi* r_wind, int ld, int ncol, int* iP_end) {
  return guarded("windpack", [&] {
    const Par p = par(ph);
    long long need = *iP_end;
    for (int iW = 0; iW < p.nWings; ++iW) need += static_cast<long long>(p.nSpan[iW] + 1) * (p.nNWMax + 1);
    if (p.nFWMax > 0) need += static_cast<long long>(p.nWings) * (FWnSpan + 1) * (p.nFWMax + 1);
    if (ld < 3 || need > ncol) throw std::runtime_error("r_wind too small for the NW/FW points");
    const StateX x = states(xh, p.nWings);
    *iP_end = static_cast<int>(OFK_WC_CALL(windpack, p, x, r_wind, ld, *iP_end));
  });
}

int ofk_wc_windunpack(void* ph, void* mh, const ReKi* V_wind, int ld, int ncol, int iP_end) {
  return guarded("windunpack", [&] {
    const Par p = par(ph);
    long long need = iP_end;
    for (int iW = 0; iW < p.nWings; ++iW) need += static_cast<long long>(p.nSpan[iW] + 1) * (p.nNWMax + 1);
    if (p.nFWMax > 0) need += static_cast<long long>(p.nWings) * (FWnSpan + 1) * (p.nFWMax + 1);
    if (ld < 3 || need > ncol) throw std::runtime_error("V_wind too small for the NW/FW points");
    V::FVW_MiscVarType m(mh);
    const auto mW = misc(m, p.nWings);
    OFK_WC_CALL(windunpack, p, mW, V_wind, ld, iP_end);
  });
}

}  // extern "C"

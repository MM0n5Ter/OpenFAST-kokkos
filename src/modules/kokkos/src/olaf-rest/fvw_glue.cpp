// Unit olaf-rest, sub-unit S1 fvw-step-glue: the per-step glue of FVW.f90 in plain C++, on the generated type views
// (notes/types-views.md, notes/olaf-rest-placement.md, tests/olaf-rest/unit.md). No Kokkos. This file is
//
//   FVW_UpdateStates, FVW_CalcConstrStateResidual, CalcOutputForAD, FVW_CalcOutput,
//   CalculateInputsAndOtherStatesForUA, UA_UpdateState_Wrapper, UA_SetGammaDyn
//
// (pin FVW.f90:567-796, 1353-1547, 1725-1871). Fortran owns every object (decision #17). The overlay FVW.f90 passes
// addresses (ofk_handle); the routines here read and write fields through the views and call every routine that is
// not glue (other FVW sub-units, registry copy/destroy/interpolation, UnsteadyAero, VTK) through bind(C) thunks
// (ofk_fvwg_cb_*, olaf-rest/ofk_fvw_glue_thunks.inc, compiled inside module FVW). No state between calls: the
// locals uInterp and z_guess are Fortran objects made and freed by thunks within the call; the pin's `save` notice
// flags of FVW_CalcOutput live in a thunk (audit G1). Audit items G1-G22: notes/olaf-rest-placement.md §6.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "common/ofk_errstat.hpp"
#include "olaf-rest/fvw_glue.hpp"
#include "types/FVW_Views.hpp"

namespace {

using namespace ofk::types;
using ofk::Err;
using ofk::rtrim;
namespace FV = ofk::types::FVW;

// Fortran parameters the glue tests against (ofk_fvwg_cb_consts; type ofk_fvwg_consts_t in FVW.f90).
struct Consts {
  std::int32_t ErrID_None, ErrID_Fatal, AbortErrLev, ErrMsgLen;
  std::int32_t idEuler1, idRK4, idCircPrescribed;
};

extern "C" {
void ofk_fvwg_cb_consts(Consts* c);
void ofk_fvwg_cb_wrscr(const char* s, int n);
void ofk_fvwg_cb_new_locals(void** ui, void** zg);
void ofk_fvwg_cb_del_locals(void* ui, void* zg);
// Every thunk with (errStat, errMsg): errMsg is ErrMsgLen characters, written only when errStat /= ErrID_None
// (except FakeGroundEffect: always written, the pin passes the caller's own pair).
void ofk_fvwg_cb_CopyInput(void* u1, int nU, void* ui, int* errStat, char* errMsg);
void ofk_fvwg_cb_ExtrapInterp(void* u1, int nUt, const double* utimes, void* ui, double t, int* errStat, char* errMsg);
void ofk_fvwg_cb_Wings_Panelling(void* u, void* p, void* m, int* errStat, char* errMsg);
void ofk_fvwg_cb_Map_LL_NW(void* p, void* m, void* z, void* x, ReKi ShedScale, int* errStat, char* errMsg);
void ofk_fvwg_cb_Map_NW_FW(void* p, void* m, void* z, void* x, int* errStat, char* errMsg);
void ofk_fvwg_cb_LiftingLineInducedVelocities(void* p, void* x, void* m, int* errStat, char* errMsg);
void ofk_fvwg_cb_AlphaVrel_Generic(const R8Ki* M_ag, const ReKi* Vstr, const ReKi* Vind, const ReKi* Vwnd,
                                   const ReKi* KinVisc, const ReKi* Chord, ReKi* Vrel, ReKi* alpha, ReKi* Re);
void ofk_fvwg_cb_DistributeRequestedWind_NWFW(void* u1, void* p, void* m);
void ofk_fvwg_cb_CopyContState(void* src, void* dst);
void ofk_fvwg_cb_Euler1(double t, void* ui, void* p, void* x, void* xd, void* z, void* o, void* m, int* errStat,
                        char* errMsg);
void ofk_fvwg_cb_RK4(double t, void* u1, int nU, const double* utimes, int nUt, void* p, void* x, void* xd, void* z,
                     void* o, void* m, int* errStat, char* errMsg);
void ofk_fvwg_cb_PropagateWake(void* p, void* m, void* z, void* x, int* errStat, char* errMsg);
void ofk_fvwg_cb_ContStates_Interp(double t, void* p, void* x, void* m, int* errStat, char* errMsg);
void ofk_fvwg_cb_zguess_fill(void* p, void* z, void* zg);
void ofk_fvwg_cb_CalcConstrStateResidual(double t, void* ui, void* p, void* x, void* xd, void* zg, void* o, void* m,
                                         void* z, void* AF1, int nAF, int iLabel, int* errStat, char* errMsg);
void ofk_fvwg_cb_FakeGroundEffect(void* p, void* x, void* m, int* errStat, char* errMsg);
void ofk_fvwg_cb_SetRequestedWindPoints(void* p, void* x, void* m);
void ofk_fvwg_cb_UA_UpdateStates(int i, int j, double t, int n, const double* uTimes, void* p, void* x, void* xd,
                                 void* o, void* m, void* AF1, int nAF, int* errStat, char* errMsg);
void ofk_fvwg_cb_NodeText(int i, int j, char* text25);
void ofk_fvwg_cb_UA_CalcOutput(int j, int iW, double t, void* p, void* x, void* xd, void* o, void* m, void* AF1,
                               int nAF, int* errStat, char* errMsg);
void ofk_fvwg_cb_DistributeRequestedWind_LL(void* u, void* p, void* m);
void ofk_fvwg_cb_alloc_zout(void* p, void* z);
void ofk_fvwg_cb_Wings_ComputeCirculation(double t, void* z, void* zg, void* p, void* x, void* m, void* AF1, int nAF,
                                          int iLabel, int* errStat, char* errMsg);
void ofk_fvwg_cb_srcPnl_ExtVelocities_OnPanels(void* u, void* p, void* x, void* m, int* errStat, char* errMsg);
void ofk_fvwg_cb_sigma_alloc(void* p, void* z);
void ofk_fvwg_cb_srcPnl_solve(void* p, void* m, void* z, int* errStat, char* errMsg);
void ofk_fvwg_cb_sigma_from_rhs(void* m, void* z);
void ofk_fvwg_cb_srcPnl_calcOutput(void* p, void* m, void* z);
void ofk_fvwg_cb_notices(double t, int iStepFVW, void* p);
void ofk_fvwg_cb_WriteVTKOutputs(double t, int VTKstep, void* u, void* p, void* x, void* z, void* m, int* errStat,
                                 char* errMsg);
}

// The ErrStat2/ErrMsg2 pair of one routine, and the buffer a thunk writes its message to.
struct Err2 : Err {
  std::vector<char> buf;
  const Consts& c;
  explicit Err2(const Consts& c_) : Err(static_cast<std::size_t>(c_.ErrMsgLen)), buf(c_.ErrMsgLen), c(c_) {}
  int* s() { return &stat; }
  char* b() { return buf.data(); }
  // After a thunk: the message is defined only when the status is not ErrID_None.
  void take() {
    if (stat != c.ErrID_None) msg = rtrim(buf.data(), buf.size());
  }
};

void wrscr(const std::string& s) { ofk_fvwg_cb_wrscr(s.data(), static_cast<int>(s.size())); }

// y(1:3,:) = 0 for a 2-D array with first extent >= 3.
void zero_rows3(const Arr<ReKi, 2>& a) {
  for (int k = a.lbound(1); k <= a.ubound(1); ++k)
    for (int r = 1; r <= 3; ++r) a(a.lbound(0) + r - 1, k) = 0;
}

// ---- CalculateInputsAndOtherStatesForUA (pin FVW.f90:1725-1780) ----
void CalculateInputsForUA(const Consts& c, int InputIndex, const FV::FVW_InputType& u, const FV::FVW_ParameterType& p,
                          void* x, const FV::FVW_MiscVarType& m, Err& e) {
  Err2 e2(c);
  e.clear();
  const int nWings = p.nWings();
  // --- Induction on the lifting line control points
  if (p.Induction()) {
    ofk_fvwg_cb_LiftingLineInducedVelocities(p.handle(), x, m.handle(), e2.s(), e2.b());
    e2.take();
    e.set(e2, "CalculateInputsAndOtherStatesForUA", c.ErrID_None);
    if (e.stat >= c.AbortErrLev) return;
  } else {
    for (int iW = 1; iW <= nWings; ++iW) zero_rows3(m.W()(iW).Vind_LL());
  }
  if (p.InductionAtCP()) {
    if (m.nNW() <= 1) {
      for (int iW = 1; iW <= nWings; ++iW) zero_rows3(m.W()(iW).Vind_LL());
    }
  }
  // --- UA inputs (audit G17)
  const ReKi KinVisc = p.KinVisc();
  for (int iW = 1; iW <= nWings; ++iW) {
    const FV::Wng_MiscVarType mW = m.W()(iW);
    const FV::Wng_ParameterType pW = p.W()(iW);
    const FV::Wng_InputType uW = u.W()(iW);
    const MeshType mesh = u.WingsMesh()(iW);
    const auto Orientation = mesh.Orientation();
    const auto TranslationVel = mesh.TranslationVel();
    const auto Vind_LL = mW.Vind_LL();
    const auto Vwnd_LL = uW.Vwnd_LL();
    const auto chord_LL = pW.chord_LL();
    const auto omega_z = uW.omega_z();
    const auto u_UA = mW.u_UA();
    const int nSpan = pW.nSpan();
    for (int i = 1; i <= nSpan + 1; ++i) {
      const ofk::types::UnsteadyAero::UA_InputType uua = u_UA(i, InputIndex);
      ofk_fvwg_cb_AlphaVrel_Generic(&Orientation(1, 1, i), &TranslationVel(1, i), &Vind_LL(1, i), &Vwnd_LL(1, i),
                                    &KinVisc, &chord_LL(i), &uua.U(), &uua.alpha(), &uua.Re());
      const auto v_ac = uua.v_ac();
      const ReKi alpha = uua.alpha();
      const ReKi U = uua.U();
      v_ac(1) = std::sin(alpha) * U;
      v_ac(2) = std::cos(alpha) * U;
      uua.omega() = omega_z(i);
      uua.UserProp() = 0;
    }
  }
}

// ---- UA_UpdateState_Wrapper (pin FVW.f90:1783-1827; audit G18, G19) ----
void UA_UpdateState_Wrapper(const Consts& c, void* AF1, int nAF, double t, int n, const double* uTimes,
                            const FV::FVW_ParameterType& p, void* x, void* xd, void* o, void* m, Err& e) {
  static const char RoutineName[] = "UA_UpdateState_Wrapper";
  Err2 e2(c);
  e.clear();
  e2.clear();
  const int nWings = p.nWings();
  for (int j = 1; j <= nWings; ++j) {
    const int nSpan = p.W()(j).nSpan();
    for (int i = 1; i <= nSpan + 1; ++i) {
      ofk_fvwg_cb_UA_UpdateStates(i, j, t, n, uTimes, p.handle(), x, xd, o, m, AF1, nAF, e2.s(), e2.b());
      e2.take();
      if (e2.stat != c.ErrID_None) {
        char nt[25];
        ofk_fvwg_cb_NodeText(i, j, nt);
        const std::string rn = std::string(RoutineName) + rtrim(nt, sizeof nt);
        e.set(e2, rn.c_str(), c.ErrID_None);
        wrscr(e.msg);
        if (e.stat >= c.AbortErrLev) return;
      }
    }
  }
  e.set(e2, RoutineName, c.ErrID_None);
}

// ---- UA_SetGammaDyn (pin FVW.f90:1831-1871; audit G4, G20). e is the caller's own pair: reset here. ----
void UA_SetGammaDyn(const Consts& c, double t, const FV::FVW_ParameterType& p, void* x, void* xd, void* o,
                    const FV::FVW_MiscVarType& m, void* AF1, int nAF, const FV::FVW_ConstraintStateType& z, Err& e) {
  static const char RoutineName[] = "UA_SetGammaDyn";
  const int InputIndex = 2;  // we will always use values at t+dt in this routine
  Err2 e2(c);
  e.stat = 0;
  e.msg.clear();
  const ReKi half = static_cast<ReKi>(0.5);
  const int nWings = p.nWings();
  for (int iW = 1; iW <= nWings; ++iW) {
    const FV::Wng_ParameterType pW = p.W()(iW);
    const auto chord_LL = pW.chord_LL();
    const auto Gamma_LL = z.W()(iW).Gamma_LL();
    // Gamma_LL is expressed at CP, so we average the dynamic gamma from both nodes
    int j = 1;
    ofk_fvwg_cb_UA_CalcOutput(j, iW, t, p.handle(), x, xd, o, m.handle(), AF1, nAF, e2.s(), e2.b());
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
    ReKi Gamma_dyn_prev;
    {
      const FV::Wng_MiscVarType mW = m.W()(iW);
      const ReKi Cl = mW.y_UA().Cl();
      const ReKi U = mW.u_UA()(j, InputIndex).U();
      Gamma_dyn_prev = half * Cl * U * chord_LL(j);
    }
    const int nSpan = pW.nSpan();
    for (j = 2; j <= nSpan + 1; ++j) {
      ofk_fvwg_cb_UA_CalcOutput(j, iW, t, p.handle(), x, xd, o, m.handle(), AF1, nAF, e2.s(), e2.b());
      e2.take();
      e.set(e2, RoutineName, c.ErrID_None);
      const FV::Wng_MiscVarType mW = m.W()(iW);
      const ReKi Cl = mW.y_UA().Cl();
      const ReKi U = mW.u_UA()(j, InputIndex).U();
      const ReKi Gamma_dyn = half * Cl * U * chord_LL(j);
      const ReKi Gamma_dyn_avg = (Gamma_dyn + Gamma_dyn_prev) * half;
      Gamma_dyn_prev = Gamma_dyn;
      Gamma_LL(j - 1) = Gamma_dyn_avg;
    }
  }
}

// ---- FVW_CalcConstrStateResidual (pin FVW.f90:1353-1422; audit G5, G14, G15). zout's allocatable parts were freed
// by the Fortran entry (intent(out)) before the shim called here. ----
void CalcConstrStateResidual(const Consts& c, double t, void* u, const FV::FVW_ParameterType& p, void* x, void* zg,
                             const FV::FVW_OtherStateType& o, const FV::FVW_MiscVarType& m, void* zout, void* AF1,
                             int nAF, int iLabel, Err& e) {
  static const char RoutineName[] = "FVW_CalcConstrStateResidual";
  Err2 e2(c);
  e.clear();
  auto failed = [&]() {
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
    return e.stat >= c.AbortErrLev;
  };
  // Distribute the Wind we requested to Inflow wind to storage Misc arrays (input: V_wind, output: m%W%Vwnd_LL)
  ofk_fvwg_cb_DistributeRequestedWind_LL(u, p.handle(), m.handle());

  ofk_fvwg_cb_alloc_zout(p.handle(), zout);
  {
    const FV::FVW_ConstraintStateType z(zout);
    const int nWings = p.nWings();
    for (int iW = 1; iW <= nWings; ++iW) {
      const auto G = z.W()(iW).Gamma_LL();
      for (int k = G.lbound(0); k <= G.ubound(0); ++k) G(k) = static_cast<ReKi>(-999999);
    }
  }

  ofk_fvwg_cb_Wings_ComputeCirculation(t, zout, zg, p.handle(), x, m.handle(), AF1, nAF, iLabel, e2.s(), e2.b());
  if (failed()) return;

  // ---- Source panels
  const FV::T_SrcPanlParam sp = p.SrcPnl();
  if (sp.n() > 0) {
    const int iStep = m.iStep();
    if (iStep % p.nSrcPnlUpdate() == 0 || iStep < 3) {
      // Map LL circulation to states
      ofk_fvwg_cb_Map_LL_NW(p.handle(), m.handle(), zout, x, o.ShedScale(), e2.s(), e2.b());
      if (failed()) return;
      // Compute Wind (Uwnd) and induced velocity (Uext) from elements different than panels
      ofk_fvwg_cb_srcPnl_ExtVelocities_OnPanels(u, p.handle(), x, m.handle(), e2.s(), e2.b());
      if (failed()) return;
      ofk_fvwg_cb_sigma_alloc(p.handle(), zout);
      {
        const FV::FVW_ConstraintStateType z(zout);
        const auto Sigma = z.SrcPnl().Sigma();
        for (int k = Sigma.lbound(0); k <= Sigma.ubound(0); ++k) Sigma(k) = 0;
      }
      ofk_fvwg_cb_srcPnl_solve(p.handle(), m.handle(), zout, e2.s(), e2.b());
      if (failed()) return;
    } else {
      ofk_fvwg_cb_sigma_from_rhs(m.handle(), zout);  // Use previous intensities
    }
  }
}

// ---- CalcOutputForAD (pin FVW.f90:1426-1469; audit G16) ----
void CalcOutputForAD(const Consts& c, void* u, const FV::FVW_ParameterType& p, void* x, const FV::FVW_OutputType& y,
                     const FV::FVW_MiscVarType& m, Err& e) {
  static const char RoutineName[] = "FVW_CalcOutput";
  Err2 e2(c);
  e.clear();
  // Control points location and structural velocity
  ofk_fvwg_cb_Wings_Panelling(u, p.handle(), m.handle(), e2.s(), e2.b());
  e2.take();
  e.set(e2, RoutineName, c.ErrID_None);
  const int nWings = p.nWings();
  if (p.Induction()) {
    ofk_fvwg_cb_LiftingLineInducedVelocities(p.handle(), x, m.handle(), e2.s(), e2.b());
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
    // Transfer to output
    for (int iW = 1; iW <= nWings; ++iW) {
      const auto V = y.W()(iW).Vind();
      const auto L = m.W()(iW).Vind_LL();
      for (int r = 0; r < 3; ++r)
        for (int k = 0; k < V.extent(1); ++k)
          V(V.lbound(0) + r, V.lbound(1) + k) = L(L.lbound(0) + r, L.lbound(1) + k);
    }
  } else {
    for (int iW = 1; iW <= nWings; ++iW) zero_rows3(y.W()(iW).Vind());
  }
}

// ---- FVW_CalcOutput (pin FVW.f90:1472-1547; audit G1, G2, G22) ----
void CalcOutput(const Consts& c, double t, void* u, const FV::FVW_ParameterType& p, void* x, void* z,
                const FV::FVW_OutputType& y, const FV::FVW_MiscVarType& m, Err& e) {
  static const char RoutineName[] = "FVW_CalcOutput";
  Err2 e2(c);
  e.clear();
  // Compute induced velocity at AD nodes
  CalcOutputForAD(c, u, p, x, y, m, e2);
  e.set(e2, RoutineName, c.ErrID_None);

  // --- Source Panels: Compute velocity, pressure, loads on the source panels
  if (p.SrcPnl().n() > 0) ofk_fvwg_cb_srcPnl_calcOutput(p.handle(), m.handle(), z);

  // Write some info to screen when major milestone achieved (the save flags stay in Fortran, G1)
  const int iStepFVW = static_cast<int>(std::floor(t / p.DTfvw() + 1.0E-6));
  ofk_fvwg_cb_notices(t, iStepFVW, p.handle());

  // --- Export to VTK
  const int VTKstep = m.FirstCall() ? 0 : m.iStep() + 1;  // first call ever (t=0), special handling for init
  ofk_fvwg_cb_WriteVTKOutputs(t, VTKstep, u, p.handle(), x, z, m.handle(), e2.s(), e2.b());
  e2.take();
  e.set(e2, RoutineName, c.ErrID_None);
}

// The locals uInterp and z_guess of FVW_UpdateStates: Fortran objects, destroyed on every exit (CleanUp, G6).
struct Locals {
  void* ui = nullptr;
  void* zg = nullptr;
  Locals() { ofk_fvwg_cb_new_locals(&ui, &zg); }
  ~Locals() { ofk_fvwg_cb_del_locals(ui, zg); }
  Locals(const Locals&) = delete;
  Locals& operator=(const Locals&) = delete;
};

// ---- FVW_UpdateStates (pin FVW.f90:567-796; audit G3-G13) ----
void UpdateStates(const Consts& c, double t, int n, void* u1, int nU, const double* utimes, int nUt,
                  const FV::FVW_ParameterType& p, void* x, void* xd, void* z, const FV::FVW_OtherStateType& o,
                  void* AF1, int nAF, const FV::FVW_MiscVarType& m, Err& e) {
  static const char RoutineName[] = "FVW_UpdateStates";
  Err2 e2(c);
  e.clear();
  Locals loc;
  auto failed = [&]() {  // e2 is taken by the caller (thunks) or set by a C++ routine
    e.set(e2, RoutineName, c.ErrID_None);
    return e.stat >= c.AbortErrLev;
  };
  auto rollback = [&]() {  // RollBackPreviousTimeStep: decrease wake length if maximum not reached
    if (m.nNW() == p.nNWMax()) m.nFW() = std::max(m.nFW() - 1, 0);
    m.nNW() = std::max(m.nNW() - 1, 0);
  };
  auto prepare = [&]() {  // PrepareNextTimeStep: increase wake length if maximum not reached
    if (m.nNW() == p.nNWMax()) m.nFW() = std::min(m.nFW() + 1, p.nFWMax());
    m.nNW() = std::min(m.nNW() + 1, p.nNWMax());
  };
  void* const ph = p.handle();
  void* const mh = m.handle();
  void* const oh = o.handle();
  const double DTaero = p.DTaero();
  const double DTfvw = p.DTfvw();

  // --- Handling of time step, and time compared to previous call
  m.iStep() = n;
  const bool bOverCycling = DTfvw > DTaero;
  // Reevaluation: two repetitive calls starting from the same time, we will roll back the wake emission (G7, G8)
  bool bReevaluation = false;
  if (std::abs(t - m.OldWakeTime()) < 0.25 * DTaero) bReevaluation = true;
  // Compute Induced wake effects only if time since last compute is > DTfvw
  if ((t - m.OldWakeTime()) >= DTfvw - 0.25 * DTaero) {
    m.OldWakeTime() = t;
    m.ComputeWakeInduced() = true;
  } else {
    m.ComputeWakeInduced() = false;
  }
  if (bReevaluation) {
    if (m.InfoReeval()) {
      wrscr(
          "[INFO] FVW: Update States: reevaluation at the same starting time.  This will not print on subsequent "
          "occurences.");
      m.InfoReeval() = false;
    }
    rollback();  // Cancel wake emission done in previous call
    m.ComputeWakeInduced() = true;
  }

  // --- Evaluation at t
  ofk_fvwg_cb_CopyInput(u1, nU, loc.ui, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  ofk_fvwg_cb_ExtrapInterp(u1, nUt, utimes, loc.ui, t, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  ofk_fvwg_cb_Wings_Panelling(loc.ui, ph, mh, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  ofk_fvwg_cb_Map_LL_NW(ph, mh, z, x, static_cast<ReKi>(1.0), e2.s(), e2.b());  // needed at t=0 if wing moved
  e2.take();
  if (failed()) return;
  ofk_fvwg_cb_Map_NW_FW(ph, mh, z, x, e2.s(), e2.b());
  e2.take();
  if (failed()) return;

  // Compute UA inputs at t
  if (m.UA_Flag()) {
    CalculateInputsForUA(c, 1, FV::FVW_InputType(loc.ui), p, x, m, e2);
    if (failed()) return;
  }

  // --- Integration between t and t+DTfvw
  if (m.ComputeWakeInduced()) {
    ofk_fvwg_cb_DistributeRequestedWind_NWFW(u1, ph, mh);  // inputs: u(1)%V_wind
    if (bOverCycling) {
      ofk_fvwg_cb_CopyContState(x, m.x1_handle());  // Backup current state at t (status not checked, pin)
      m.t1() = t;
    }
    if (p.IntMethod() == c.idEuler1) {
      ofk_fvwg_cb_Euler1(t, loc.ui, ph, x, xd, z, oh, mh, e2.s(), e2.b());
      e2.take();
      if (failed()) return;
    } else if (p.IntMethod() == c.idRK4) {
      ofk_fvwg_cb_RK4(t, u1, nU, utimes, nUt, ph, x, xd, z, oh, mh, e2.s(), e2.b());
      e2.take();
      if (failed()) return;
    } else {  // dead: IntMethod is checked at input (FVW_IO.f90:191)
      Err bad(static_cast<std::size_t>(c.ErrMsgLen));
      bad.stat = c.ErrID_Fatal;
      bad.msg = "Invalid time integration method:" + std::to_string(p.IntMethod());
      e.set(bad, "FVW_UpdateState", c.ErrID_None);
    }
    // We extend the wake length, i.e. we emit a new panel of vorticity at the TE
    prepare();
    // --- t+DTfvw: propagation/creation of new layer of panels
    ofk_fvwg_cb_PropagateWake(ph, mh, z, x, e2.s(), e2.b());
    e2.take();
    if (failed()) return;
    if (bOverCycling) {
      ofk_fvwg_cb_PropagateWake(ph, mh, z, m.x1_handle(), e2.s(), e2.b());
      e2.take();
      if (failed()) return;
      ofk_fvwg_cb_CopyContState(x, m.x2_handle());  // Backup current state at t+DTfvw
      m.t2() = t + DTfvw;
    }
  }

  // --- Integration between t and t+DTaero if DTaero/=DTfvw: linear interpolation of states (G11)
  if (bOverCycling) {
    ofk_fvwg_cb_ContStates_Interp(t + DTaero, ph, x, mh, e2.s(), e2.b());
    e2.take();
    if (failed()) return;
  }

  // Inputs at t+DTaero (Wings Panelling updates CP, and VstW(iW)%r_LL)
  ofk_fvwg_cb_ExtrapInterp(u1, nUt, utimes, loc.ui, t + DTaero, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  ofk_fvwg_cb_Wings_Panelling(loc.ui, ph, mh, e2.s(), e2.b());
  e2.take();
  if (failed()) return;

  // Updating positions of first NW and FW panels (G10: DbKi quotient, rounded once to ReKi)
  o.ShedScale() = static_cast<ReKi>(((t + DTaero) - m.OldWakeTime()) / DTfvw);
  ofk_fvwg_cb_Map_LL_NW(ph, mh, z, x, o.ShedScale(), e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  ofk_fvwg_cb_Map_NW_FW(ph, mh, z, x, e2.s(), e2.b());
  e2.take();
  if (failed()) return;

  // --- Solve for quasi steady circulation at t+p%DTaero (G13: z_guess%W(:)%Gamma_LL = z%W(:)%Gamma_LL)
  ofk_fvwg_cb_zguess_fill(ph, z, loc.zg);
  ofk_fvwg_cb_CalcConstrStateResidual(t + DTaero, loc.ui, ph, x, xd, loc.zg, oh, mh, z, AF1, nAF, 2, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  // Updating circulation of near wake panel (need to be set for UA, Uind on LL)
  ofk_fvwg_cb_Map_LL_NW(ph, mh, z, x, o.ShedScale(), e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  ofk_fvwg_cb_Map_NW_FW(ph, mh, z, x, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  // Compute UA inputs at t+DTaero and integrate UA states between t and t+dtAero
  if (m.UA_Flag()) {
    CalculateInputsForUA(c, 2, FV::FVW_InputType(loc.ui), p, x, m, e2);
    if (failed()) return;
    const double uTimes[2] = {t, t + DTaero};
    UA_UpdateState_Wrapper(c, AF1, nAF, t, n, uTimes, p, x, xd, oh, mh, e2);
    if (failed()) return;
    // Compute unsteady Gamma based on UA Cl
    if (p.DStallOnWake() && p.CircSolvMethod() != c.idCircPrescribed) {
      UA_SetGammaDyn(c, t, p, x, xd, oh, m, AF1, nAF, FV::FVW_ConstraintStateType(z), e);  // routine's own pair (G4)
      ofk_fvwg_cb_Map_LL_NW(ph, mh, z, x, o.ShedScale(), e2.s(), e2.b());
      e2.take();
      if (failed()) return;
      ofk_fvwg_cb_Map_NW_FW(ph, mh, z, x, e2.s(), e2.b());
      e2.take();
      if (failed()) return;
    }
  }

  // --- Fake handling of ground effect: the pin passes the routine's own ErrStat/ErrMsg, which are reset (G3)
  {
    std::vector<char> buf(static_cast<std::size_t>(c.ErrMsgLen));
    int s = c.ErrID_None;
    ofk_fvwg_cb_FakeGroundEffect(ph, x, mh, &s, buf.data());
    e.stat = s;
    e.msg = rtrim(buf.data(), std::min(buf.size(), e.cap));
  }

  // set the wind points required for t+p%DTaero timestep
  ofk_fvwg_cb_SetRequestedWindPoints(ph, x, mh);

  if (m.FirstCall()) m.FirstCall() = false;
  // CleanUp: ~Locals
}

void put(const Err& e, int* errStat, char* errMsg, int lmsg) {
  *errStat = e.stat;
  const std::size_t L = static_cast<std::size_t>(lmsg);
  const std::size_t n = std::min(e.msg.size(), L);
  std::memcpy(errMsg, e.msg.data(), n);
  std::memset(errMsg + n, ' ', L - n);
}

Consts consts() {
  Consts c{};
  ofk_fvwg_cb_consts(&c);
  return c;
}

}  // namespace

extern "C" {

// OFK_FVWG=fortran selects the pin's Fortran glue. Read on every call: no state.
int ofk_fvwg_enabled(void) {
  const char* v = std::getenv("OFK_FVWG");
  return (v && std::strcmp(v, "fortran") == 0) ? 0 : 1;
}

void ofk_fvwg_UpdateStates(double t, int n, void* u1, int nU, const double* utimes, int nUt, void* p, void* x, void* xd,
                           void* z, void* o, void* AF1, int nAF, void* m, int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  UpdateStates(c, t, n, u1, nU, utimes, nUt, FV::FVW_ParameterType(p), x, xd, z, FV::FVW_OtherStateType(o), AF1, nAF,
               FV::FVW_MiscVarType(m), e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_fvwg_CalcConstrStateResidual(double t, void* u, void* p, void* x, void* /*xd*/, void* zg, void* o, void* m,
                                      void* zout, void* AF1, int nAF, int iLabel, int* errStat, char* errMsg,
                                      int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  CalcConstrStateResidual(c, t, u, FV::FVW_ParameterType(p), x, zg, FV::FVW_OtherStateType(o), FV::FVW_MiscVarType(m),
                          zout, AF1, nAF, iLabel, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_fvwg_CalcOutput(double t, void* u, void* p, void* x, void* /*xd*/, void* z, void* /*o*/, void* y, void* m,
                         int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  CalcOutput(c, t, u, FV::FVW_ParameterType(p), x, z, FV::FVW_OutputType(y), FV::FVW_MiscVarType(m), e);
  put(e, errStat, errMsg, lmsg);
}

}  // extern "C"

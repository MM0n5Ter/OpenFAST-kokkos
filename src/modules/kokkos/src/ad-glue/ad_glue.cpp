// Unit ad-glue: the per-step glue of AeroDyn.f90 in plain C++, on the generated type views
// (notes/types-views.md, tests/ad-glue/unit.md). No Kokkos, no arithmetic of its own except the
// WriteOutput copy loops: this file is the control flow of
//
//   AD_CalcOutput, RotCalcOutput, RotWriteOutputs, SetInputs,
//   AD_CalcConstrStateResidual, RotCalcConstrStateResidual, RotCalcContStateDeriv
//
// (pin AeroDyn.f90:2329-2614, 3201-3354). Fortran owns every object. The overlay AeroDyn.f90
// passes addresses (ofk_handle); the routines here read and write fields through the views and
// call the Fortran routines that are not glue through bind(C) thunks (ofk_adg_cb_*, in
// ad-glue/ofk_ad_glue_thunks.inc, compiled inside module AeroDyn).
//
// Error handling is NWTC's SetErrStat, reproduced on std::string with the Fortran lengths
// (common/ofk_errstat.hpp; checked against the Fortran routine by tests/ad-glue/errstat_test).
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "ad-glue/ad_glue.hpp"
#include "common/ofk_errstat.hpp"
#include "types/AeroDyn_Views.hpp"

namespace {

using namespace ofk::types;
using ofk::Err;
using ofk::rtrim;
namespace AD = ofk::types::AeroDyn;

// Fortran parameters and module variables the glue tests against (ofk_adg_cb_consts).
struct Consts {
  std::int32_t ErrID_None, AbortErrLev, ErrMsgLen;
  std::int32_t WakeMod_FVW, TwrAero_none, GSAero_none, MHK_None;
};

extern "C" {
void ofk_adg_cb_consts(Consts* c);
// Every thunk: handles by value, then errStat and a blank-padded message of ErrMsgLen characters
// (written only when errStat /= ErrID_None).
int ofk_adg_cb_adw_wake_sliceable(void* p);
void ofk_adg_cb_AD_CalcWind(double t, void* u, void* FlowField, void* p, void* m, void* o, void* Inflow, int skipWake,
                            int* errStat, char* errMsg);
void ofk_adg_cb_adw_wake_read(double t, void* p, void* m, void* o, void* Inflow, int* errStat, char* errMsg);
void ofk_adg_cb_SetInputsForFVW(void* p, void* u, int tIndx, void* m, int lendVwind, int* errStat, char* errMsg);
void ofk_adg_cb_adw_vwind_co(double t, void* p, void* u, void* m, int* errStat, char* errMsg);
void ofk_adg_cb_adw_dump_co(double t, void* p, void* m);
void ofk_adg_cb_FVW_CalcOutput(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                               int* errStat, char* errMsg);
void ofk_adg_cb_SetOutputsFromFVW(double t, void* u, void* p, void* o, void* x, void* xd, void* m, void* y, int* errStat,
                                  char* errMsg);
void ofk_adg_cb_RotCavtCrit(void* u, void* p, void* m, int* errStat, char* errMsg);
void ofk_adg_cb_SetDisturbedInflow(void* p, void* pAD, void* u, void* RotInflow, void* GSInflow, void* m, int* errStat,
                                   char* errMsg);
void ofk_adg_cb_SetSectAvgInflow(double t, void* p, void* pAD, void* u, void* RotInflow, void* m, int* errStat,
                                 char* errMsg);
void ofk_adg_cb_SetInputsForBEMT(void* p, void* pAD, void* u, void* RotInflow, void* m, int indx, int* errStat,
                                 char* errMsg);
void ofk_adg_cb_BEMT_CalcOutput(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* pAD, void* y,
                                void* m, int* errStat, char* errMsg);
void ofk_adg_cb_SetOutputsFromBEMT(void* p, void* u, void* m, void* y);
void ofk_adg_cb_SetInputsForAA(void* p, void* u, void* RotInflow, void* m, int* errStat, char* errMsg);
void ofk_adg_cb_AA_CalcOutput(double t, void* u, void* p, void* xd, void* o, void* y, void* m, int* errStat,
                              char* errMsg);
void ofk_adg_cb_ADTwr_CalcOutput(void* p, void* u, void* RotInflow, void* m, void* y, int* errStat, char* errMsg);
void ofk_adg_cb_ADGS_CalcOutput(void* pGS, void* u, void* GSInflow, void* m, void* y, int* errStat, char* errMsg);
void ofk_adg_cb_RotCalcBuoyantLoads(void* u, void* p, void* m, void* y, int* errStat, char* errMsg);
void ofk_adg_cb_RotCalcNacelleDrag(void* u, void* p, void* m, void* y, void* RotInflow, int* errStat, char* errMsg);
void ofk_adg_cb_RotCalcAddedMassInertiaLoads(void* u, void* p, void* m, void* y, void* RotInflow, int* errStat,
                                             char* errMsg);
void ofk_adg_cb_TFin_CalcOutput(void* p, void* pAD, void* u, void* RotInflow, void* m, void* y, int* errStat,
                                char* errMsg);
void ofk_adg_cb_Calc_WriteOutput(void* p, void* pAD, void* u, void* RotInflow, void* x, void* m, void* mAD, void* y,
                                 void* o, void* xd, int indx, int iRot, int* errStat, char* errMsg);
void ofk_adg_cb_MeshOrientation_Rel2Hub(void* Mesh1, void* HubMotion, const double* x_hat_disk, double* orientation);
void ofk_adg_cb_Calc_WriteAllBldNdOutput(void* p, void* pAD, void* u, void* m, void* mAD, void* x, void* y, void* o,
                                         void* RotInflow, int indx, int iRot, int* errStat, char* errMsg);
void ofk_adg_cb_CopyRotConstraintState(void* src, void* dst, int* errStat, char* errMsg);
void ofk_adg_cb_BEMT_CalcConstrStateResidual(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* m,
                                             void* zres, void* pAD, int* errStat, char* errMsg);
void ofk_adg_cb_BEMT_CalcContStateDeriv(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* m,
                                        void* dxdt, void* pAD, int* errStat, char* errMsg);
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

// CalcWriteOutput = NeedWriteOutput if present, else .true. (-1: not present)
bool calc_write(int needWrite) { return needWrite < 0 ? true : needWrite != 0; }

// ---- SetInputs (pin AeroDyn.f90:3323-3354) ----
void SetInputs(const Consts& c, double t, void* p, const AD::AD_ParameterType& p_AD, void* u, void* RotInflow,
               void* GSInflow, void* m, int indx, Err& e) {
  static const char RoutineName[] = "SetInputs";
  Err2 e2(c);
  e.clear();

  // Disturbed inflow on blade (if tower shadow present, and if general support structure influence present)
  ofk_adg_cb_SetDisturbedInflow(p, p_AD.handle(), u, RotInflow, GSInflow, m, e2.s(), e2.b());
  e2.take();
  e.set(e2, RoutineName, c.ErrID_None);

  if (p_AD.Wake_Mod() != c.WakeMod_FVW) {
    if (p_AD.SectAvg()) {
      ofk_adg_cb_SetSectAvgInflow(t, p, p_AD.handle(), u, RotInflow, m, e2.s(), e2.b());
      e2.take();
      e.set(e2, RoutineName, c.ErrID_None);
    }
    // This needs to extract the inputs from the AD data types (mesh) and massage them for the BEMT module
    ofk_adg_cb_SetInputsForBEMT(p, p_AD.handle(), u, RotInflow, m, indx, e2.s(), e2.b());
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
  }
}

// ---- RotWriteOutputs (pin :2524-2614). e is NOT cleared: the pin never initialises ErrStat and ErrMsg here, so they
// keep the caller's values (its ErrStat2/ErrMsg2 of the previous call) and SetErrStat accumulates onto them.
void RotWriteOutputs(const Consts& c, double /*t*/, const AD::RotInputType& u, void* RotInflow,
                     const AD::RotParameterType& p, const AD::AD_ParameterType& p_AD, void* x, void* xd, void* /*z*/,
                     void* OtherState, const AD::RotOutputType& y, const AD::RotMiscVarType& m, void* m_AD, int iRot,
                     Err& e) {
  static const char RoutineName[] = "RotWriteOutputs";
  const int indx = 1;  // m%BEMT_u(1) is at t; m%BEMT_u(2) is t+dt
  Err2 e2(c);

  const int NumOuts = p.NumOuts();
  if (NumOuts > 0) {
    ofk_adg_cb_Calc_WriteOutput(p.handle(), p_AD.handle(), u.handle(), RotInflow, x, m.handle(), m_AD, y.handle(),
                                OtherState, xd, indx, iRot, e2.s(), e2.b());
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);

    // Place the selected output channels into the WriteOutput(:) array with the proper sign:
    const auto WriteOutput = y.WriteOutput();
    const auto AllOuts = m.AllOuts();
    const auto OutParam = p.OutParam();
    for (int i = 1; i <= NumOuts; ++i) {
      const OutParmType op = OutParam(i);
      WriteOutput(i) = static_cast<ReKi>(op.SignM()) * AllOuts(op.Indx());
    }
  }

  int i = NumOuts;
  const auto p_AA = p.AA();
  if (p_AA.NumOuts() > 0) {
    const auto WriteOutput = y.WriteOutput();
    const auto numOutsAll = p_AA.NumOutsAll();
    const auto AA_y = m.AA_y();
    const Arr<ReKi, 1> src[4] = {AA_y.WriteOutput(), AA_y.WriteOutputForPE(), AA_y.WriteOutputSep(),
                                 AA_y.WriteOutputNodes()};
    for (int s = 0; s < 4; ++s)
      for (int j = 1; j <= numOutsAll(s + 1); ++j) {
        i = i + 1;
        WriteOutput(i) = src[s](j);
      }
  }

  if (p.BldNd_TotNumOuts() > 0) {
    const auto WriteOutput = y.WriteOutput();
    for (int k = i + 1; k <= WriteOutput.ubound(0); ++k) WriteOutput(k) = 0;  // y%WriteOutput(i + 1:) = 0.0_ReKi

    // Now we need to populate the blade node outputs here
    const int NumBlades = p.NumBlades();
    if (NumBlades > 0) {
      // For all methods (BEM/FVW), computes R_li: from inertial system to local-polar system
      const MeshType HubMotion = u.HubMotion();
      const auto HubO = HubMotion.Orientation();
      const double x_hat_disk[3] = {HubO(1, 1, 1), HubO(1, 2, 1), HubO(1, 3, 1)};  // Orientation(1,:,1)
      const auto BladeMotion = u.BladeMotion();
      const auto R_li = m.R_li();
      for (int k = 1; k <= NumBlades; ++k)
        ofk_adg_cb_MeshOrientation_Rel2Hub(BladeMotion.handle(k), HubMotion.handle(), x_hat_disk,
                                           &R_li(R_li.lbound(0), R_li.lbound(1), R_li.lbound(2), k));
      // Call after normal writeoutput.  Will just postpend data on here.
      ofk_adg_cb_Calc_WriteAllBldNdOutput(p.handle(), p_AD.handle(), u.handle(), m.handle(), m_AD, x, y.handle(),
                                          OtherState, RotInflow, indx, iRot, e2.s(), e2.b());
      e2.take();
      e.set(e2, RoutineName, c.ErrID_None);
    }
  }
}

// ---- RotCalcOutput (pin :2409-2522) ----
void RotCalcOutput(const Consts& c, double t, const AD::RotInputType& u, void* RotInflow, void* GSInflow,
                   const AD::RotParameterType& p, const AD::AD_ParameterType& p_AD, const AD::RotContinuousStateType& x,
                   const AD::RotDiscreteStateType& xd, const AD::RotConstraintStateType& z,
                   const AD::RotOtherStateType& OtherState, const AD::RotOutputType& y, const AD::RotMiscVarType& m,
                   void* m_AD, int iRot, int needWrite, Err& e) {
  static const char RoutineName[] = "RotCalcOutput";
  const int indx = 1;  // m%BEMT_u(1) is at t; m%BEMT_u(2) is t+dt
  Err2 e2(c);
  e.clear();
  const bool CalcWriteOutput = calc_write(needWrite);
  auto fold = [&] {
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
  };

  SetInputs(c, t, p.handle(), p_AD, u.handle(), RotInflow, GSInflow, m.handle(), indx, e2);
  e.set(e2, RoutineName, c.ErrID_None);

  if (p_AD.Wake_Mod() != c.WakeMod_FVW) {
    // Call the BEMT module CalcOutput.  Notice that the BEMT outputs are purposely attached to AeroDyn's MiscVar
    // structure to avoid issues with the coupling code
    ofk_adg_cb_BEMT_CalcOutput(t, m.BEMT_u().handle(indx), p.BEMT_handle(), x.BEMT_handle(), xd.BEMT_handle(),
                               z.BEMT_handle(), OtherState.BEMT_handle(), p_AD.handle(), m.BEMT_y_handle(),
                               m.BEMT_handle(), e2.s(), e2.b());
    fold();

    ofk_adg_cb_SetOutputsFromBEMT(p.handle(), u.handle(), m.handle(), y.handle());

    if (p.CompAA()) {
      // We need the outputs from BEMT as inputs to AeroAcoustics module
      ofk_adg_cb_SetInputsForAA(p.handle(), u.handle(), RotInflow, m.handle(), e2.s(), e2.b());
      fold();
      ofk_adg_cb_AA_CalcOutput(t, m.AA_u_handle(), p.AA_handle(), xd.AA_handle(), OtherState.AA_handle(),
                               m.AA_y_handle(), m.AA_handle(), e2.s(), e2.b());
      fold();
    }
  }

  if (p.TwrAero() != c.TwrAero_none) {
    ofk_adg_cb_ADTwr_CalcOutput(p.handle(), u.handle(), RotInflow, m.handle(), y.handle(), e2.s(), e2.b());
    fold();
  }

  if (p.GSAero() != c.GSAero_none) {
    ofk_adg_cb_ADGS_CalcOutput(p_AD.GS_handle(), u.handle(), GSInflow, m.handle(), y.handle(), e2.s(), e2.b());
    fold();
  }

  // initialize nacelle mesh loads
  {
    const MeshType NacelleLoad = y.NacelleLoad();
    const auto Force = NacelleLoad.Force();
    const auto Moment = NacelleLoad.Moment();
    std::fill_n(Force.data(), Force.has_data() ? Force.size() : 0, ReKi(0));
    std::fill_n(Moment.data(), Moment.has_data() ? Moment.size() : 0, ReKi(0));
  }

  // Calculate buoyant loads
  if (p.MHK() != c.MHK_None) {
    ofk_adg_cb_RotCalcBuoyantLoads(u.handle(), p.handle(), m.handle(), y.handle(), e2.s(), e2.b());
    fold();
  }

  // Calculate nacelle drag loads
  if (p.NacelleDrag()) {
    ofk_adg_cb_RotCalcNacelleDrag(u.handle(), p.handle(), m.handle(), y.handle(), RotInflow, e2.s(), e2.b());
    fold();
  }

  // Calculate added mass and fluid inertia loads
  if (p.MHK() != c.MHK_None) {
    ofk_adg_cb_RotCalcAddedMassInertiaLoads(u.handle(), p.handle(), m.handle(), y.handle(), RotInflow, e2.s(), e2.b());
    fold();
  }

  // --- Tail Fin
  if (p.TFinAero()) {
    ofk_adg_cb_TFin_CalcOutput(p.handle(), p_AD.handle(), u.handle(), RotInflow, m.handle(), y.handle(), e2.s(),
                               e2.b());
    fold();
  }

  // get values to output to file:
  if (CalcWriteOutput) {
    // e2 keeps the status and message of the last call above (see RotWriteOutputs).
    RotWriteOutputs(c, t, u, RotInflow, p, p_AD, x.handle(), xd.handle(), z.handle(), OtherState.handle(), y, m, m_AD,
                    iRot, e2);
    e.set(e2, RoutineName, c.ErrID_None);
  }
}

// ---- AD_CalcOutput (pin :2329-2407; the wake-wind slices are units ad-wind and wake-wind) ----
void AD_CalcOutput(const Consts& c, double t, void* uh, void* ph, void* xh, void* xdh, void* zh, void* oh, void* yh,
                   void* mh, int needWrite, Err& e) {
  static const char RoutineName[] = "AD_CalcOutput";
  Err2 e2(c);
  e.clear();
  const bool CalcWriteOutput = calc_write(needWrite);
  auto Failed = [&] {
    e.set(e2, RoutineName, c.ErrID_None);
    return e.stat >= c.AbortErrLev;
  };

  const AD::AD_ParameterType p(ph);
  const AD::AD_MiscVarType m(mh);
  void* const Inflow1 = m.Inflow().handle(1);
  void* const FlowField = p.FlowField().handle();

  // Calculate wind based on current positions
  bool ofkWS = ofk_adg_adw_enabled() != 0;
  if (ofkWS) ofkWS = ofk_adg_cb_adw_wake_sliceable(ph) != 0;
  if (ofkWS) {
    // unit 5 S1 second item (a): the wake wind of this call reaches only m%FVW_u(1)%V_wind, which FVW reads only on
    // the grids; rotor and GS wind as the pin.
    ofk_adg_cb_AD_CalcWind(t, uh, FlowField, ph, mh, oh, Inflow1, 1, e2.s(), e2.b());
    e2.take();
    if (Failed()) return;
    ofk_adg_cb_adw_wake_read(t, ph, mh, oh, Inflow1, e2.s(), e2.b());
    e2.take();
    if (Failed()) return;
  } else {
    ofk_adg_cb_AD_CalcWind(t, uh, FlowField, ph, mh, oh, Inflow1, 0, e2.s(), e2.b());
    e2.take();
    if (Failed()) return;
  }

  const AD::AD_InputType u(uh);
  const AD::AD_ContinuousStateType x(xh);
  const AD::AD_DiscreteStateType xd(xdh);
  const AD::AD_ConstraintStateType z(zh);
  const AD::AD_OtherStateType OtherState(oh);
  const AD::AD_OutputType y(yh);
  const AD::AD_InflowType Inflow(Inflow1);
  const auto p_rotors = p.rotors();
  const auto u_rotors = u.rotors();
  const auto x_rotors = x.rotors();
  const auto xd_rotors = xd.rotors();
  const auto z_rotors = z.rotors();
  const auto o_rotors = OtherState.rotors();
  const auto y_rotors = y.rotors();
  const auto m_rotors = m.rotors();
  const auto RotInflow = Inflow.RotInflow();
  void* const GSInflow = Inflow.GSInflow_handle();
  const int nRotors = p_rotors.allocated() ? p_rotors.extent(0) : 0;  // size(p%rotors)

  // The views of one rotor, built once per call and used by both loops below.
  struct Rot {
    AD::RotInputType u;
    AD::RotParameterType p;
    AD::RotContinuousStateType x;
    AD::RotDiscreteStateType xd;
    AD::RotConstraintStateType z;
    AD::RotOtherStateType o;
    AD::RotOutputType y;
    AD::RotMiscVarType m;
    void* RotInflow;
  };
  std::vector<Rot> rot;
  rot.reserve(nRotors);

  // SetInputs, Calc BEM Outputs and Twr Outputs
  for (int iR = 1; iR <= nRotors; ++iR) {
    rot.push_back(Rot{u_rotors(iR), p_rotors(iR), x_rotors(iR), xd_rotors(iR), z_rotors(iR), o_rotors(iR), y_rotors(iR),
                      m_rotors(iR), RotInflow.handle(iR)});
    const Rot& r = rot.back();
    RotCalcOutput(c, t, r.u, r.RotInflow, GSInflow, r.p, p, r.x, r.xd, r.z, r.o, r.y, r.m, mh, iR, 0, e2);
    if (Failed()) return;
  }

  if (p.Wake_Mod() == c.WakeMod_FVW) {
    // This needs to extract the inputs from the AD data types (mesh) and copy pieces for the FVW module
    if (ofkWS) {
      // (a): V_wind is lent out, so SetInputsForFVW skips its copy + tower block and runs the rest as the pin; then
      // copy + tower on the read grids only.
      ofk_adg_cb_SetInputsForFVW(ph, uh, 1, mh, 1, e2.s(), e2.b());
      e2.take();
      if (Failed()) return;
      ofk_adg_cb_adw_vwind_co(t, ph, uh, mh, e2.s(), e2.b());
      e2.take();
      if (Failed()) return;
    } else {
      ofk_adg_cb_SetInputsForFVW(ph, uh, 1, mh, 0, e2.s(), e2.b());
      e2.take();
      if (Failed()) return;
    }
    ofk_adg_cb_adw_dump_co(t, ph, mh);  // unit 5 S1 L0 only (OFK_ADW_DUMP)

    // Calculate Outputs at time t
    ofk_adg_cb_FVW_CalcOutput(t, m.FVW_u().handle(1), p.FVW_handle(), x.FVW_handle(), xd.FVW_handle(), z.FVW_handle(),
                              OtherState.FVW_handle(), m.FVW_y_handle(), m.FVW_handle(), e2.s(), e2.b());
    e2.take();
    if (Failed()) return;

    ofk_adg_cb_SetOutputsFromFVW(t, uh, ph, oh, xh, xdh, mh, yh, e2.s(), e2.b());
    e2.take();
    if (Failed()) return;
  }

  // Cavitation check
  ofk_adg_cb_RotCavtCrit(uh, ph, mh, e2.s(), e2.b());
  e2.take();
  if (Failed()) return;

  // get values to output to file:
  if (CalcWriteOutput) {
    for (int iR = 1; iR <= nRotors; ++iR) {
      const Rot& r = rot[iR - 1];
      // e2 keeps the status and message of the last call above (see RotWriteOutputs).
      RotWriteOutputs(c, t, r.u, r.RotInflow, r.p, p, r.x.handle(), r.xd.handle(), r.z.handle(), r.o.handle(), r.y, r.m,
                      mh, iR, e2);
      if (Failed()) return;
    }
  }
}

// ---- RotCalcConstrStateResidual (pin :3237-3279) ----
void RotCalcConstrStateResidual(const Consts& c, double Time, void* u, void* RotInflow, void* GSInflow,
                                const AD::RotParameterType& p, const AD::AD_ParameterType& p_AD,
                                const AD::RotContinuousStateType& x, const AD::RotDiscreteStateType& xd,
                                const AD::RotConstraintStateType& z, const AD::RotOtherStateType& OtherState,
                                const AD::RotMiscVarType& m, void* z_residual, Err& e) {
  static const char RoutineName[] = "RotCalcConstrStateResidual";
  const int indx = 1;  // m%BEMT_u(1) is at t; m%BEMT_u(2) is t+dt
  Err2 e2(c);
  e.clear();

  // BEMT_CalcConstrStateResidual expects memory to be allocated, so let's make sure it is
  if (!AD::RotConstraintStateType(z_residual).BEMT().phi().allocated()) {
    ofk_adg_cb_CopyRotConstraintState(z.handle(), z_residual, e2.s(), e2.b());
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
  }

  SetInputs(c, Time, p.handle(), p_AD, u, RotInflow, GSInflow, m.handle(), indx, e2);
  e.set(e2, RoutineName, c.ErrID_None);

  // The copy above may have allocated z_residual: take its BEMT part now.
  ofk_adg_cb_BEMT_CalcConstrStateResidual(Time, m.BEMT_u().handle(indx), p.BEMT_handle(), x.BEMT_handle(),
                                          xd.BEMT_handle(), z.BEMT_handle(), OtherState.BEMT_handle(), m.BEMT_handle(),
                                          AD::RotConstraintStateType(z_residual).BEMT_handle(), p_AD.handle(), e2.s(),
                                          e2.b());
  e2.take();
  e.set(e2, RoutineName, c.ErrID_None);
}

// ---- AD_CalcConstrStateResidual (pin :3201-3234) ----
void AD_CalcConstrStateResidual(const Consts& c, double Time, void* uh, void* ph, void* xh, void* xdh, void* zh,
                                void* oh, void* mh, void* zresh, Err& e) {
  static const char RoutineName[] = "AD_CalcConstrStateResidual";
  Err2 e2(c);
  e.clear();

  const AD::AD_ParameterType p(ph);
  const AD::AD_MiscVarType m(mh);
  const AD::AD_InflowType Inflow(m.Inflow().handle(1));
  const auto RotInflow = Inflow.RotInflow();
  void* const GSInflow = Inflow.GSInflow_handle();
  const auto p_rotors = p.rotors();
  const auto u_rotors = AD::AD_InputType(uh).rotors();
  const auto x_rotors = AD::AD_ContinuousStateType(xh).rotors();
  const auto xd_rotors = AD::AD_DiscreteStateType(xdh).rotors();
  const auto z_rotors = AD::AD_ConstraintStateType(zh).rotors();
  const auto o_rotors = AD::AD_OtherStateType(oh).rotors();
  const auto m_rotors = m.rotors();
  const auto zres_rotors = AD::AD_ConstraintStateType(zresh).rotors();
  const int nRotors = p_rotors.allocated() ? p_rotors.extent(0) : 0;

  for (int iR = 1; iR <= nRotors; ++iR) {
    RotCalcConstrStateResidual(c, Time, u_rotors.handle(iR), RotInflow.handle(iR), GSInflow, p_rotors(iR), p,
                               x_rotors(iR), xd_rotors(iR), z_rotors(iR), o_rotors(iR), m_rotors(iR),
                               zres_rotors.handle(iR), e2);
    e.set(e2, RoutineName, c.ErrID_None);
  }
}

// ---- RotCalcContStateDeriv (pin :3282-3319) ----
void RotCalcContStateDeriv(const Consts& c, double t, void* u, void* RotInflow, void* GSInflow,
                           const AD::RotParameterType& p, const AD::AD_ParameterType& p_AD,
                           const AD::RotContinuousStateType& x, const AD::RotDiscreteStateType& xd,
                           const AD::RotConstraintStateType& z, const AD::RotOtherStateType& OtherState,
                           const AD::RotMiscVarType& m, const AD::RotContinuousStateType& dxdt, Err& e) {
  static const char RoutineName[] = "RotCalcContStateDeriv";
  const int InputIndex = 1;
  Err2 e2(c);
  e.clear();

  SetInputs(c, t, p.handle(), p_AD, u, RotInflow, GSInflow, m.handle(), InputIndex, e2);
  e.set(e2, RoutineName, c.ErrID_None);

  ofk_adg_cb_BEMT_CalcContStateDeriv(t, m.BEMT_u().handle(InputIndex), p.BEMT_handle(), x.BEMT_handle(),
                                     xd.BEMT_handle(), z.BEMT_handle(), OtherState.BEMT_handle(), m.BEMT_handle(),
                                     dxdt.BEMT_handle(), p_AD.handle(), e2.s(), e2.b());
  e2.take();
  e.set(e2, RoutineName, c.ErrID_None);
}

Consts consts() {
  Consts c;
  ofk_adg_cb_consts(&c);
  return c;
}

// Fortran `ErrStat`, `ErrMsg` (character(*), length lmsg) from e.
void put(const Err& e, int* errStat, char* errMsg, int lmsg) {
  *errStat = e.stat;
  const std::size_t L = static_cast<std::size_t>(lmsg);
  const std::size_t n = std::min(e.msg.size(), L);
  std::memcpy(errMsg, e.msg.data(), n);
  std::memset(errMsg + n, ' ', L - n);
}

int env_enabled(const char* name) {
  const char* v = std::getenv(name);
  return (v && std::strcmp(v, "fortran") == 0) ? 0 : 1;
}

}  // namespace

extern "C" {

// OFK_ADG=fortran selects the pin's Fortran glue. Read on every call: no state.
int ofk_adg_enabled(void) { return env_enabled("OFK_ADG"); }
// AeroDyn.f90 ofk_adw_enabled(), unit ad-wind.
int ofk_adg_adw_enabled(void) { return env_enabled("OFK_ADW"); }

void ofk_adg_AD_CalcOutput(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                           int needWrite, int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  AD_CalcOutput(c, t, u, p, x, xd, z, o, y, m, needWrite, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adg_RotCalcOutput(double t, void* u, void* RotInflow, void* GSInflow, void* p, void* pAD, void* x, void* xd,
                           void* z, void* o, void* y, void* m, void* mAD, int iRot, int needWrite, int* errStat,
                           char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  RotCalcOutput(c, t, AD::RotInputType(u), RotInflow, GSInflow, AD::RotParameterType(p), AD::AD_ParameterType(pAD),
                AD::RotContinuousStateType(x), AD::RotDiscreteStateType(xd), AD::RotConstraintStateType(z),
                AD::RotOtherStateType(o), AD::RotOutputType(y), AD::RotMiscVarType(m), mAD, iRot, needWrite, e);
  put(e, errStat, errMsg, lmsg);
}

// errStat and errMsg are read too: the pin's RotWriteOutputs does not initialise them.
void ofk_adg_RotWriteOutputs(double t, void* u, void* RotInflow, void* p, void* pAD, void* x, void* xd, void* z,
                             void* o, void* y, void* m, void* mAD, int iRot, int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  e.stat = *errStat;
  if (e.stat != c.ErrID_None) e.msg = rtrim(errMsg, static_cast<std::size_t>(lmsg));
  RotWriteOutputs(c, t, AD::RotInputType(u), RotInflow, AD::RotParameterType(p), AD::AD_ParameterType(pAD), x, xd, z, o,
                  AD::RotOutputType(y), AD::RotMiscVarType(m), mAD, iRot, e);
  if (e.stat != *errStat || e.stat != c.ErrID_None) put(e, errStat, errMsg, lmsg);
}

void ofk_adg_SetInputs(double t, void* p, void* pAD, void* u, void* RotInflow, void* GSInflow, void* m, int indx,
                       int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  SetInputs(c, t, p, AD::AD_ParameterType(pAD), u, RotInflow, GSInflow, m, indx, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adg_AD_CalcConstrStateResidual(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* m,
                                        void* zres, int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  AD_CalcConstrStateResidual(c, t, u, p, x, xd, z, o, m, zres, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adg_RotCalcConstrStateResidual(double t, void* u, void* RotInflow, void* GSInflow, void* p, void* pAD,
                                        void* x, void* xd, void* z, void* o, void* m, void* zres, int* errStat,
                                        char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  RotCalcConstrStateResidual(c, t, u, RotInflow, GSInflow, AD::RotParameterType(p), AD::AD_ParameterType(pAD),
                             AD::RotContinuousStateType(x), AD::RotDiscreteStateType(xd),
                             AD::RotConstraintStateType(z), AD::RotOtherStateType(o), AD::RotMiscVarType(m), zres, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adg_RotCalcContStateDeriv(double t, void* u, void* RotInflow, void* GSInflow, void* p, void* pAD, void* x,
                                   void* xd, void* z, void* o, void* m, void* dxdt, int* errStat, char* errMsg,
                                   int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  RotCalcContStateDeriv(c, t, u, RotInflow, GSInflow, AD::RotParameterType(p), AD::AD_ParameterType(pAD),
                        AD::RotContinuousStateType(x), AD::RotDiscreteStateType(xd), AD::RotConstraintStateType(z),
                        AD::RotOtherStateType(o), AD::RotMiscVarType(m), AD::RotContinuousStateType(dxdt), e);
  put(e, errStat, errMsg, lmsg);
}

}  // extern "C"

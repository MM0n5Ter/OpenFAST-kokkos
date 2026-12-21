// Unit adi-driver S1: AeroDyn_Inflow.f90 in plain C++, on the generated type views (notes/types-views.md,
// notes/adi-driver-placement.md, tests/adi-driver/unit.md). No Kokkos. This file is the control flow of
//
//   ADI_Init, ADI_ReInit, ADI_End, ADI_UpdateStates, ADI_CalcOutput, Init_MeshMap_For_ADI, Set_Inputs_For_ADI
//
// (pin AeroDyn_Inflow.f90:35-351, 495-679), plus the WriteOutput/HHVel copies and the tower re-alignment arithmetic
// of Init_MeshMap_For_ADI. Fortran owns every object. The overlay AeroDyn_Inflow.f90 passes addresses (ofk_handle);
// the routines here read and write fields through the views and reach AeroDyn, InflowWind, the mesh library and the
// registry routines through bind(C) thunks (ofk_adi_cb_*, adi-driver/ofk_adi_thunks.inc, compiled inside module
// AeroDyn_Inflow). ADI_InitInflowWind and concatOutputHeaders stay Fortran (placement note §0, Q1, Q2).
//
// Error handling is NWTC's SetErrStat on std::string with the Fortran lengths (common/ofk_errstat.hpp).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "adi-driver/adi.hpp"
#include "common/ofk_errstat.hpp"
#include "types/AeroDyn_Inflow_Views.hpp"
#include "types/AeroDyn_Views.hpp"

namespace {

using namespace ofk::types;
using ofk::Err;
using ofk::rtrim;
namespace AD = ofk::types::AeroDyn;
namespace ADI = ofk::types::AeroDyn_Inflow;

// Fortran parameters the routines test against (ofk_adi_cb_consts).
struct Consts {
  std::int32_t ErrID_None, ErrID_Fatal, AbortErrLev, ErrMsgLen, MHK_FixedBottom, MHK_Floating;
  ReKi tenPct, myNaN;  // the literal 0.1 of :571 as ReKi, and the module parameter myNaN = -99.9_ReKi
};

extern "C" {
struct FConsts {
  std::int32_t ErrID_None, ErrID_Fatal, AbortErrLev, ErrMsgLen, MHK_FixedBottom, MHK_Floating;
};
void ofk_adi_cb_consts(FConsts* c, ReKi* tenPct, ReKi* myNaN);
// Thunks with (errStat, errMsg): a buffer of ErrMsgLen characters, written only when errStat /= ErrID_None.
void ofk_adi_cb_NWTC_Init(void);
void ofk_adi_cb_DispNVD(void);
void ofk_adi_cb_InitOut_clear(void* InitOut);
void* ofk_adi_cb_new_InitOut_IW(void);
void ofk_adi_cb_free_InitOut_IW(void* h);
void* ofk_adi_cb_new_InitOut_AD(void);
void ofk_adi_cb_free_InitOut_AD(void* h);
void ofk_adi_cb_InitInflowWind(void* InitInp, void* u, void* o, void* m, double* dt, void* InitOut_IW, int* errStat,
                               char* errMsg);
void ofk_adi_cb_concat_IW(void* InitOut, void* InitOut_IW, int* errStat, char* errMsg);
void ofk_adi_cb_concat_AD(void* InitOut, void* InitOut_AD, int* errStat, char* errMsg);
void ofk_adi_cb_link_FlowField(void* InitInp, void* InitOut_IW, int fromInitInp);
void ofk_adi_cb_AD_Init(void* InitInp, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                        double* dt, void* InitOut_AD, int* errStat, char* errMsg);
void ofk_adi_cb_copy_Ver(void* InitOut, void* InitOut_AD);
int ofk_adi_cb_IW_NumOuts(void* m);
ReKi* ofk_adi_cb_IW_WriteOutput(void* m, int* n);
void ofk_adi_cb_AllocAry_WriteOutput(void* y, int n, int* errStat, char* errMsg);
void ofk_adi_cb_AllocAry_IW_WriteOutput(void* y, void* m, int* errStat, char* errMsg);
void ofk_adi_cb_AllocAry_HHVel(void* y, int n1, int n2, int* errStat, char* errMsg);
void ofk_adi_cb_SetVTKSurface(void* InitOut_AD, void* u, void* m, int* errStat, char* errMsg);
void ofk_adi_cb_Init_cleanup(void* InitInp, void* InitOut_AD, void* InitOut_IW);
void ofk_adi_cb_AD_ReInit(void* p, void* x, void* xd, void* z, void* o, void* m, double* dt, int* errStat,
                          char* errMsg);
// ADI_End: (errStat, errMsg) are the caller's own, in and out, lmsg characters.
void ofk_adi_cb_AD_End(void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m, int* errStat,
                       char* errMsg, int lmsg);
void ofk_adi_cb_InflowWind_End(void* m, int* errStat, char* errMsg, int lmsg);
void ofk_adi_cb_Destroy(int kind, void* h, int* errStat, char* errMsg, int lmsg);
void* ofk_adi_cb_new_uAD(int n, void** elem);
void ofk_adi_cb_free_uAD(void* h);
void ofk_adi_cb_AD_CopyInput(void* uADI, void* uAD, int* errStat, char* errMsg);
void ofk_adi_cb_AD_UpdateStates(double t, int n, void* c, const double* utimes, int nt, void* p, void* x, void* xd,
                                void* z, void* o, void* m, int* errStat, char* errMsg);
void ofk_adi_cb_AD_DestroyInput(void* uAD, int* errStat, char* errMsg);
void ofk_adi_cb_InflowWind_CalcOutput(double t, void* m, int* errStat, char* errMsg);
void ofk_adi_cb_AD_CalcOutput(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                              int* errStat, char* errMsg);
void ofk_adi_cb_MeshMapCreate(void* src, void* dst, void* map, int* errStat, char* errMsg);
void ofk_adi_cb_alloc_maps(void* rotfed, int which);
void ofk_adi_cb_stop(int where);
ReKi ofk_adi_cb_TwoNorm(const ReKi* v);
void ofk_adi_cb_Num2LStr(ReKi x, int i, int isInt, char* buf, int* n);
void ofk_adi_cb_Eye(double* orientation, int* errStat, char* errMsg);
void ofk_adi_cb_CreateInputPointMesh(void* mesh, const ReKi* pos, const double* orientation, int* errStat,
                                     char* errMsg);
void ofk_adi_cb_Transfer(int line2, void* src, void* dst, void* map, int* errStat, char* errMsg);
}

Consts consts() {
  FConsts f;
  Consts c;
  ofk_adi_cb_consts(&f, &c.tenPct, &c.myNaN);
  c.ErrID_None = f.ErrID_None;
  c.ErrID_Fatal = f.ErrID_Fatal;
  c.AbortErrLev = f.AbortErrLev;
  c.ErrMsgLen = f.ErrMsgLen;
  c.MHK_FixedBottom = f.MHK_FixedBottom;
  c.MHK_Floating = f.MHK_Floating;
  return c;
}

// The errStat2/errMsg2 pair of one routine (character(ErrMsgLen)), and the buffer a thunk writes its message to.
struct Err2 : Err {
  std::vector<char> buf;
  const Consts& c;
  explicit Err2(const Consts& c_) : Err(static_cast<std::size_t>(c_.ErrMsgLen)), buf(c_.ErrMsgLen, ' '), c(c_) {}
  int* s() { return &stat; }
  char* b() { return buf.data(); }
  // After a thunk: the message is defined only when the status is not ErrID_None.
  void take() {
    if (stat != c.ErrID_None) msg = rtrim(buf.data(), buf.size());
  }
  // ErrStat2 = <stat>; ErrMsg2 = '<text>' in the routine itself
  void assign(std::int32_t st, const std::string& text) {
    stat = st;
    msg = text.substr(0, cap);
    msg = rtrim(msg.data(), msg.size());
  }
};

// errStat/errMsg = (st, text) assigned directly to the routine's own character(*) errMsg (truncated, blank padded).
void assign(Err& e, std::int32_t st, const std::string& text) {
  e.stat = st;
  e.msg = text.substr(0, e.cap);
  e.msg = rtrim(e.msg.data(), e.msg.size());
}

// The caller's (errStat, errMsg), passed through a thunk in and out (ADI_End): lmsg characters, blank padded.
struct Direct {
  std::vector<char> buf;
  explicit Direct(std::size_t n) : buf(n, ' ') {}
  void load(const Err& e) {
    std::fill(buf.begin(), buf.end(), ' ');
    std::memcpy(buf.data(), e.msg.data(), std::min(e.msg.size(), buf.size()));
  }
  void store(Err& e) const { e.msg = rtrim(buf.data(), buf.size()); }
};

std::string num2lstr(ReKi x) {
  char b[64];
  int n = 0;
  ofk_adi_cb_Num2LStr(x, 0, 0, b, &n);
  return std::string(b, static_cast<std::size_t>(n));
}
std::string num2lstr(int i) {
  char b[64];
  int n = 0;
  ofk_adi_cb_Num2LStr(ReKi(0), i, 1, b, &n);
  return std::string(b, static_cast<std::size_t>(n));
}

// ---- ADI_Init (pin :35-144)
void Init(const Consts& c, void* InitInp, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
          double* interval, void* InitOut, Err& e) {
  static const char RoutineName[] = "ADI_Init";
  Err2 e2(c);
  e.clear();

  // Initialize the NWTC Subroutine Library
  ofk_adi_cb_NWTC_Init();
  // Display the module information
  ofk_adi_cb_DispNVD();
  // Clear writeoutputs
  ofk_adi_cb_InitOut_clear(InitOut);

  // Set parameters
  {
    ADI::ADI_ParameterType P(p);
    ADI::ADI_InitInputType II(InitInp);
    P.dt() = *interval;
    P.storeHHVel() = II.storeHHVel();
    P.wrVTK() = II.WrVTK();
    auto IAD = II.AD();
    P.MHK() = IAD.MHK();
    P.WtrDpth() = IAD.WtrDpth();
  }

  // the locals InitOut_IW, InitOut_AD (Fortran objects)
  void* InitOut_IW = ofk_adi_cb_new_InitOut_IW();
  void* InitOut_AD = ofk_adi_cb_new_InitOut_AD();
  auto cleanup = [&] { ofk_adi_cb_Init_cleanup(InitInp, InitOut_AD, InitOut_IW); };
  auto release = [&] {
    ofk_adi_cb_free_InitOut_AD(InitOut_AD);
    ofk_adi_cb_free_InitOut_IW(InitOut_IW);
  };
  // Failed(): SetErrStat(errStat2, errMsg2, errStat, errMsg, 'ADI_Init'); cleanup() if failed
  auto failed = [&] {
    e.set(e2, RoutineName, c.ErrID_None);
    const bool f = e.stat >= c.AbortErrLev;
    if (f) {
      cleanup();
      release();
    }
    return f;
  };

  // --- Initialize Inflow Wind
  ofk_adi_cb_InitInflowWind(InitInp, u, o, m, interval, InitOut_IW, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  // Concatenate AD outputs to IW outputs
  ofk_adi_cb_concat_IW(InitOut, InitOut_IW, e2.s(), e2.b());
  e2.take();
  if (failed()) return;

  // --- Initialize AeroDyn
  // Link InflowWind's FlowField to AeroDyn's FlowField
  switch (ADI::ADI_MiscVarType(m).IW().CompInflow()) {
    case 0:  // steady wind - data stored as a flowfield dataset
      ofk_adi_cb_link_FlowField(InitInp, InitOut_IW, 0);
      break;
    case 1:  // IfW is used directly in ADI
      ofk_adi_cb_link_FlowField(InitInp, InitOut_IW, 0);
      break;
    case 2:  // FlowField pointer is passed in
      ofk_adi_cb_link_FlowField(InitInp, InitOut_IW, 1);
      break;
    default:
      e2.assign(c.ErrID_Fatal, "Invalid value for CompInflow");
      if (failed()) return;
  }

  ofk_adi_cb_AD_Init(InitInp, u, p, x, xd, z, o, y, m, interval, InitOut_AD, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  ofk_adi_cb_copy_Ver(InitOut, InitOut_AD);
  // Add writeoutput units and headers to driver, same for all cases and rotors!
  const int nRotOut = static_cast<int>(AD::AD_InitOutputType(InitOut_AD).rotors().size());
  if (nRotOut >= 1) {
    ofk_adi_cb_concat_AD(InitOut, InitOut_AD, e2.s(), e2.b());
    e2.take();
    if (failed()) return;
  }

  // --- Initialize grouped outputs
  ADI::ADI_ParameterType P(p);
  if (nRotOut >= 1) {
    auto r1 = P.AD().rotors()(1);
    P.NumOuts() = r1.NumOuts() + r1.BldNd_TotNumOuts() + ofk_adi_cb_IW_NumOuts(m);
    ofk_adi_cb_AllocAry_WriteOutput(y, P.NumOuts(), e2.s(), e2.b());
    e2.take();
    if (failed()) return;
  } else {
    P.NumOuts() = ofk_adi_cb_IW_NumOuts(m);
  }

  // --- Initialize outputs
  ofk_adi_cb_AllocAry_IW_WriteOutput(y, m, e2.s(), e2.b());
  e2.take();
  if (failed()) return;
  {
    auto w = ADI::ADI_OutputType(y).IW_WriteOutput();
    for (std::size_t k = 0; k < w.size(); ++k) w.data()[k] = c.myNaN;
  }
  if (P.storeHHVel()) {
    const int nRot = static_cast<int>(ADI::ADI_InitInputType(InitInp).AD().rotors().size());
    ofk_adi_cb_AllocAry_HHVel(y, 3, nRot, e2.s(), e2.b());
    e2.take();
    if (failed()) return;
    auto h = ADI::ADI_OutputType(y).HHVel();
    for (std::size_t k = 0; k < h.size(); ++k) h.data()[k] = c.myNaN;
  } else {
    ofk_adi_cb_AllocAry_HHVel(y, 0, 0, e2.s(), e2.b());
    e2.take();
    if (failed()) return;
  }

  // --- Initialize VTK
  if (P.wrVTK() > 0) {
    ofk_adi_cb_SetVTKSurface(InitOut_AD, u, m, e2.s(), e2.b());
    e2.take();
    if (failed()) return;
  }

  cleanup();
  release();
}

// ---- ADI_ReInit (pin :147-174)
void ReInit(const Consts& c, void* p, void* x, void* xd, void* z, void* o, void* m, double* interval, Err& e) {
  static const char RoutineName[] = "ADI_ReInit";
  Err2 e2(c);
  e.clear();
  // Reinitialize AeroDyn without reopening input file
  ofk_adi_cb_AD_ReInit(p, x, xd, z, o, m, interval, e2.s(), e2.b());
  e2.take();
  e.set(e2, RoutineName, c.ErrID_None);
}

// ---- ADI_End (pin :177-216): every call receives the routine's own (errStat, errMsg) and overwrites it.
void End(const Consts& /*c*/, void* const* uh, int nu, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
         Err& e) {
  Direct d(e.cap);
  e.clear();
  auto pass = [&](auto&& call) {
    d.load(e);
    call(d.buf.data());
    d.store(e);
  };
  // End modules
  pass([&](char* b) { ofk_adi_cb_AD_End(uh[0], p, x, xd, z, o, y, m, &e.stat, b, static_cast<int>(e.cap)); });
  pass([&](char* b) { ofk_adi_cb_InflowWind_End(m, &e.stat, b, static_cast<int>(e.cap)); });
  // Destroy the input data:
  for (int i = 0; i < nu; ++i) pass([&](char* b) { ofk_adi_cb_Destroy(1, uh[i], &e.stat, b, static_cast<int>(e.cap)); });
  // Destroy the parameter data:
  pass([&](char* b) { ofk_adi_cb_Destroy(2, p, &e.stat, b, static_cast<int>(e.cap)); });
  // Destroy the state data:
  pass([&](char* b) { ofk_adi_cb_Destroy(3, x, &e.stat, b, static_cast<int>(e.cap)); });
  pass([&](char* b) { ofk_adi_cb_Destroy(4, xd, &e.stat, b, static_cast<int>(e.cap)); });
  pass([&](char* b) { ofk_adi_cb_Destroy(5, z, &e.stat, b, static_cast<int>(e.cap)); });
  pass([&](char* b) { ofk_adi_cb_Destroy(6, o, &e.stat, b, static_cast<int>(e.cap)); });
  pass([&](char* b) { ofk_adi_cb_Destroy(7, m, &e.stat, b, static_cast<int>(e.cap)); });
  // Destroy the output data:
  pass([&](char* b) { ofk_adi_cb_Destroy(8, y, &e.stat, b, static_cast<int>(e.cap)); });
}

// ---- ADI_UpdateStates (pin :220-267)
void UpdateStates(const Consts& c, double t, int n, void* const* uh, const double* utimes, int nt, void* p, void* x,
                  void* xd, void* z, void* o, void* m, Err& e) {
  static const char RoutineName[] = "ADI_UpdateStates";
  Err2 e2(c);
  e.clear();
  // type(AD_InputType) :: u_AD(size(utimes))
  std::vector<void*> uAD(static_cast<std::size_t>(nt > 0 ? nt : 0));
  void* store = ofk_adi_cb_new_uAD(nt, uAD.data());
  auto cleanup = [&] {
    for (int it = 0; it < nt; ++it) ofk_adi_cb_AD_DestroyInput(uAD[it], e2.s(), e2.b());  // ignore errors here
  };
  auto failed = [&] {
    e.set(e2, RoutineName, c.ErrID_None);
    const bool f = e.stat >= c.AbortErrLev;
    if (f) {
      cleanup();
      ofk_adi_cb_free_uAD(store);
    }
    return f;
  };

  // Compute InflowWind inputs for each time
  for (int it = 0; it < nt; ++it) {
    ofk_adi_cb_AD_CopyInput(uh[it], uAD[it], e2.s(), e2.b());
    e2.take();
    if (failed()) return;
  }
  // Get state variables at next step: INPUT at step nt - 1, OUTPUT at step nt
  ofk_adi_cb_AD_UpdateStates(t, n, store, utimes, nt, p, x, xd, z, o, m, e2.s(), e2.b());
  e2.take();
  if (failed()) return;

  cleanup();
  ofk_adi_cb_free_uAD(store);
}

// ---- ADI_CalcOutput (pin :270-351)
void CalcOutput(const Consts& c, double t, const ADI::ADI_InputType& u, const ADI::ADI_ParameterType& p, void* x,
                void* xd, void* z, void* o, const ADI::ADI_OutputType& y, const ADI::ADI_MiscVarType& m, Err& e) {
  static const char RoutineName[] = "ADI_CalcOutput";
  Err2 e2(c);
  e.clear();
  auto failed = [&] {
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
    return e.stat >= c.AbortErrLev;
  };

  // Calculate InflowWind outputs if module is directly used within ADI.
  // NOTE: if IfW is external and only the FlowField pointer is used, we don't do any IfW calcoutput here
  auto IW = m.IW();
  if (IW.CompInflow() == 1) {
    ofk_adi_cb_InflowWind_CalcOutput(t, m.handle(), e2.s(), e2.b());
    if (failed()) return;
    // Copy InflowWind outputs to ADI outputs
    int n = 0;
    const ReKi* w = ofk_adi_cb_IW_WriteOutput(m.handle(), &n);
    auto yw = y.IW_WriteOutput();
    for (std::size_t k = 0; k < yw.size(); ++k) yw.data()[k] = w[k];
  }

  // Calculate outputs at t
  ofk_adi_cb_AD_CalcOutput(t, u.handle(), p.handle(), x, xd, z, o, y.handle(), m.handle(), e2.s(), e2.b());
  if (failed()) return;

  // --- Outputs for driver
  y.PLExp() = IW.PLExp();

  // --- Set outputs
  auto rotors = p.AD().rotors();
  auto W = y.WriteOutput();
  auto IWW = y.IW_WriteOutput();
  const int IW_NumOuts = ofk_adi_cb_IW_NumOuts(m.handle());
  if (static_cast<int>(rotors.size()) >= 1) {
    // TODO (pin): this assumes one rotor
    auto r1 = rotors(1);
    const int AD_NumOuts = r1.NumOuts() + r1.BldNd_TotNumOuts();
    for (int i = 1; i <= IW_NumOuts; ++i) W(i) = IWW(i);
    auto yr = y.AD().rotors()(1).WriteOutput();
    for (int k = 1; k <= AD_NumOuts; ++k) W(IW_NumOuts + k) = yr(k);

    // Store hub height velocity calculated in CalcOutput
    if (p.storeHHVel()) {
      auto H = y.HHVel();
      auto RotInflow = m.AD().Inflow()(1).RotInflow();
      const int nRot = static_cast<int>(u.AD().rotors().size());
      for (int iWT = 1; iWT <= nRot; ++iWT) {
        auto hub = RotInflow(iWT).InflowOnHub();
        for (int k = 1; k <= 3; ++k) H(k, iWT) = hub(k, 1);
      }
    }
  } else {
    for (int i = 1; i <= p.NumOuts(); ++i) W(i) = IWW(i);
  }
}

// ---- Init_MeshMap_For_ADI (pin :495-618)
void Init_MeshMap(const Consts& c, void* FEDh, const ADI::ADI_ParameterType& p, const AD::AD_InputType& uAD, Err& e) {
  static const char RoutineName[] = "Init_MeshMap_For_ADI";
  Err2 e2(c);
  e.clear();
  auto failed = [&] {
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
    return e.stat >= c.AbortErrLev;
  };
  auto mapCreate = [&](void* src, void* dst, void* map) {
    ofk_adi_cb_MeshMapCreate(src, dst, map, e2.s(), e2.b());
    return failed();
  };

  // --- Create Mappings from structure to AeroDyn
  auto WT = ADI::FED_Data(FEDh).WT();
  const int nWT = static_cast<int>(WT.size());
  for (int iWT = 1; iWT <= nWT; ++iWT) {
    void* yh = WT.handle(iWT);
    ADI::RotFED y_ED(yh);
    auto ur = uAD.rotors()(iWT);
    // hub 2 hubAD
    if (mapCreate(y_ED.HubPtMotion_handle(), ur.HubMotion_handle(), y_ED.ED_P_2_AD_P_H_handle())) return;
    // nac 2 nacAD
    if (mapCreate(y_ED.NacelleMotion_handle(), ur.NacelleMotion().handle(), y_ED.ED_P_2_AD_P_N_handle())) return;
    // nac 2 tfinAD
    if (ur.TFinMotion().committed()) {
      if (mapCreate(y_ED.NacelleMotion_handle(), ur.TFinMotion().handle(), y_ED.ED_P_2_AD_P_TF_handle())) return;
    }
    // bldroot 2 bldroot AD
    ofk_adi_cb_alloc_maps(yh, 1);
    const int nB = y_ED.numBlades();
    {
      ADI::RotFED y1(yh);  // views are snapshots: rebuild after the allocation
      for (int iB = 1; iB <= nB; ++iB)
        if (mapCreate(y1.BladeRootMotion().handle(iB), ur.BladeRootMotion().handle(iB), y1.ED_P_2_AD_P_R().handle(iB)))
          return;
    }
    if (y_ED.rigidBlades()) {
      // TODO Only for Rigid: AD bld root 2 AD blade line
      ofk_adi_cb_alloc_maps(yh, 2);
      ADI::RotFED y2(yh);
      for (int iB = 1; iB <= nB; ++iB)
        if (mapCreate(ur.BladeRootMotion().handle(iB), ur.BladeMotion().handle(iB), y2.AD_P_2_AD_L_B().handle(iB)))
          return;
    } else {
      ofk_adi_cb_stop(1);
    }

    auto tw = ur.TowerMotion();
    const int nN = tw.Nnodes();
    if (nN > 0) {
      if (y_ED.hasTower()) {
        auto P = tw.Position();
        ReKi twrHeightAD = P(3, nN) - P(3, 1);
        // Check tower height
        if (p.MHK() == c.MHK_Floating) {
          if (twrHeightAD > 0)
            assign(e, c.ErrID_Fatal,
                   "First AeroDyn tower height should be larger than last AD tower height for a floating MHK turbine");
        } else {
          if (twrHeightAD < 0)
            assign(e, c.ErrID_Fatal, "First AeroDyn tower height should be smaller than last AD tower height");
        }

        twrHeightAD = P(3, nN);  // NOTE: assuming start a z=0
        if (p.MHK() == c.MHK_FixedBottom) {
          twrHeightAD = twrHeightAD + p.WtrDpth();
        } else if (p.MHK() == c.MHK_Floating) {
          twrHeightAD = std::abs(twrHeightAD);
        }

        auto NacP = y_ED.NacelleMotion().Position();
        auto TwrPt = y_ED.TwrPtMesh();
        auto TwrP = TwrPt.Position();
        ReKi d[3];
        for (int k = 0; k < 3; ++k) d[k] = NacP(k + 1, 1) - TwrP(k + 1, 1);
        const ReKi twrHeight = ofk_adi_cb_TwoNorm(d);
        if (std::abs(twrHeightAD - twrHeight) > twrHeight * c.tenPct) {
          assign(e, c.ErrID_Fatal,
                 "More than 10% difference between AeroDyn tower length (" + num2lstr(twrHeightAD) +
                     "m), and the distance from tower base to nacelle (" + num2lstr(twrHeight) + "m) for turbine " +
                     num2lstr(iWT));
        }

        // Adjust tower position (AeroDyn return values assuming (0,0,0) for tower base
        ReKi Pbase[3], Ptop[3], DeltaP[3];
        for (int k = 0; k < 3; ++k) {
          Pbase[k] = TwrP(k + 1, 1);
          Ptop[k] = NacP(k + 1, 1);
        }
        for (int k = 0; k < 3; ++k) DeltaP[k] = (p.MHK() == c.MHK_Floating) ? Pbase[k] - Ptop[k] : Ptop[k] - Pbase[k];
        auto RO = tw.RefOrientation();
        auto TwrRO = TwrPt.RefOrientation();
        for (int i = 1; i <= nN; ++i) {
          ReKi zBar;  // dimensionsless tower height
          if (p.MHK() == c.MHK_FixedBottom) {
            zBar = (P(3, i) + p.WtrDpth()) / twrHeight;
          } else {
            zBar = P(3, i) / twrHeight;
          }
          for (int k = 0; k < 3; ++k) P(k + 1, i) = Pbase[k] + zBar * DeltaP[k];
          for (int b = 1; b <= 3; ++b)
            for (int a = 1; a <= 3; ++a) RO(a, b, i) = TwrRO(a, b, 1);
        }
        // Create AD tower base point mesh
        ReKi pos[3] = {TwrP(1, 1), TwrP(2, 1), TwrP(3, 1)};
        double orientation[9];
        for (int b = 1; b <= 3; ++b)
          for (int a = 1; a <= 3; ++a) orientation[(a - 1) + 3 * (b - 1)] = TwrRO(a, b, 1);
        ofk_adi_cb_Eye(orientation, e2.s(), e2.b());
        ofk_adi_cb_CreateInputPointMesh(y_ED.TwrPtMeshAD_handle(), pos, orientation, e2.s(), e2.b());
        if (failed()) return;
        // TowerBase to AD tower base
        if (mapCreate(y_ED.TwrPtMesh_handle(), y_ED.TwrPtMeshAD_handle(), y_ED.ED_P_2_AD_P_T_handle())) return;
        // AD TowerBase to AD tower line
        if (mapCreate(y_ED.TwrPtMeshAD_handle(), ur.TowerMotion_handle(), y_ED.AD_P_2_AD_L_T_handle())) return;
      }  // hasTower
    } else {
      // Do Nothing for now
    }
  }  // Loop on WT/rotors
}

// ---- Set_Inputs_For_ADI (pin :622-679)
void Set_Inputs(const Consts& c, const ADI::ADI_InputType& u_ADI, void* FEDh, Err& e) {
  static const char RoutineName[] = "Set_Inputs_For_ADI";
  Err2 e2(c);
  e.clear();
  auto transfer = [&](int line2, void* src, void* dst, void* map) {
    ofk_adi_cb_Transfer(line2, src, dst, map, e2.s(), e2.b());
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
    return e.stat >= c.AbortErrLev;
  };

  // --- Transfer motion from "ED" to AeroDyn
  auto WT = ADI::FED_Data(FEDh).WT();
  auto rotors = u_ADI.AD().rotors();
  const int nWT = static_cast<int>(WT.size());
  for (int iWT = 1; iWT <= nWT; ++iWT) {
    ADI::RotFED y_ED(WT.handle(iWT));
    auto ur = rotors(iWT);
    // Hub 2 Hub AD
    if (transfer(0, y_ED.HubPtMotion_handle(), ur.HubMotion_handle(), y_ED.ED_P_2_AD_P_H_handle())) return;
    // Nac 2 Nac AD
    if (transfer(0, y_ED.NacelleMotion_handle(), ur.NacelleMotion().handle(), y_ED.ED_P_2_AD_P_N_handle())) return;
    // Nac 2 TailFin AD (Transfer ElastoDyn CM motion (taken as Nacelle) to AeroDyn tailfin ref point motion
    if (ur.TFinMotion().committed()) {
      if (transfer(0, y_ED.NacelleMotion_handle(), ur.TFinMotion().handle(), y_ED.ED_P_2_AD_P_TF_handle())) return;
    }
    // Blade root to blade root AD
    const int nB = y_ED.numBlades();
    auto BRM = y_ED.BladeRootMotion();
    auto R = y_ED.ED_P_2_AD_P_R();
    auto uBRM = ur.BladeRootMotion();
    for (int iB = 1; iB <= nB; ++iB)
      if (transfer(0, BRM.handle(iB), uBRM.handle(iB), R.handle(iB))) return;
    // Blade root AD to blade line AD
    if (y_ED.rigidBlades()) {
      auto L = y_ED.AD_P_2_AD_L_B();
      auto uBM = ur.BladeMotion();
      for (int iB = 1; iB <= nB; ++iB)
        if (transfer(1, uBRM.handle(iB), uBM.handle(iB), L.handle(iB))) return;
    } else {
      ofk_adi_cb_stop(2);
    }
    // Tower motion
    if (y_ED.hasTower()) {
      if (ur.TowerMotion().Nnodes() > 0) {
        if (transfer(0, y_ED.TwrPtMesh_handle(), y_ED.TwrPtMeshAD_handle(), y_ED.ED_P_2_AD_P_T_handle())) return;
        if (transfer(1, y_ED.TwrPtMeshAD_handle(), ur.TowerMotion_handle(), y_ED.AD_P_2_AD_L_T_handle())) return;
      }
    }
  }  // iWT, rotors
}

// Fortran `errStat`, `errMsg` (character(*), length lmsg) from e.
void put(const Err& e, int* errStat, char* errMsg, int lmsg) {
  *errStat = e.stat;
  const std::size_t L = static_cast<std::size_t>(lmsg);
  const std::size_t n = std::min(e.msg.size(), L);
  std::memcpy(errMsg, e.msg.data(), n);
  std::memset(errMsg + n, ' ', L - n);
}

}  // namespace

extern "C" {

int ofk_adi_enabled(void) {
  const char* v = std::getenv("OFK_ADI");
  return (v && std::strcmp(v, "fortran") == 0) ? 0 : 1;
}

void ofk_adi_Init(void* InitInp, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                  double* interval, void* InitOut, int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  Init(c, InitInp, u, p, x, xd, z, o, y, m, interval, InitOut, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adi_ReInit(void* p, void* x, void* xd, void* z, void* o, void* m, double* interval, int* errStat,
                    char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  ReInit(c, p, x, xd, z, o, m, interval, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adi_End(void* const* uh, int nu, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                 int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  End(c, uh, nu, p, x, xd, z, o, y, m, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adi_UpdateStates(double t, int n, void* const* uh, int /*nu*/, const double* utimes, int nt, void* p, void* x,
                          void* xd, void* z, void* o, void* m, int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  UpdateStates(c, t, n, uh, utimes, nt, p, x, xd, z, o, m, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adi_CalcOutput(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                        int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  CalcOutput(c, t, ADI::ADI_InputType(u), ADI::ADI_ParameterType(p), x, xd, z, o, ADI::ADI_OutputType(y),
             ADI::ADI_MiscVarType(m), e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adi_Init_MeshMap(void* FED, void* p, void* uAD, int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  Init_MeshMap(c, FED, ADI::ADI_ParameterType(p), AD::AD_InputType(uAD), e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_adi_Set_Inputs(void* u, void* FED, int* errStat, char* errMsg, int lmsg) {
  const Consts c = consts();
  Err e(static_cast<std::size_t>(lmsg));
  Set_Inputs(c, ADI::ADI_InputType(u), FED, e);
  put(e, errStat, errMsg, lmsg);
}

}  // extern "C"

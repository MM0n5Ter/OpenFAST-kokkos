// Unit adi-driver S4 (dvr-step): the time step of the AeroDyn driver (AeroDyn_Driver_Subs.f90) in plain C++, on the
// generated type views (notes/types-views.md, notes/adi-driver-placement.md, tests/adi-driver/unit.md). No Kokkos.
//
//   Dvr_TimeStep (:312-374), Set_Mesh_Motion (:723-934), Shift_ADI_Inputs (:940-959), Dvr_CalcOutputDriver (:1642-1710)
//
// (pin 12fa3fc). The overlay AeroDyn_Driver_Subs.f90 passes addresses (ofk_handle); the bodies here reach the mesh
// library, EulerConstruct/EulerExtract, interpTimeValue, AeroDyn-Inflow, SeaState, the output and VTK writers and the
// user hub-motion function through bind(C) thunks (ofk_dvr_cb_*, adi-driver/ofk_dvr_thunks.inc). Dvr_WriteOutputs, the
// VTK writers and userHubMotion stay Fortran (file and screen output, A4; see the card's Resume).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "common/ofk_errstat.hpp"
#include "types/AeroDyn_Driver_Views.hpp"
#include "types/AeroDyn_Inflow_Views.hpp"
#include "types/AeroDyn_Views.hpp"

namespace {

using namespace ofk::types;
using ofk::Err;
using ofk::rtrim;
namespace ADI = ofk::types::AeroDyn_Inflow;
namespace DVR = ofk::types::AeroDyn_Driver;

extern "C" {
struct Consts {
  std::int32_t ErrID_None, ErrID_Fatal, AbortErrLev, ErrMsgLen, numInp;
  std::int32_t idAnalysisTimeD, idBaseMotionGeneral, idBaseMotionSine;
  std::int32_t idNacMotionConstant, idNacMotionVariable;
  std::int32_t idHubMotionConstant, idHubMotionVariable, idHubMotionUserFunction, idHubMotionStateTS;
  std::int32_t idBldMotionConstant, idBldMotionVariable;
};
void ofk_dvr_cb_consts(Consts* c, ReKi* R2D, ReKi* D2R, ReKi* RPS2RPM);
void ofk_dvr_cb_interp(void* dvr, int which, int iWT, int iB, double time, ReKi* values, int n);
void ofk_dvr_cb_set_wind(void* ADI, ReKi HWindSpeed, ReKi PLexp);
void ofk_dvr_cb_euler_construct_reki(const ReKi* theta, double* M);
void ofk_dvr_cb_euler_construct_r8(const double* theta, double* M);
void ofk_dvr_cb_euler_extract(const double* M, double* theta);
void ofk_dvr_cb_Transfer_P2P(void* src, void* dst, void* map, int* errStat, char* errMsg);
void ofk_dvr_cb_userHubMotion(int nt, int iWT, void* dvr, void* ADI, void* FED, int* errStat, char* errMsg);
void ofk_dvr_cb_stop(int where);
void ofk_dvr_cb_AD_CopyInput(void* ADI, int j, int* errStat, char* errMsg);
void ofk_dvr_cb_Set_Inputs(void* ADI, void* FED, int* errStat, char* errMsg);
void ofk_dvr_cb_ADI_CalcOutput(double time, void* ADI, int* errStat, char* errMsg);
void ofk_dvr_cb_SeaSt_CalcOutput(double time, void* SeaSt, int* errStat, char* errMsg);
void ofk_dvr_cb_WriteOutputs(int nt, double time, void* dvr, void* ADI, void* SeaSt, int* errStat, char* errMsg);
void ofk_dvr_cb_WrVTK(int kind, double time, void* ADI, void* FED, void* dvr, int n);
void ofk_dvr_cb_ADI_UpdateStates(double time, int n, void* ADI, int* errStat, char* errMsg);
}

struct K {
  Consts c{};
  ReKi R2D{}, D2R{}, RPS2RPM{};
  K() { ofk_dvr_cb_consts(&c, &R2D, &D2R, &RPS2RPM); }
};

// errStat2/errMsg2 (character(ErrMsgLen)) and the storage a thunk writes the message to.
struct Err2 : Err {
  std::vector<char> buf;
  std::int32_t none;
  explicit Err2(const K& k) : Err(static_cast<std::size_t>(k.c.ErrMsgLen)), buf(k.c.ErrMsgLen, ' '), none(k.c.ErrID_None) {}
  int* s() { return &stat; }
  char* b() { return buf.data(); }
  void take() {
    if (stat != none) msg = rtrim(buf.data(), buf.size());
  }
  void assign(std::int32_t st, const std::string& text) {
    stat = st;
    msg = text.substr(0, cap);
    std::fill(buf.begin(), buf.end(), ' ');
    std::memcpy(buf.data(), msg.data(), msg.size());
    msg = rtrim(msg.data(), msg.size());
  }
};

void put(const Err& e, int* errStat, char* errMsg, int lmsg) {
  *errStat = e.stat;
  const std::size_t L = static_cast<std::size_t>(lmsg);
  const std::size_t n = std::min(e.msg.size(), L);
  std::memcpy(errMsg, e.msg.data(), n);
  std::memset(errMsg + n, ' ', L - n);
}

// matmul(A, B) of two 3x3 (column major), C may not alias A or B. gfortran's inline matmul starts each sum at zero,
// so an all-zero sum of negative zeros is +0 (ad_MHK_RM1_Floating: PtfmYaw -0 vs +0 when the sum started at A*B).
void matmul33(const double* A, const double* B, double* C) {
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) {
      double s = 0.0;
      s = s + A[i] * B[3 * j];
      s = s + A[i + 3] * B[1 + 3 * j];
      s = s + A[i + 6] * B[2 + 3 * j];
      C[i + 3 * j] = s;
    }
}
// O(:,:,1) = matmul(L, O(:,:,1)) in place
void premul(const double* L, double* O) {
  double t[9];
  matmul33(L, O, t);
  std::memcpy(O, t, sizeof t);
}

// Fortran MODULO(a, p) for reals (gfortran: fmod, then shift into the sign of p; a zero takes the sign of p)
ReKi modulo(ReKi a, ReKi p) {
  ReKi r = std::fmod(a, p);
  if (r != ReKi(0)) {
    if ((a < ReKi(0)) != (p < ReKi(0))) r = r + p;
  } else {
    r = std::copysign(ReKi(0), p);
  }
  return r;
}

// v(:,1) = v(:,1) + O(row,:,1) * s, with v of kind ReKi and O of kind R8Ki (the sum in R8Ki)
void add_row(Arr<ReKi, 2> v, Arr<R8Ki, 3> O, int row, ReKi s) {
  for (int c = 1; c <= 3; ++c)
    v(c, 1) = static_cast<ReKi>(static_cast<R8Ki>(v(c, 1)) + O(row, c, 1) * static_cast<R8Ki>(s));
}

// ---- Set_Mesh_Motion (:723-934). errStat/errMsg are the caller's own (e).
void set_mesh_motion(const K& k, int nt, void* dvr_h, void* ADI_h, void* FED_h, Err& e) {
  static const char RoutineName[] = "Set_Mesh_Motion";
  const Consts& c = k.c;
  Err2 e2(k);
  auto failed = [&] {
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
    return e.stat >= c.AbortErrLev;
  };
  e.clear();
  DVR::Dvr_SimData dvr(dvr_h);
  ADI::FED_Data FED(FED_h);

  const double time = dvr.dT() * static_cast<double>(nt);
  ReKi timeState[5];
  ReKi rotSpeedPrev = 0;  // set (and used) only with idAnalysisTimeD
  if (dvr.AnalysisType() == c.idAnalysisTimeD) {
    ofk_dvr_cb_interp(dvr_h, 0, 0, 0, time, timeState, 5);
    ofk_dvr_cb_set_wind(ADI_h, timeState[0], timeState[1]);
    auto wt1 = dvr.WT()(1);
    wt1.hub().rotSpeed() = timeState[2];
    auto bld = wt1.bld();
    for (int j = 1; j <= static_cast<int>(bld.size()); ++j) bld(j).pitch() = timeState[3];
    wt1.nac().yaw() = timeState[4];
    const double timePrev = static_cast<double>(nt - 1) * dvr.dT();
    dvr.iTimeSeries() = std::max(dvr.iTimeSeries() - 2, 1);
    ofk_dvr_cb_interp(dvr_h, 0, 0, 0, timePrev, timeState, 5);
    rotSpeedPrev = timeState[2];
  }

  const int nWT = dvr.numTurbines();
  for (int iWT = 1; iWT <= nWT; ++iWT) {
    auto wt = dvr.WT()(iWT);
    auto y_ED = FED.WT()(iWT);
    double theta[3] = {0.0, 0.0, 0.0};
    double orientation[9], orientation_loc[9];

    // --- Base Motion
    ofk_dvr_cb_euler_construct_reki(wt.orientationInit().data(), orientation);
    MeshType P = y_ED.PlatformPtMesh();
    if (wt.motionType() == c.idBaseMotionGeneral) {
      ReKi basMotion[18];
      ofk_dvr_cb_interp(dvr_h, 1, iWT, 0, time, basMotion, 18);
      auto TD = P.TranslationDisp();
      auto TV = P.TranslationVel();
      auto RV = P.RotationVel();
      auto TA = P.TranslationAcc();
      auto RA = P.RotationAcc();
      for (int q = 1; q <= 3; ++q) {
        TD(q, 1) = static_cast<R8Ki>(basMotion[q - 1]);
        TV(q, 1) = basMotion[q + 5];
        RV(q, 1) = basMotion[q + 8];
        TA(q, 1) = basMotion[q + 11];
        RA(q, 1) = basMotion[q + 14];
      }
      for (int q = 0; q < 3; ++q) theta[q] = static_cast<double>(basMotion[q + 3]);
      ofk_dvr_cb_euler_construct_r8(theta, orientation_loc);
      premul(orientation_loc, orientation);
    } else if (wt.motionType() == c.idBaseMotionSine) {
      const int dof = wt.degreeOfFreedom();
      const ReKi amp = wt.amplitude(), freq = wt.frequency();
      const double arg = time * static_cast<double>(freq);
      if (dof >= 1 && dof <= 3) {
        P.TranslationDisp()(dof, 1) = static_cast<double>(amp) * std::sin(arg);
        P.TranslationVel()(dof, 1) = static_cast<ReKi>(static_cast<double>(freq * amp) * std::cos(arg));
        P.TranslationAcc()(dof, 1) = static_cast<ReKi>(-(static_cast<double>(freq * freq * amp) * std::sin(arg)));
      } else if (dof >= 4 && dof <= 6) {
        theta[0] = theta[1] = theta[2] = 0.0;
        theta[dof - 4] = static_cast<double>(amp) * std::sin(arg);
        P.RotationVel()(dof - 3, 1) = static_cast<ReKi>(static_cast<double>(freq * amp) * std::cos(arg));
        P.RotationAcc()(dof - 3, 1) = static_cast<ReKi>(-(static_cast<double>(freq * freq * amp) * std::sin(arg)));
        ofk_dvr_cb_euler_construct_r8(theta, orientation_loc);
        premul(orientation_loc, orientation);
      }
    }
    std::memcpy(&P.Orientation()(1, 1, 1), orientation, sizeof orientation);

    // --- Tower motion (none): base to tower
    if (wt.hasTower()) {
      ofk_dvr_cb_Transfer_P2P(P.handle(), y_ED.TwrPtMesh_handle(), wt.map2twrPt_handle(), e2.s(), e2.b());
      if (failed()) return;
    }

    // --- Nacelle Motion: base to nac, then yaw along nac z
    ofk_dvr_cb_Transfer_P2P(P.handle(), y_ED.NacelleMotion_handle(), wt.map2nacPt_handle(), e2.s(), e2.b());
    if (failed()) return;
    theta[0] = theta[1] = theta[2] = 0.0;
    auto nac = wt.nac();
    if (nac.motionType() == c.idNacMotionConstant) {
      nac.yawSpeed() = ReKi(0);
      nac.yawAcc() = ReKi(0);
    } else if (nac.motionType() == c.idNacMotionVariable) {
      ReKi nacMotion[3];
      ofk_dvr_cb_interp(dvr_h, 2, iWT, 0, time, nacMotion, 3);
      nac.yaw() = nacMotion[0];
      nac.yawSpeed() = nacMotion[1];
      nac.yawAcc() = nacMotion[2];
    } else {
      e2.assign(c.ErrID_Fatal, "Unknown nac motion type; should never happen.");
      if (failed()) return;
    }
    theta[2] = static_cast<double>(nac.yaw());
    ofk_dvr_cb_euler_construct_r8(theta, orientation_loc);
    MeshType N = y_ED.NacelleMotion();
    premul(orientation_loc, &N.Orientation()(1, 1, 1));
    add_row(N.RotationVel(), N.Orientation(), 3, nac.yawSpeed());
    add_row(N.RotationAcc(), N.Orientation(), 3, nac.yawAcc());

    // --- Hub Motion: nac to hub (rigid body), then rotation around x
    ofk_dvr_cb_Transfer_P2P(N.handle(), y_ED.HubPtMotion_handle(), wt.map2hubPt_handle(), e2.s(), e2.b());
    if (failed()) return;
    auto hub = wt.hub();
    const int hmt = hub.motionType();
    if (hmt == c.idHubMotionConstant) {
      hub.azimuth() = modulo(static_cast<ReKi>(dvr.dT() * static_cast<double>(nt - 1) *
                                               static_cast<double>(hub.rotSpeed())) * k.R2D, ReKi(360));
      hub.rotAcc() = ReKi(0);
    } else if (hmt == c.idHubMotionVariable) {
      ReKi hubMotion[3];
      ofk_dvr_cb_interp(dvr_h, 3, iWT, 0, time, hubMotion, 3);
      hub.rotSpeed() = hubMotion[1];
      hub.rotAcc() = hubMotion[2];
      hub.azimuth() = modulo(hubMotion[0] * k.R2D, ReKi(360));
    } else if (hmt == c.idHubMotionUserFunction) {
      ofk_dvr_cb_userHubMotion(nt, iWT, dvr_h, ADI_h, FED_h, e2.s(), e2.b());
      if (failed()) return;
    } else if (hmt == c.idHubMotionStateTS) {
      if (nt <= 0) {
        hub.azimuth() = modulo(static_cast<ReKi>(dvr.dT() * static_cast<double>(nt - 1) *
                                                 static_cast<double>(hub.rotSpeed())) * k.R2D, ReKi(360));
      } else if (nt == 1) {
        hub.azimuth() = ReKi(0);
      } else {
        hub.azimuth() = modulo(hub.azimuth() + static_cast<ReKi>(dvr.dT() * static_cast<double>(rotSpeedPrev)) * k.R2D,
                               ReKi(360));
      }
    } else {
      ofk_dvr_cb_stop(1);
    }
    theta[0] = static_cast<double>(hub.azimuth() * k.D2R) + dvr.dT() * static_cast<double>(hub.rotSpeed());
    theta[1] = 0.0;
    theta[2] = 0.0;
    ofk_dvr_cb_euler_construct_r8(theta, orientation_loc);
    MeshType H = y_ED.HubPtMotion();
    premul(orientation_loc, &H.Orientation()(1, 1, 1));
    add_row(H.RotationVel(), H.Orientation(), 1, hub.rotSpeed());
    add_row(H.RotationAcc(), H.Orientation(), 1, hub.rotAcc());

    // --- Blade motion: hub to blade root, then pitch along z
    const int nB = wt.numBlades();
    auto BRM = y_ED.BladeRootMotion();
    auto maps = wt.map2BldPt();
    auto bld = wt.bld();
    for (int iB = 1; iB <= nB; ++iB) {
      ofk_dvr_cb_Transfer_P2P(H.handle(), BRM.handle(iB), maps.handle(iB), e2.s(), e2.b());
      if (failed()) return;
      theta[0] = theta[1] = theta[2] = 0.0;
      auto b = bld(iB);
      MeshType R = BRM(iB);
      if (b.motionType() == c.idBldMotionConstant) {
        // pitch already set
      } else if (b.motionType() == c.idBldMotionVariable) {
        ReKi bldMotion[3];
        ofk_dvr_cb_interp(dvr_h, 4, iWT, iB, time, bldMotion, 3);
        b.pitch() = bldMotion[0];
        add_row(R.RotationVel(), R.Orientation(), 3, -bldMotion[1]);
        add_row(R.RotationAcc(), R.Orientation(), 3, -bldMotion[2]);
      } else {
        ofk_dvr_cb_stop(2);
      }
      theta[2] = static_cast<double>(-b.pitch());
      ofk_dvr_cb_euler_construct_r8(theta, orientation_loc);
      premul(orientation_loc, &R.Orientation()(1, 1, 1));
    }
  }
}

// ---- Shift_ADI_Inputs (:940-959). errStat/errMsg are the caller's (e, character(*) of e.cap).
void shift_inputs(const K& k, int nt, void* dvr_h, void* ADI_h, Err& e) {
  Err2 e2(k);
  e.clear();
  DVR::Dvr_SimData dvr(dvr_h);
  ADI::ADI_Data adi(ADI_h);
  auto it = adi.inputTimes();
  for (int j = k.c.numInp - 1; j >= 1; --j) {
    ofk_dvr_cb_AD_CopyInput(ADI_h, j, e2.s(), e2.b());
    e2.take();
    e.set(e2, "Shift_ADI_Inputs", k.c.ErrID_None);
    it(j + 1) = it(j);
  }
  it(1) = dvr.dT() * static_cast<double>(nt);
}

// ---- Dvr_CalcOutputDriver (:1642-1710)
void calc_output_driver(const K& k, void* dvr_h, void* y_h, void* FED_h, Err& e) {
  e.clear();
  DVR::Dvr_SimData dvr(dvr_h);
  ADI::ADI_OutputType y(y_h);
  ADI::FED_Data FED(FED_h);
  auto WT = dvr.WT();
  int maxNumBlades = 0;
  for (int iWT = 1; iWT <= static_cast<int>(WT.size()); ++iWT) maxNumBlades = std::max(maxNumBlades, WT(iWT).numBlades());
  const int nWT = dvr.numTurbines();
  for (int iWT = 1; iWT <= nWT; ++iWT) {
    auto wt = WT(iWT);
    auto y_ED = FED.WT()(iWT);
    if (wt.numBlades() > 0) {
      auto arr = wt.WriteOutput();
      auto HH = y.HHVel();
      int q = 1;
      arr(q) = static_cast<ReKi>(dvr.iCase()); ++q;
      arr(q) = HH(1, iWT); ++q;
      arr(q) = HH(2, iWT); ++q;
      arr(q) = HH(3, iWT); ++q;
      arr(q) = y.PLExp(); ++q;
      MeshType P = y_ED.PlatformPtMesh();
      double r8[3];
      ofk_dvr_cb_euler_extract(&P.Orientation()(1, 1, 1), r8);
      const ReKi rotations[3] = {static_cast<ReKi>(r8[0]), static_cast<ReKi>(r8[1]), static_cast<ReKi>(r8[2])};
      auto TD = P.TranslationDisp();
      arr(q) = static_cast<ReKi>(TD(1, 1)); ++q;
      arr(q) = static_cast<ReKi>(TD(2, 1)); ++q;
      arr(q) = static_cast<ReKi>(TD(3, 1)); ++q;
      arr(q) = rotations[0] * k.R2D; ++q;
      arr(q) = rotations[1] * k.R2D; ++q;
      arr(q) = rotations[2] * k.R2D; ++q;
      arr(q) = wt.nac().yaw() * k.R2D; ++q;
      auto hub = wt.hub();
      arr(q) = modulo(static_cast<ReKi>(static_cast<double>(hub.azimuth()) +
                                        (dvr.dT() * static_cast<double>(hub.rotSpeed())) * static_cast<double>(k.R2D)),
                      ReKi(360));
      ++q;
      arr(q) = hub.rotSpeed() * k.RPS2RPM; ++q;
      auto bld = wt.bld();
      for (int j = 1; j <= maxNumBlades; ++j) {
        arr(q) = (j <= wt.numBlades()) ? bld(j).pitch() * k.R2D : ReKi(0);
        ++q;
      }
      if (hub.motionType() == k.c.idHubMotionUserFunction) {
        auto sw = wt.userSwapArray();
        for (int j = 1; j <= static_cast<int>(sw.size()); ++j) {
          arr(q) = sw(j);
          ++q;
        }
      }
    }
  }
}

// ---- Dvr_TimeStep (:312-374)
void time_step(const K& k, int nt, void* dvr_h, void* ADI_h, void* FED_h, void* SeaSt_h, Err& e) {
  static const char RoutineName[] = "Dvr_TimeStep";
  const Consts& c = k.c;
  Err2 e2(k);
  auto failed = [&] {
    e2.take();
    e.set(e2, RoutineName, c.ErrID_None);
    return e.stat >= c.AbortErrLev;
  };
  e.clear();
  DVR::Dvr_SimData dvr(dvr_h);
  ADI::ADI_Data adi(ADI_h);

  set_mesh_motion(k, nt, dvr_h, ADI_h, FED_h, e);

  {  // call Shift_ADI_Inputs(nt, dvr, ADI, errStat2, errMsg2)
    Err sh(static_cast<std::size_t>(c.ErrMsgLen));
    shift_inputs(k, nt, dvr_h, ADI_h, sh);
    e2.stat = sh.stat;
    if (sh.stat != c.ErrID_None) {
      std::fill(e2.buf.begin(), e2.buf.end(), ' ');
      std::memcpy(e2.buf.data(), sh.msg.data(), std::min(sh.msg.size(), e2.buf.size()));
    }
    if (failed()) return;
  }
  ofk_dvr_cb_Set_Inputs(ADI_h, FED_h, e2.s(), e2.b());
  if (failed()) return;

  const double time = adi.inputTimes()(2);

  ofk_dvr_cb_ADI_CalcOutput(time, ADI_h, e2.s(), e2.b());
  if (failed()) return;
  ofk_dvr_cb_SeaSt_CalcOutput(time, SeaSt_h, e2.s(), e2.b());
  ofk_dvr_cb_WriteOutputs(nt, time, dvr_h, ADI_h, SeaSt_h, e2.s(), e2.b());
  if (failed()) return;

  calc_output_driver(k, dvr_h, adi.y_handle(), FED_h, e);

  auto out = dvr.out();
  if ((out.WrVTK() >= 1 && nt == 1) || out.WrVTK() == 2) {
    switch (out.WrVTK_Type()) {
      case 1:
        ofk_dvr_cb_WrVTK(1, time, ADI_h, FED_h, dvr_h, nt - 1);
        break;
      case 2:
        ofk_dvr_cb_WrVTK(2, time, ADI_h, FED_h, dvr_h, nt - 1);
        break;
      case 3:
        ofk_dvr_cb_WrVTK(1, time, ADI_h, FED_h, dvr_h, nt - 1);
        ofk_dvr_cb_WrVTK(2, time, ADI_h, FED_h, dvr_h, nt - 1);
        break;
      default:
        break;
    }
  }

  ofk_dvr_cb_ADI_UpdateStates(time, nt - 1, ADI_h, e2.s(), e2.b());
  if (failed()) return;
}

}  // namespace

extern "C" {

void ofk_dvr_TimeStep(int nt, void* dvr, void* ADI, void* FED, void* SeaSt, int* errStat, char* errMsg, int lmsg) {
  const K k;
  Err e(static_cast<std::size_t>(lmsg));
  time_step(k, nt, dvr, ADI, FED, SeaSt, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_dvr_Set_Mesh_Motion(int nt, void* dvr, void* ADI, void* FED, int* errStat, char* errMsg, int lmsg) {
  const K k;
  Err e(static_cast<std::size_t>(lmsg));
  set_mesh_motion(k, nt, dvr, ADI, FED, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_dvr_Shift_ADI_Inputs(int nt, void* dvr, void* ADI, int* errStat, char* errMsg, int lmsg) {
  const K k;
  Err e(static_cast<std::size_t>(lmsg));
  shift_inputs(k, nt, dvr, ADI, e);
  put(e, errStat, errMsg, lmsg);
}

void ofk_dvr_CalcOutputDriver(void* dvr, void* y_ADI, void* FED, int* errStat, char* errMsg, int lmsg) {
  const K k;
  Err e(static_cast<std::size_t>(lmsg));
  calc_output_driver(k, dvr, y_ADI, FED, e);
  put(e, errStat, errMsg, lmsg);
}

}  // extern "C"

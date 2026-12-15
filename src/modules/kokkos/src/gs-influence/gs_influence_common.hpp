// Unit gs-influence: what the mode TUs (gs_influence_strict.cpp / _fast.cpp, one body: gs_influence_body.hpp)
// and the dispatcher (gs_influence.cpp) share. No arithmetic here.
#pragma once

namespace ofk_gs {

// The general support structure (GS) as one call sees it: pointers into memory the executing space can read
// (host memory on the host path, the handle's device mirrors on the device path). Passed by value into kernels.
// Member m owns the member-node slots off[m] .. off[m+1]-1 (NElements(m)+1 of them, member-node order).
template <class R>
struct GS {
  int nG = 0, nMem = 0;
  const int* off = nullptr;      // (nMem+1) 0-based start of each member's slots
  const int* idx = nullptr;      // (slots) p_GS%Members(m)%NodeIndx(:), 1-based global GS node
  const R* Rm = nullptr;         // (slots) Members(m)%R  (radius)
  const R* Cd = nullptr;         // (slots) Members(m)%Cd
  const R* TI = nullptr;         // (slots) Members(m)%TI
  const R* P = nullptr;          // (3,nG) real(Position + TranslationDisp, ReKi)          (prepare)
  const R* Pos = nullptr;        // (3,nG) GSMotion%Position
  const double* Disp = nullptr;  // (3,nG) GSMotion%TranslationDisp (R8Ki)
  const R* Vr = nullptr;         // (3,nG) GSInflow%InflowVel - GSMotion%TranslationVel    (prepare)
  int potent = 0, shadow = 0;    // p%GSPotent, p%GSShadow (rotor copies, as GSInfl reads them)
  R c01 = 0, twoPi = 0, piBy2 = 0;  // the Bak literal 0.1 as the caller compiled it, NWTC TwoPi, PiBy2
};

}  // namespace ofk_gs

// One declaration set per mode namespace (ODR: architecture.md §3).
#define OFK_GS_DECLARE(NS)                                                                                     \
  namespace ofk_gs {                                                                                           \
  namespace NS {                                                                                               \
  /* per-node tables of one call (the pin's expressions, evaluated once per node) */                           \
  void prepare(int nG, const double* pos, const double* disp, const double* infl, const double* vel, double* P, \
               double* Vr);                                                                                    \
  void prepare(int nG, const float* pos, const double* disp, const float* infl, const float* vel, float* P,    \
               float* Vr);                                                                                     \
  /* GSInfl: host execution space, serial loop or parallel_for over points (par); flag(i) = 1 on a strike */   \
  void run_host(const GS<double>& g, int n, const double* pts, double* inflow, double* clr, int* flag, bool par); \
  void run_host(const GS<float>& g, int n, const float* pts, float* inflow, float* clr, int* flag, bool par);     \
  /* GSInfl: default execution space; every pointer in its memory space */                                     \
  void run_device(const GS<double>& g, int n, const double* pts, double* inflow, double* clr, int* flag);      \
  void run_device(const GS<float>& g, int n, const float* pts, float* inflow, float* clr, int* flag);          \
  /* ADGS_CalcOutput: host, serial (members share nodes: the pin's accumulation order) */                      \
  void load(const GS<double>& g, double density, double* force);                                               \
  void load(const GS<float>& g, float density, float* force);                                                  \
  }                                                                                                            \
  }

OFK_GS_DECLARE(strict)
OFK_GS_DECLARE(fast)

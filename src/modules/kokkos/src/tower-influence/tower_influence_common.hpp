// Unit tower-influence: what the mode TUs (tower_influence_strict.cpp / _fast.cpp, one body:
// tower_influence_body.hpp) and the dispatcher (tower_influence.cpp) share. No arithmetic here.
#pragma once

namespace ofk_twr {

// The tower as one call sees it: pointers into memory the executing space can read (host memory on
// the host path, the handle's device mirrors on the device path). Passed by value into kernels.
template <class R>
struct Tower {
  int nT = 0, nE = 0;
  const int* en = nullptr;       // (2,nE) ElemNodes(1:2), 1-based, element order
  const R* P = nullptr;          // (3,nT) real(Position + TranslationDisp, ReKi)       (prepare)
  const R* Pos = nullptr;        // (3,nT) Position
  const double* Disp = nullptr;  // (3,nT) TranslationDisp (R8Ki)
  const R* Vr = nullptr;         // (3,nT) RotInflow%Tower%InflowVel - TranslationVel     (prepare)
  const R* O3 = nullptr;         // (3,nT) real(Orientation(3,:,n), ReKi)                 (prepare)
  const R* D = nullptr;          // (nT) p%TwrDiam
  const R* Cd = nullptr;         // (nT) p%TwrCd
  const R* TI = nullptr;         // (nT) p%TwrTI
  int potent = 0, shadow = 0;    // p%TwrPotent, p%TwrShadow
  R c01 = 0, twoPi = 0, piBy2 = 0;  // the Bak literal 0.1 as the caller compiled it, NWTC TwoPi, PiBy2
};

}  // namespace ofk_twr

// One declaration set per mode namespace (ODR: architecture.md §3).
#define OFK_TWR_DECLARE(NS)                                                                              \
  namespace ofk_twr {                                                                                    \
  namespace NS {                                                                                         \
  /* per-node tables of one call (same expressions as the pin's, evaluated once per node) */             \
  void prepare(int nT, const double* pos, const double* disp, const double* ori3, const double* infl,   \
               const double* vel, double* P, double* Vr, double* O3);                                    \
  void prepare(int nT, const float* pos, const double* disp, const double* ori3, const float* infl,     \
               const float* vel, float* P, float* Vr, float* O3);                                        \
  /* host execution space: serial loop, or parallel_for over points when par */                         \
  void run_host(const Tower<double>& t, int n, const double* pts, double* inflow, double* clr, bool par); \
  void run_host(const Tower<float>& t, int n, const float* pts, float* inflow, float* clr, bool par);     \
  /* default execution space; every pointer is in its memory space; clr may be null */                  \
  void run_device(const Tower<double>& t, int n, const double* pts, double* inflow, double* clr);        \
  void run_device(const Tower<float>& t, int n, const float* pts, float* inflow, float* clr);            \
  void skew(int n, double* inflow, const double* xhat);                                                  \
  void skew(int n, float* inflow, const double* xhat);                                                   \
  }                                                                                                      \
  }

OFK_TWR_DECLARE(strict)
OFK_TWR_DECLARE(fast)

// Unit rotor-outputs: what the mode TUs (rotor_outputs_strict.cpp / _fast.cpp, one body: rotor_outputs_body.hpp)
// and the dispatcher (rotor_outputs.cpp) share: the call views of one kernel call. No arithmetic here.
#pragma once

#include <Kokkos_Core.hpp>

namespace ofk_ro {

// One blade of SetOutputsFromBEMT: pointers into memory the executing space can read.
template <class R>
struct BemtArgs {
  int n = 0, bem2D = 0;
  R rho = 0;
  const R *aoa = nullptr, *cl = nullptr, *cd = nullptr, *cm = nullptr, *vrel = nullptr;
  const R *cx = nullptr, *cy = nullptr, *cz = nullptr, *cmx = nullptr, *cmy = nullptr, *cmz = nullptr;
  const R* chord = nullptr;
  const double* oA = nullptr;  // (3,3,n) m%orientationAnnulus(:,:,:,k)
  const double* O = nullptr;   // (3,3,n) u%BladeMotion(k)%Orientation
  R *M = nullptr, *X = nullptr, *Y = nullptr, *Z = nullptr, *Mx = nullptr, *My = nullptr, *Mz = nullptr;
  R *yF = nullptr, *yM = nullptr;  // (3,n)
};

// One wing of SetOutputsFromFVW (load assembly).
template <class R>
struct FvwArgs {
  int n = 0, mhk = 0;
  R rho = 0;
  const R *cl = nullptr, *cd = nullptr, *cm = nullptr, *phi = nullptr, *vrel = nullptr, *chord = nullptr;
  const double* oA = nullptr;
  const R *bF = nullptr, *bM = nullptr, *FI = nullptr, *FA = nullptr, *MA = nullptr;  // (3,n), mhk only
  R *Cx = nullptr, *Cy = nullptr, *X = nullptr, *Y = nullptr, *Z = nullptr, *Mx = nullptr, *My = nullptr;
  R *Mz = nullptr, *M = nullptr, *yF = nullptr, *yM = nullptr;
};

// The tower (ADTwr_CalcOutput, noVIV).
template <class R>
struct TwrArgs {
  int n = 0;
  R rho = 0;
  const R *inflow = nullptr, *tv = nullptr;  // (3,n)
  const double* O = nullptr;                 // (3,3,n)
  const R *cd = nullptr, *diam = nullptr;
  R *W = nullptr, *Xt = nullptr, *Yt = nullptr, *yF = nullptr, *yM = nullptr;
};

}  // namespace ofk_ro

// One declaration set per mode namespace (ODR: architecture.md §3). *_host: serial loops (no Kokkos);
// *_device: parallel_for on Kokkos::DefaultExecutionSpace, every pointer in its memory space.
#define OFK_RO_DECLARE_R(NS, R)                                                                                  \
  namespace ofk_ro {                                                                                             \
  namespace NS {                                                                                                 \
  void bemt_host(const BemtArgs<R>& a);                                                                          \
  void bemt_device(const BemtArgs<R>& a);                                                                        \
  void fvw_host(const FvwArgs<R>& a);                                                                            \
  void fvw_device(const FvwArgs<R>& a);                                                                          \
  void twr_host(const TwrArgs<R>& a);                                                                            \
  void twr_device(const TwrArgs<R>& a);                                                                          \
  void nacdrag(int libFma, const R* inflow, const R* tv, const double* O, const R* c, const R* area, const R* cd, \
               const R* ac, R* yF, R* yM, R* dragF, R* dragM, R* Fi, R* Mi);                                     \
  int cavit(int n, const R* vrel, const R* cpmin, const R* pos, const double* disp, const R* c, int* warn,       \
            R* sig, R* sigCrit);                                                                                 \
  }                                                                                                              \
  }

OFK_RO_DECLARE_R(strict, double)
OFK_RO_DECLARE_R(strict, float)
OFK_RO_DECLARE_R(fast, double)
OFK_RO_DECLARE_R(fast, float)

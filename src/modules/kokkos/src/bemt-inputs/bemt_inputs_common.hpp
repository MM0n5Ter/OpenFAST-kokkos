// Unit bemt-inputs: what the mode TUs (bemt_inputs_strict.cpp / _fast.cpp, one body: bemt_inputs_body.hpp)
// and the dispatcher (bemt_inputs.cpp) share. No arithmetic here.
#pragma once

namespace ofk_bi {
// gemm variants of the LAPACK_gemm('n','t') 3x3 products: 0 BLAS dgemm_ (strict), 1 FMA chain, 2 plain
enum Gemm : int { gemm_blas = 0, gemm_fma = 1, gemm_plain = 2 };
// C(3,3) = A(3,3) * transpose(B(3,3)) through the process's dgemm_ (bemt_inputs.cpp). Same call as
// NWTC_LAPACK.f90 LAPACK_DGEMM('n','t', 1, A, B, 0, C): m = n = k = 3, lda = ldb = ldc = 3.
void blas_gemm_nt(const double* A, const double* B, double* C);
bool blas_available();
}  // namespace ofk_bi

// One declaration set per mode namespace (ODR: architecture.md §3).
#define OFK_BI_DECLARE(NS)                                                                                   \
  namespace ofk_bi {                                                                                         \
  namespace NS {                                                                                             \
  void pitch_azimuth(int gm, int nB, const double* hub, const double* root, double* theta);                  \
  template <class R>                                                                                         \
  void nspt(int gm, int nN, const double* hub, const double* root, const double* bo, double* oa, double* tw, \
            R* toe, R* cant);                                                                                \
  template <class R>                                                                                         \
  void ll(int nN, const double* bo, double* oa, double* tw, R* toe, R* cant);                                \
  template <class R>                                                                                         \
  void rel2hub(int nN, const R* pos, const double* disp, const R* hubPos, const double* hubDisp,             \
               const double* xhat, double* oa, double* rel, double* proj);                                   \
  template <class R>                                                                                         \
  void ttc(int nN, const double* so, const double* rli, double* tw, R* toe, R* cant);                        \
  template <class R>                                                                                         \
  void sect_points(int nN, int nPer, const R* pos, const double* disp, const R* rH, const R* xhat, R psiBwd, \
                   R dpsi, R* sp, R* rA);                                                                    \
  template <class R>                                                                                         \
  void sect_avg(int nNodes, int nPer, const R* v, R w, R* avg);                                              \
  }                                                                                                          \
  }

OFK_BI_DECLARE(strict)
OFK_BI_DECLARE(fast)

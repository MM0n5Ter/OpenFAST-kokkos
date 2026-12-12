// SPDX-License-Identifier: Apache-2.0
#ifndef OPENFAST_AA_SMALL_KERNELS_C_H
#define OPENFAST_AA_SMALL_KERNELS_C_H
#include "TipNoiseC.h"
#ifdef __cplusplus
extern "C" {
#endif
enum AA_SmallOperation {
 AA_LOG10=1, AA_DIRECTH_TE, AA_DIRECTH_LE, AA_DIRECTL, AA_AMIN, AA_AMAX,
 AA_BMIN, AA_BMAX, AA_A0COMP, AA_G5COMP, AA_THICK, AA_GUIDATI, AA_TIPNOIS,
 AA_LE_LOCATION, AA_OBSERVE, AA_BL_INTERP, AA_LBLVS, AA_BLUNT, AA_INFLOW,
 AA_EQUAL_REAL, AA_ISOPARAMETRIC, AA_LOCATE, AA_TWO_NORM, AA_FUSED_SPECTRA
};
// Synchronous FP64 host-array boundary. Rows are contiguous; matrices within a
// row use Fortran column-major order. See small_batch/contract.md for each row.
// Status codes and process-scoped runtime are shared with TipNoiseC.h.
// No caller output is written on failure. Sequential host calls are supported.
int aa_small_evaluate_f64(int32_t operation, int32_t cases, int32_t input_width,
 const double *inputs, int32_t bands, const double *frequencies,
 int32_t output_width, double *outputs, char *message, size_t capacity);
int32_t aa_small_output_width(int32_t operation, int32_t bands);
#ifdef __cplusplus
}
#endif
#endif

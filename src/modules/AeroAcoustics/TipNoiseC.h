/* SPDX-License-Identifier: Apache-2.0 */
#ifndef OPENFAST_AEROACOUSTICS_TIP_NOISE_C_H
#define OPENFAST_AEROACOUSTICS_TIP_NOISE_C_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Angles are degrees, lengths are meters, and speeds are meters per second. */
typedef struct AA_TipNoiseInputF64 {
    double alpha_deg;
    double alpha_ratio;
    double chord;
    double velocity;
    double theta_deg;
    double phi_deg;
    double distance;
    double sound_speed;
    int32_t round_tip;
} AA_TipNoiseInputF64;

enum AA_TipNoiseStatus {
    AA_TIPNOIS_SUCCESS = 0,
    AA_TIPNOIS_INVALID_ARGUMENT = 1,
    AA_TIPNOIS_NOT_INITIALIZED = 2,
    AA_TIPNOIS_RUNTIME_ERROR = 3,
    AA_TIPNOIS_NONFINITE_RESULT = 4
};

size_t aa_tipnois_input_size_f64(void);
int aa_tipnois_runtime_initialize(char *message, size_t capacity);
int aa_tipnois_runtime_finalize(char *message, size_t capacity);

/* output[case_index * frequency_count + frequency_index], synchronous return.
 * Frequencies are caller-provided positive Hz values. On error, output is unchanged.
 * The caller supplies buffers large enough for every declared element.
 * Calls to the runtime and evaluator are sequential in this initial API contract.
 */
int aa_tipnois_evaluate_f64(int32_t case_count, const AA_TipNoiseInputF64 *inputs,
                          int32_t frequency_count, const double *frequencies,
                          double *output, char *message, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif

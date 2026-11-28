// Double-precision, non-TEST_THEORY Kelvin chain in ComputeKelvinChain on pin 12fa3fc.
// Field order is shared with the BIND(C) records in the UnsteadyAero overlay.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  double dt;
  double mach, pi, speed, chord, sound_speed, alpha;
  double c_nalpha, filtcutoff, alpha0, a1, b1, a2, b2, a5, b5, t_f0, t_p;
  double sigma1, sigma1c, sigma1m;
  double alpha_filt_minus1, kalpha_f_minus1, q_minus1, q_f_minus1, kq_f_minus1;
  double kprime_alpha_minus1, kprime_q_minus1, x1_minus1, x2_minus1, x3_minus1, x4_minus1;
  double k3prime_q_minus1, kprimeprime_q_minus1, cn_pot_minus1, dp_minus1;
  // On the first step, the caller evaluates low_pass*alpha + (1-low_pass)*alpha
  // with the Fortran build's own contraction settings. Its last bit selects a stall branch.
  double initial_alpha_filtered;
  int first_pass, shed, gonzalez, minnema;
} UaAttachedInput;

typedef struct {
  double c_nalpha_circ, ds, alpha_filt_cur, dalpha0, q_cur, q_f_cur, kalpha_f, kq, kq_f;
  double k_alpha, k_q, t_alpha, t_q, t_f, t_fc, t_fm;
  double kprime_alpha, cn_alpha_nc, kprime_q, cn_q_nc, cn_alpha_q_nc;
  double x1, x2, alpha_e, cn_alpha_q_circ, x3, x4, cn_q_circ;
  double k3prime_q, cm_q_circ, cn_pot, kprimeprime_q, cm_q_nc, cc_pot, dp, cn_prime, alpha_f;
} UaAttachedOutput;

// Host pointers throughout. Records within a call represent independent blade stations.
// device=0: synchronous host computation, including a serial one-station AeroDyn call.
// device=1: one parallel_for on the default Kokkos execution space, with a copy at each end.
// Returns 0 on success, 1 on an invalid buffer/count/mode, 2 on runtime failure.
const char* ofk_ua_batch_backend();
int ofk_ua_attached_flow(int n, const UaAttachedInput* input, UaAttachedOutput* output, int device);

#ifdef __cplusplus
}
#endif

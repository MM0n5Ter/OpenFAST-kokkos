// Kelvin-chain vortex load, discrete separation state, and conversion to final coefficients.
// The Fortran shim supplies the host AirfoilInfo lookups. Buffer conventions match attached_flow.hpp.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  double ds, t_f, t_fc, t_fm, fprime, fprime_c, sin_alpha_f, cos_alpha_f;
  double cl, cd, cd0, cm, cm0;
  double df_minus1, fprime_minus1, df_c_minus1, fprime_c_minus1, df_m_minus1, fprime_m_minus1;
  int first_pass, lookup, gonzalez, normal_only;
} UaSeparationInput;

typedef struct {
  double df, fprimeprime, df_c, fprimeprime_c, fprime_c, fprime_m, df_m, fprimeprime_m;
} UaSeparationOutput;

int ofk_ua_separation(int n, const UaSeparationInput* input, UaSeparationOutput* output, int device);

typedef struct {
  double fprimeprime, cn_alpha_q_nc, cn_q_circ, cn_alpha_q_circ, c_nalpha_circ, alpha_e, cn_fs_static;
  double ds, t_f, dalphaf_minus1, alpha_f, alphaf_minus1, t_v0, sigma3, tau_v, t_vl;
  double kalpha_f, dalpha0, cn_v_minus1, c_v_minus1;
  int first_pass, gonzalez, minnema;
} UaVortexInput;

typedef struct {
  double cn_fs, dalphaf, c_v, t_v, cn_v;
} UaVortexOutput;

typedef struct {
  double ds, fprimeprime, st_sh, cn_prime, cn1, cn2, cn_prime_minus1, fprimeprime_minus1;
  double tau_v, t_vl, kalpha_f, kq_f, dalpha0, tau_min;
  int gonzalez;
} UaDiscreteInput;

typedef struct {
  double sigma1, sigma3, t_sh, tau_v;
  int lesf, tesf, vrtx;
} UaDiscreteOutput;

typedef struct {
  double tau_v, cn_fs, cn_v, eta_e, cc_pot, fprimeprime_c, gonzalez_factor, alpha_e, t_vl;
  double cos_alpha, sin_alpha, cd0, cn_alpha_nc, cm_q_circ, cm_q_nc, cm_static, cm0, fprimeprime_m;
  double alpha_f, alpha0, moment_epsilon, x_cp_bar, pi;
  int gonzalez, lookup, has_cm;
} UaLoadInput;

typedef struct {
  double cl, cd, cm, cn, cc, cm_alpha_nc, cm_v, alpha_f;
} UaLoadOutput;

int ofk_ua_vortex(int n, const UaVortexInput* input, UaVortexOutput* output, int device);
int ofk_ua_discrete(int n, const UaDiscreteInput* input, UaDiscreteOutput* output, int device);
int ofk_ua_loads(int n, const UaLoadInput* input, UaLoadOutput* output, int device);
#ifdef __cplusplus
}
#endif

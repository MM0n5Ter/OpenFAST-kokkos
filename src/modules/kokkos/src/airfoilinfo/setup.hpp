// SPDX-License-Identifier: Apache-2.0
#pragma once

// Field order matches the local bind(C) records in CalculateUACoeffs.
// A set default flag means that the input file asked AFI to derive that field.
struct AfiSetupParameters {
  double alpha0, alpha1, alpha2, eta_e, C_nalpha, C_lalpha;
  double T_f0, T_V0, T_p, T_VL, b1, b2, b5, A1, A2, A5;
  double S1, S2, S3, S4, Cn1, Cn2, St_sh, Cd0, Cm0;
  double k0, k1, k2, k3, k1_hat, x_cp_bar, UACutout, UACutout_delta;
  double filtCutOff, alphaUpper, alphaLower, UACutout_blend;
  double c_alphaLower, c_alphaUpper, alpha0ReverseFlow;
  double alphaBreakUpper, CnBreakUpper, alphaBreakLower, CnBreakLower;
};

struct AfiSetupDefaults {
  int alpha0, alpha1, alpha2, eta_e, C_nalpha, C_lalpha;
  int T_f0, T_V0, T_p, T_VL, b1, b2, b5, A1, A2, A5;
  int S1, S2, S3, S4, Cn1, Cn2, St_sh, Cd0, Cm0;
  int k0, k1, k2, k3, k1_hat, x_cp_bar, UACutout, UACutout_delta;
  int filtCutOff, alphaUpper, alphaLower;
};

// AFI owns the buffers. The coefficient matrix and column numbers are Fortran
// order, and the four scratch columns are local to this initialization call.
extern "C" void ofk_afi_setup(int n, const double* alpha, double* coefs,
                             int cl, int cd, int cm, int first_ua,
                             int lift_model, int full_circle,
                             double d2r, double r2d, double half_pi, double two_pi,
                             AfiSetupParameters* parameters, const AfiSetupDefaults* defaults,
                             double* scratch) noexcept;

// Model 7 solver records. Field order matches the private C-interoperable Fortran types.
#pragma once

struct UaBvInput {
  double alpha, rate, thickness, alpha0, stall_pos, stall_neg;
  int active_lift, active_drag;
};
struct UaBvOutput {
  double alpha_lift, lag_drag, alpha_drag, gamma_lift, gamma_drag, transition, delta_neg, delta_pos;
  int next_lift, next_drag;
};

extern "C" int ofk_ua_boeing_vertol(int n, const UaBvInput* input, UaBvOutput* output, int device);

struct UaBvRateInput {
  double alpha, previous_alpha, previous_rate, dt, speed, chord, cutoff, pi;
  int first_pass, filter_alpha;
};
struct UaBvRateOutput { double filtered_alpha, rate; };

struct UaBvLoadsInput {
  double cl_local, cd, cm_quarter, cl_half, cl_three_quarter;
  double alpha0, alpha_lift, alpha_three_quarter, cos_half, sin_half;
  int active_lift;
};
struct UaBvLoadsOutput { double cl, cd, cm, cn, cc; };

extern "C" int ofk_ua_bv_rate(int n, const UaBvRateInput* input, UaBvRateOutput* output, int device);
extern "C" int ofk_ua_bv_loads(int n, const UaBvLoadsInput* input, UaBvLoadsOutput* output, int device);

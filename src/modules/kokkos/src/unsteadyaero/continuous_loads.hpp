// Continuous-model coefficient calculation using the results of the pinned AFI lookup.
#pragma once

struct UaContinuousLoadsInput {
  double x4, x5, tu_omega, sin_alpha, cos_alpha, sin_alpha_e, cos_alpha_e, angle_lift, angle_drag;
  double lift_slope, cl, cd, cm, cd0, attached, separate, separation_static;
  double pi, half_pi, vortex_age, tu, vortex_time;
  int model, have_cm;
};
struct UaContinuousLoadsOutput {
  double cl, cd, cm, cn, cc, attached;
};
extern "C" int ofk_ua_continuous_loads(int n, const UaContinuousLoadsInput* input,
                                        UaContinuousLoadsOutput* output, int device);

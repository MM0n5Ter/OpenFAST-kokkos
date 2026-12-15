// C representation of UA_CalcContStateDeriv's numerical inputs after airfoil lookup.
// Angles are radians. time constants include the pin's Tu scaling.
#pragma once
struct UaContinuousInput {
  double state[5], alpha34[2], a[2], b[2];
  double tu, tu_omega, omega, chord, speed, u_dot, pi, two_pi;
  double alpha_e, alpha0, cl_alpha, separation, attached, tp, tf, tv;
  // Coordinates in increasing angle: break lower, lower, upper, break upper.
  double angles[4], coefficients[4];
  int model, shed, vortex;
};
struct UaContinuousOutput { double derivative[5]; };
extern "C" int ofk_ua_continuous_rhs(int count, const UaContinuousInput* inputs,
                                    UaContinuousOutput* outputs, int device);

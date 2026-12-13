#include "dbemt_discrete.hpp"

using ofk::dbemt::advance;

namespace {

template <typename Real>
void derivative(Real tau1inv, Real tau2inv, Real k_oye, const Real* quasi_steady,
                const double* intermediate, const double* induced,
                double* intermediate_derivative, double* induced_derivative) {
  for (int component = 0; component < 2; ++component) {
    intermediate_derivative[component] =
        -tau1inv * intermediate[component] + (Real{1} - k_oye) * tau1inv * quasi_steady[component];
    induced_derivative[component] =
        tau2inv * intermediate[component] - tau2inv * induced[component]
        + k_oye * tau2inv * quasi_steady[component];
  }
}

template <typename Real>
Real variable_time_constant(Real axial, Real wind, Real radius, Real axial_scale, Real radius_scale, Real cap) {
  const Real denominator = (Real{1} - axial_scale * axial) * wind;
  const Real tau1 = radius_scale * radius / denominator;
  return tau1 > cap ? cap : tau1;
}

template <typename Real>
void local_time_constant(Real span, Real tau1, Real intercept, Real slope, Real* tau2, Real* ratio) {
  const Real span_squared = span * span;
  *ratio = intercept - slope * span_squared;
  *tau2 = *ratio * tau1;
}

}  // namespace

extern "C" void ofk_dbemt_step_r4(double dt, float tau1, float tau2, float k_tau, float k_oye,
                                  double decay1, double decay2, const float* current,
                                  const float* future, double* intermediate, double* induced) {
  advance(dt, tau1, tau2, k_tau, k_oye, decay1, decay2, current, future, intermediate, induced);
}

extern "C" void ofk_dbemt_step_r8(double dt, double tau1, double tau2, double k_tau, double k_oye,
                                  double decay1, double decay2, const double* current,
                                  const double* future, double* intermediate, double* induced) {
  advance(dt, tau1, tau2, k_tau, k_oye, decay1, decay2, current, future, intermediate, induced);
}

extern "C" void ofk_dbemt_derivative_r4(float tau1inv, float tau2inv, float k_oye,
                                        const float* quasi_steady, const double* intermediate,
                                        const double* induced, double* intermediate_derivative,
                                        double* induced_derivative) {
  derivative(tau1inv, tau2inv, k_oye, quasi_steady, intermediate, induced,
             intermediate_derivative, induced_derivative);
}

extern "C" void ofk_dbemt_derivative_r8(double tau1inv, double tau2inv, double k_oye,
                                        const double* quasi_steady, const double* intermediate,
                                        const double* induced, double* intermediate_derivative,
                                        double* induced_derivative) {
  derivative(tau1inv, tau2inv, k_oye, quasi_steady, intermediate, induced,
             intermediate_derivative, induced_derivative);
}

extern "C" void ofk_dbemt_rk_stage(double dt, double fraction,
                                     const double* initial, const double* initial_reduced,
                                     double* derivative, double* derivative_reduced,
                                     double* stage, double* stage_reduced) {
  for (int component = 0; component < 2; ++component) {
    derivative[component] = dt * derivative[component];
    derivative_reduced[component] = dt * derivative_reduced[component];
    stage[component] = initial[component] + fraction * derivative[component];
    stage_reduced[component] = initial_reduced[component] + fraction * derivative_reduced[component];
  }
}

static void finish_rk4(double* state, double dt, const double* k1, const double* k2,
                               const double* k3, const double* k4) {
  for (int component = 0; component < 2; ++component) {
    state[component] += (k1[component] + 2.0 * k2[component] + 2.0 * k3[component] + dt * k4[component]) / 6.0;
  }
}

extern "C" void ofk_dbemt_rk4(double* state, double* reduced, double dt,
                               const double* k1, const double* k2, const double* k3, const double* k4,
                               const double* r1, const double* r2, const double* r3, const double* r4) {
  finish_rk4(state, dt, k1, k2, k3, k4);
  finish_rk4(reduced, dt, r1, r2, r3, r4);
}

static void predict(double* state, double dt, const double* f1, const double* f2,
                               const double* f3, const double* f4) {
  const double scale = dt / 24.0;
  for (int component = 0; component < 2; ++component) {
    state[component] += scale * (55.0 * f1[component] - 59.0 * f2[component]
                                + 37.0 * f3[component] - 9.0 * f4[component]);
  }
}

static void correct(double* state, const double* initial, double dt, const double* predicted,
                               const double* f1, const double* f2, const double* f3) {
  const double scale = dt / 24.0;
  for (int component = 0; component < 2; ++component) {
    state[component] = initial[component] + scale * (9.0 * predicted[component] + 19.0 * f1[component]
                                                    - 5.0 * f2[component] + f3[component]);
  }
}

extern "C" void ofk_dbemt_ab4(double* state, double* reduced, double dt,
                               const double* f1, const double* f2, const double* f3, const double* f4,
                               const double* r1, const double* r2, const double* r3, const double* r4) {
  predict(state, dt, f1, f2, f3, f4);
  predict(reduced, dt, r1, r2, r3, r4);
}

extern "C" void ofk_dbemt_am4(double* state, double* reduced, const double* initial,
                               const double* initial_reduced, double dt, const double* predicted,
                               const double* predicted_reduced, const double* f1, const double* f2,
                               const double* f3, const double* r1, const double* r2, const double* r3) {
  correct(state, initial, dt, predicted, f1, f2, f3);
  correct(reduced, initial_reduced, dt, predicted_reduced, r1, r2, r3);
}

extern "C" float ofk_dbemt_tau1_r4(float axial, float wind, float radius, float axial_scale,
                                   float radius_scale, float cap) {
  return variable_time_constant(axial, wind, radius, axial_scale, radius_scale, cap);
}

extern "C" double ofk_dbemt_tau1_r8(double axial, double wind, double radius, double axial_scale,
                                    double radius_scale, double cap) {
  return variable_time_constant(axial, wind, radius, axial_scale, radius_scale, cap);
}

extern "C" void ofk_dbemt_tau2_r4(float span, float tau1, float intercept, float slope,
                                   float* tau2, float* ratio) {
  local_time_constant(span, tau1, intercept, slope, tau2, ratio);
}

extern "C" void ofk_dbemt_tau2_r8(double span, double tau1, double intercept, double slope,
                                   double* tau2, double* ratio) {
  local_time_constant(span, tau1, intercept, slope, tau2, ratio);
}

extern "C" void ofk_dbemt_shift_history(const double* f1, double* f2, double* f3, double* f4,
                                         const double* r1, double* r2, double* r3, double* r4) {
  for (int component = 0; component < 2; ++component) {
    f4[component] = f3[component];
    f3[component] = f2[component];
    f2[component] = f1[component];
    r4[component] = r3[component];
    r3[component] = r2[component];
    r2[component] = r1[component];
  }
}

namespace {

template <typename Real>
void interpolate_input(double delta, double offset, const Real* first, const Real* second,
                       Real span1, Real span2, Real* result, Real* span) {
  const double a1 = -(offset - delta) / delta;
  const double a2 = offset / delta;
  for (int component = 0; component < 2; ++component) {
    result[component] = a1 * first[component] + a2 * second[component];
  }
  *span = a1 * span1 + a2 * span2;
}

}  // namespace

extern "C" void ofk_dbemt_interp_r4(double delta, double offset, const float* first, const float* second,
                                    float span1, float span2, float* result, float* span) {
  interpolate_input(delta, offset, first, second, span1, span2, result, span);
}

extern "C" void ofk_dbemt_interp_r8(double delta, double offset, const double* first, const double* second,
                                    double span1, double span2, double* result, double* span) {
  interpolate_input(delta, offset, first, second, span1, span2, result, span);
}

#include <limits>
#include <algorithm>
#include <cmath>

namespace {

template <typename Real>
void project(Real cosine, Real sine, bool axial_drag, bool tangential_drag,
             Real lift, Real drag, Real* axial, Real* tangential) {
  *axial = axial_drag ? lift * cosine + drag * sine : lift * cosine;
  *tangential = tangential_drag ? lift * sine - drag * cosine : lift * sine;
}

template <typename Real>
void relative_components(Real axial, Real tangential, Real vx, Real vy,
                         Real cant_cosine, Real correction, Real* components) {
  components[0] = (vx * cant_cosine + correction) * (Real{1} - axial);
  components[1] = vy * (Real{1} + tangential);
}

template <typename Real>
Real prandtl_factor(Real loss_constant, Real sine, Real scale, bool clamp) {
  Real factor = loss_constant / sine;
  if (clamp) {
    factor = std::max(Real{-1}, factor);
  }
  return scale * std::acos(std::min(Real{1}, std::exp(-factor)));
}

template <typename Real>
Real hub_tip_loss(Real sine, Real hub, Real tip, Real scale,
                  bool hub_enabled, bool tip_enabled, bool clamp) {
  const Real tip_factor = tip_enabled ? prandtl_factor(tip, sine, scale, clamp) : Real{1};
  const Real hub_factor = hub_enabled ? prandtl_factor(hub, sine, scale, clamp) : Real{1};
  return tip_factor * hub_factor;
}

}  // namespace

extern "C" void ofk_bemt_project_r4(float cosine, float sine, bool axial_drag, bool tangential_drag,
                                     float lift, float drag, float* axial, float* tangential) {
  project(cosine, sine, axial_drag, tangential_drag, lift, drag, axial, tangential);
}

extern "C" void ofk_bemt_project_r8(double cosine, double sine, bool axial_drag, bool tangential_drag,
                                     double lift, double drag, double* axial, double* tangential) {
  project(cosine, sine, axial_drag, tangential_drag, lift, drag, axial, tangential);
}

extern "C" void ofk_bemt_relative_r4(float axial, float tangential, float vx, float vy,
                                      float cant_cosine, float correction, float* components) {
  relative_components(axial, tangential, vx, vy, cant_cosine, correction, components);
}

extern "C" void ofk_bemt_relative_r8(double axial, double tangential, double vx, double vy,
                                      double cant_cosine, double correction, double* components) {
  relative_components(axial, tangential, vx, vy, cant_cosine, correction, components);
}

extern "C" float ofk_bemt_loss_r4(float sine, float hub, float tip, float scale,
                                  bool hub_enabled, bool tip_enabled, bool clamp) {
  return hub_tip_loss(sine, hub, tip, scale, hub_enabled, tip_enabled, clamp);
}

extern "C" double ofk_bemt_loss_r8(double sine, double hub, double tip, double scale,
                                   bool hub_enabled, bool tip_enabled, bool clamp) {
  return hub_tip_loss(sine, hub, tip, scale, hub_enabled, tip_enabled, clamp);
}

namespace {

template <typename Real>
double tangential_ratio(double h, double sigma, Real ct, Real loss, double sine, double cosine,
                        double correction, double yaw_tan, double axial, bool momentum) {
  // Form 4*F in the original ReKi precision before multiplying by the R8Ki factors.
  const double ratio = h * sigma * ct / (Real{4} * loss * sine * cosine) * correction;
  if (!momentum) {
    return ratio;
  }
  const double yaw_ratio = yaw_tan / (1.0 - axial);
  return ratio / std::sqrt(1.0 + yaw_ratio * yaw_ratio);
}

}  // namespace

extern "C" double ofk_bemt_kp_r4(double h, double sigma, float ct, float loss,
                                  double sine, double cosine, double correction,
                                  double yaw_tan, double axial, bool momentum) {
  return tangential_ratio(h, sigma, ct, loss, sine, cosine, correction, yaw_tan, axial, momentum);
}

extern "C" double ofk_bemt_kp_r8(double h, double sigma, double ct, double loss,
                                  double sine, double cosine, double correction,
                                  double yaw_tan, double axial, bool momentum) {
  return tangential_ratio(h, sigma, ct, loss, sine, cosine, correction, yaw_tan, axial, momentum);
}

static double residual_2d(double sine, double cosine, double lambda,
                                        double a, double k, double kp,
                                        bool momentum, bool axial_limit) {
  if (momentum && axial_limit) {
    return -cosine / lambda * (1.0 - kp);
  }
  const double axial_term = momentum ? sine / (1.0 - a) : sine * (1.0 - k);
  return axial_term - cosine / lambda * (1.0 - kp);
}

extern "C" double ofk_bemt_residual_3d(double sine, double cosine, double vx, double vy,
                                        double a, double ap, bool axial_limit,
                                        bool tangential_limit) {
  if (axial_limit) {
    return -cosine / (vy * (1.0 + ap));
  }
  if (tangential_limit) {
    return sine / (1.0 - a);
  }
  return sine / (1.0 - a) - vx / vy * cosine / (1.0 + ap);
}

namespace {

template <typename Real>
double axial_induction_2d(double k, Real loss, double limit, bool momentum, bool singular) {
  if (!momentum) {
    return singular ? limit : k / (k - 1.0);
  }
  if (k <= Real{2} / Real{3}) {
    return singular ? -std::copysign(limit, 1.0 + k) : k / (1.0 + k);
  }

  // The upstream Buhl correction rounds these intermediates to ReKi.
  const Real temp = Real{2} * loss * k;
  const Real g1 = temp - (Real{10} / Real{9} - loss);
  const Real g2 = temp - (Real{4} / Real{3} - loss) * loss;
  const Real g3 = temp - (Real{25} / Real{9} - Real{2} * loss);
  if (std::abs(g3) < static_cast<Real>(1e-6)) {
    return Real{1} - Real{0.5} / std::sqrt(g2);
  }
  return (g1 - std::sqrt(std::abs(g2))) / g3;
}

}  // namespace

namespace {

bool equal_reals(double left, double right) {
  constexpr double tolerance = 50.0 * std::numeric_limits<double>::epsilon();
  return std::abs(left - right) <= std::max(std::abs(left + right), 1.0) * tolerance;
}

template <typename Real>
void induction_2d(double k, Real loss, double limit, double sigma, Real ct, double sine, double cosine,
                  Real vx, Real vy, bool momentum, bool rotation, double* axial, double* tangential,
                  double* kp, double* residual, bool* valid) {
  const bool singular = equal_reals(k, momentum ? -1.0 : 1.0);
  *axial = axial_induction_2d(k, loss, limit, momentum, singular);
  *valid = momentum ? !(k < -1.0) : !singular && !(k <= 1.0);
  *kp = 0.0;
  *tangential = 0.0;
  if (rotation) {
    if (equal_reals(cosine, 0.0)) {
      *tangential = -1.0;
      *kp = std::copysign(limit, ct * sine) * std::copysign(1.0, static_cast<double>(vx));
    } else {
      *kp = tangential_ratio(1.0, sigma, ct, loss, sine, cosine, 1.0, 0.0, *axial, false);
      if (vx < Real{0}) {
        *kp = -*kp;
      }
      *tangential = equal_reals(*kp, 1.0) ? std::copysign(limit, 1.0 - *kp) : *kp / (1.0 - *kp);
    }
  }
  *residual = residual_2d(sine, cosine, vy / vx, *axial, k, *kp, momentum, equal_reals(*axial, 1.0));
}

}  // namespace

extern "C" void ofk_bemt_induction_2d_r4(double k, float loss, double limit, double sigma, float ct,
                                        double sine, double cosine, float vx, float vy, bool momentum,
                                        bool rotation, double* axial, double* tangential, double* kp,
                                        double* residual, bool* valid) {
  induction_2d(k, loss, limit, sigma, ct, sine, cosine, vx, vy, momentum, rotation,
               axial, tangential, kp, residual, valid);
}

extern "C" void ofk_bemt_induction_2d_r8(double k, double loss, double limit, double sigma, double ct,
                                        double sine, double cosine, double vx, double vy, bool momentum,
                                        bool rotation, double* axial, double* tangential, double* kp,
                                        double* residual, bool* valid) {
  induction_2d(k, loss, limit, sigma, ct, sine, cosine, vx, vy, momentum, rotation,
               axial, tangential, kp, residual, valid);
}

namespace {

template <typename Real>
void prepare_load_3d(int blades, Real chord, Real radius, double two_pi, Real normal, Real loss,
                     double sine, Real slope, Real vx, Real cant_cosine, double cant_cosine_r8,
                     Real correction, double* sigma, double* k, double* vx_corrected,
                     double* k_correction) {
  *sigma = (blades * chord) / (two_pi * radius);
  *k = *sigma * normal / (4.0 * loss * sine * sine) * slope;
  *vx_corrected = vx * cant_cosine + correction;
  *k_correction = 1.0 + correction / (vx * cant_cosine_r8);
  *k *= *k_correction * *k_correction;
}

}  // namespace

extern "C" void ofk_bemt_load_3d_r4(int blades, float chord, float radius, double two_pi, float normal,
                                    float loss, double sine, float slope, float vx, float cant_cosine,
                                    double cant_cosine_r8, float correction, double* sigma, double* k,
                                    double* vx_corrected, double* k_correction) {
  prepare_load_3d(blades, chord, radius, two_pi, normal, loss, sine, slope, vx, cant_cosine,
                  cant_cosine_r8, correction, sigma, k, vx_corrected, k_correction);
}

extern "C" void ofk_bemt_load_3d_r8(int blades, double chord, double radius, double two_pi, double normal,
                                    double loss, double sine, double slope, double vx, double cant_cosine,
                                    double cant_cosine_r8, double correction, double* sigma, double* k,
                                    double* vx_corrected, double* k_correction) {
  prepare_load_3d(blades, chord, radius, two_pi, normal, loss, sine, slope, vx, cant_cosine,
                  cant_cosine_r8, correction, sigma, k, vx_corrected, k_correction);
}

extern "C" double ofk_bemt_axial_3d(double k, double vx_corrected) {
  return vx_corrected > 0.0 ? k / (k + 1.0) : k / (k - 1.0);
}

extern "C" void ofk_bemt_glauert_coefficients(double k, double yaw_tan, double* coefficients) {
  const double yaw_squared = yaw_tan * yaw_tan;
  const double k_squared = k * k;
  const double four_k_squared = 4.0 * k_squared;
  coefficients[0] = -k_squared;
  coefficients[1] = four_k_squared;
  coefficients[2] = 1.0 + yaw_squared - 6.0 * k_squared;
  coefficients[3] = four_k_squared - 2.0;
  coefficients[4] = 1.0 - k_squared;
}

extern "C" void ofk_bemt_empirical(double ac, double loss, double yaw_squared, double thrust_at_one,
                                   bool skew, double* c0, double* c1, double* c2) {
  const double ac_squared = ac * ac;
  const double one_minus_ac = 1.0 - ac;
  double thrust_at_ac;
  double slope_at_ac;
  if (skew) {
    const double skew_velocity = std::sqrt(one_minus_ac * one_minus_ac + yaw_squared);
    thrust_at_ac = 4.0 * loss * ac * skew_velocity;
    slope_at_ac = 4.0 * loss * (1.0 - 3.0 * ac + 2.0 * ac_squared + yaw_squared) / skew_velocity;
    thrust_at_one = std::max(thrust_at_one, thrust_at_ac + slope_at_ac * one_minus_ac + 0.001);
  } else {
    thrust_at_ac = 4.0 * loss * ac * one_minus_ac;
    slope_at_ac = 4.0 * loss * (1.0 - 2.0 * ac);
  }

  const double denominator = ac_squared - 2.0 * ac + 1.0;
  *c0 = (thrust_at_one * ac_squared - 2.0 * thrust_at_ac * ac + thrust_at_ac
         + ac_squared * slope_at_ac - ac * slope_at_ac) / denominator;
  *c1 = (-2.0 * thrust_at_one * ac + 2.0 * thrust_at_ac * ac
         - ac_squared * slope_at_ac + slope_at_ac) / denominator;
  *c2 = (thrust_at_one - thrust_at_ac + ac * slope_at_ac - slope_at_ac) / denominator;
}

extern "C" double ofk_bemt_thrust_quadratic(double y1, double y2, double y3,
                                             bool singular, bool positive_phi) {
  const double root = std::sqrt(y2);
  if (singular) {
    return 1.0 - 1.0 / (2.0 * root);
  }
  return positive_phi ? (y1 - root) / y3 : (y1 + root) / y3;
}

extern "C" void ofk_bemt_thrust_quartic(double a, double c0, double c1, double c2,
                                       double* coefficients) {
  const double squared = a * a;
  coefficients[0] = squared - c0 * c0;
  coefficients[1] = -4.0 * squared - 2.0 * c0 * c1;
  coefficients[2] = 6.0 * squared - 2.0 * c0 * c2 - c1 * c1;
  coefficients[3] = -4.0 * squared - 2.0 * c1 * c2;
  coefficients[4] = squared - c2 * c2;
}

extern "C" double ofk_bemt_thrust_decay(double axial, double loss, double c0, double c1, double c2,
                                         double yaw_tan, bool skew, bool above_one) {
  const double one_minus_axial = 1.0 - axial;
  const double thrust = c0 + c1 * axial + c2 * axial * axial;
  const double numerator = (above_one ? -4.0 : 4.0) * axial * one_minus_axial * loss;
  if (!skew) {
    return numerator / thrust;
  }
  const double yaw_ratio = yaw_tan / one_minus_axial * loss;
  const double tangential_thrust = 4.0 * axial * yaw_tan;
  return numerator * std::sqrt(1.0 + yaw_ratio * yaw_ratio)
         / std::sqrt(thrust * thrust + tangential_thrust * tangential_thrust);
}

extern "C" double ofk_bemt_select_thrust(double first, double second, bool forward) {
  return !forward || first < 0.0 || second < 1.0 ? second : first;
}

extern "C" double ofk_bemt_select_glauert(double first, double second, bool forward) {
  if (!forward) {
    return std::min(first, second);
  }
  return first < 0.0 ? second : first;
}

namespace {

template <typename Real>
void brent_step(Real a, Real b, Real c, Real fa, Real fb, Real fc, Real m, Real tolerance,
                Real* previous, Real* distance, int* kind) {
  if (!(std::abs(*previous) >= tolerance && std::abs(fa) > std::abs(fb))) {
    *previous = m;
    *distance = m;
    *kind = 0;
    return;
  }

  const Real ratio = fb / fa;
  Real numerator;
  Real denominator;
  if (a != c) {
    const Real q = fa / fc;
    const Real r = fb / fc;
    numerator = ratio * (Real{2} * m * q * (q - r) - (b - a) * (r - Real{1}));
    denominator = (q - Real{1}) * (r - Real{1}) * (ratio - Real{1});
    *kind = 1;
  } else {
    numerator = Real{2} * m * ratio;
    denominator = Real{1} - ratio;
    *kind = 2;
  }
  if (numerator <= Real{0}) {
    numerator = -numerator;
  } else {
    denominator = -denominator;
  }

  const Real old_previous = *previous;
  *previous = *distance;
  if (Real{2} * numerator >= Real{3} * m * denominator - std::abs(tolerance * denominator)
      || numerator >= std::abs(Real{0.5} * old_previous * denominator)) {
    *previous = m;
    *distance = m;
    *kind = 3;
  } else {
    *distance = numerator / denominator;
  }
}

}  // namespace

extern "C" void ofk_brent_step_r4(float a, float b, float c, float fa, float fb, float fc,
                                   float m, float tol, float* e, float* d, float* next_b, int* kind) {
  brent_step(a, b, c, fa, fb, fc, m, tol, e, d, kind);
  *next_b = std::abs(*d) <= tol ? (m > 0 ? b + tol : b - tol) : b + *d;
}

extern "C" void ofk_brent_step_r8(double a, double b, double c, double fa, double fb, double fc,
                                   double m, double tol, double* e, double* d, double* next_b, int* kind) {
  brent_step(a, b, c, fa, fb, fc, m, tol, e, d, kind);
  *next_b = std::abs(*d) <= tol ? (m > 0 ? b + tol : b - tol) : b + *d;
}

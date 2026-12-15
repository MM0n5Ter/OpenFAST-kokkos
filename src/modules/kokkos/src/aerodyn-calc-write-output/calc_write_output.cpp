#include <cmath>

namespace {

template <typename Real>
void flow(Real density, Real speed, Real sound_speed, Real chord, Real viscosity,
          Real wake_reynolds, bool from_wake, Real* out) {
  out[0] = (Real{0.5} * density) * (speed * speed);
  const Real reynolds = from_wake ? wake_reynolds : chord * speed / viscosity;
  out[1] = reynolds / Real{1000000};
  out[2] = speed / sound_speed;
}

template <typename Real>
void section(Real cx, Real cy, Real cl, Real x, Real y, Real cp, Real sp, Real ct,
             Real st, Real chord, Real speed, bool reconstruct_lift_drag, Real* out) {
  out[0] = reconstruct_lift_drag ? cx * cp + cy * sp : Real{0};
  out[1] = reconstruct_lift_drag ? cx * sp - cy * cp : Real{0};
  out[2] = cx * ct + cy * st;
  out[3] = -cx * st + cy * ct;
  out[4] = x * cp - y * sp;
  out[5] = x * sp + y * cp;
  out[6] = x * ct - y * st;
  out[7] = -x * st - y * ct;
  out[8] = ((Real{0.5} * chord) * speed) * cl;
}

template <typename Real>
void rotor_coefficients(Real axial, Real limit, int blades, Real density, Real area,
                        Real radius, Real power, Real torque, Real thrust, Real* out) {
  if (std::abs(axial) < limit || blades == 0) {
    out[0] = out[1] = out[2] = Real{0};
    return;
  }
  const Real denom = ((Real{0.5} * density) * area) * (axial * axial);
  out[0] = power / (denom * axial);
  out[1] = torque / (denom * radius);
  out[2] = thrust / denom;
}

}  // namespace

#define OFK_WRITE_OUTPUT_ABI(suffix, Real)                                                \
  extern "C" void ofk_output_flow_##suffix(                                                \
      Real density, Real speed, Real sound_speed, Real chord, Real viscosity,               \
      Real wake_reynolds, int from_wake, Real* out) {                                       \
    flow(density, speed, sound_speed, chord, viscosity, wake_reynolds, from_wake != 0, out); \
  }                                                                                       \
  extern "C" void ofk_output_section_##suffix(                                             \
      Real cx, Real cy, Real cl, Real x, Real y, Real cp, Real sp, Real ct, Real st,           \
      Real chord, Real speed, int reconstruct, Real* out) {                                \
    section(cx, cy, cl, x, y, cp, sp, ct, st, chord, speed, reconstruct != 0, out);          \
  }                                                                                       \
  extern "C" void ofk_output_rotor_coefficients_##suffix(                                  \
      Real axial, Real limit, int blades, Real density, Real area, Real radius,              \
      Real power, Real torque, Real thrust, Real* out) {                                   \
    rotor_coefficients(axial, limit, blades, density, area, radius, power, torque, thrust,  \
                       out);                                                              \
  }

OFK_WRITE_OUTPUT_ABI(r4, float)
OFK_WRITE_OUTPUT_ABI(r8, double)

#undef OFK_WRITE_OUTPUT_ABI

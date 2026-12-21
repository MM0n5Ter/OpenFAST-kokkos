#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

// MATMUL computes in R8Ki. Its result is assigned to a ReKi temporary
// before the power multiplication, including when ReKi is float.
template <typename Real>
Real hub_component(const double* dcm, const Real* vector, int row) noexcept {
  double sum = 0;
  for (int col = 0; col < 3; ++col) sum += dcm[3 * col + row] * vector[col];
  return static_cast<Real>(sum);
}

// Orientation stays R8Ki through both products, including in R4 builds.
template <typename Real>
void rotate_loads(const double* dcm, const Real* force, const Real* moment,
                  Real* local_force, Real* local_moment) noexcept {
  for (int row = 0; row < 3; ++row) {
    double f = 0, m = 0;
    for (int col = 0; col < 3; ++col) {
      const double axis = dcm[row + 3 * col];
      f += axis * force[col];
      m += axis * moment[col];
    }
    local_force[row] = static_cast<Real>(f);
    local_moment[row] = static_cast<Real>(m);
  }
}

// rLocal(node, blade) can have extra rows after the active stations.
template <typename Real>
Real bemt_radius(int nodes, int blades, std::size_t stride, const Real* radii) noexcept {
  // Independent maxima expose SIMD without relaxing floating-point flags.
  // A zero floor on each lane keeps signed zero ties at positive zero.
  Real lanes[4] = {};
  Real maximum = 0;
  for (int blade = 0; blade < blades; ++blade) {
    const Real* column = radii + stride * blade;
    int node = 0;
    for (; node <= nodes - 4; node += 4) {
      for (int lane = 0; lane < 4; ++lane)
        lanes[lane] = std::max(lanes[lane], column[node + lane]);
    }
    for (; node < nodes; ++node)
      maximum = std::max(maximum, column[node]);
  }
  for (Real value : lanes) maximum = std::max(maximum, value);
  return maximum;
}

// Row one of Orientation is R8Ki even when the velocity is R4.
template <typename Real>
Real rotor_speed(const Real* velocity, const double* orientation) noexcept {
  double sum = 0;
  for (int i = 0; i < 3; ++i) sum += velocity[i] * orientation[3 * i];
  return static_cast<Real>(sum);
}

template <typename Real>
Real rotor_skew(const Real* velocity, Real axial, Real tolerance) noexcept {
  Real sum = 0;
  for (int i = 0; i < 3; ++i) sum += velocity[i] * velocity[i];
  const Real norm = std::sqrt(sum);
  if (norm <= std::max(norm, Real{1}) * tolerance) return Real{0};
  return std::acos(std::clamp(axial / norm, Real{-1}, Real{1}));
}

// The caller narrows the two disk axes to ReKi and passes the maximum
// from preceding blades. Position stores one XYZ column per station.
template <typename Real>
Real blade_max_radius(int nodes, const Real* position, const Real* hub,
                      const Real* y, const Real* z, Real maximum) noexcept {
  for (int i = 0; i < nodes; ++i, position += 3) {
    const Real dx = position[0] - hub[0];
    const Real dy = position[1] - hub[1];
    const Real dz = position[2] - hub[2];
    const Real ry = dx * y[0] + dy * y[1] + dz * y[2];
    const Real rz = dx * z[0] + dy * z[1] + dz * z[2];
    const Real radius = std::sqrt(ry * ry + rz * rz);
    if (radius > maximum) maximum = radius;
  }
  return maximum;
}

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

// Local products round in ReKi before the row-vector times matrix product.
template <typename Real>
void induced_velocity(int n, const double* dcm, const Real* vx, const Real* vy,
                      const Real* axial, const Real* tangent, Real* global) noexcept {
  for (int j = 0; j < n; ++j) {
    const Real local[3] = {-vx[j] * axial[j], vy[j] * tangent[j], Real{0}};
    for (int col = 0; col < 3; ++col) {
      double sum = 0;
      for (int row = 0; row < 3; ++row) sum += local[row] * dcm[3 * col + row];
      global[col] = static_cast<Real>(sum);
    }
    dcm += 9;
    global += 3;
  }
}

template <typename Real>
void section_kinematics(Real vx, Real vy, Real axial, Real tangent, Real theta, Real phi,
                        Real wake_alpha, bool from_wake, Real pi, Real turn, Real deg,
                        Real* out) noexcept {
  Real alpha = wake_alpha;
  if (!from_wake) {
    // NWTC MPi2Pi uses positive MODULO and maps both half turns to +pi.
    alpha = std::fmod(phi - theta, turn);
    if (alpha < 0) alpha += turn;
    if (alpha == 0) alpha = Real{0};
    if (alpha > pi) alpha -= turn;
  }
  out[0] = -vx * axial;
  out[1] = vy * tangent;
  out[2] = alpha * deg;
  out[3] = theta * deg;
  out[4] = phi * deg;
}

template <typename Real>
void rotor_summary(Real speed, Real radius, Real torque, Real axial, Real rpm_factor,
                   Real pi, bool compute_tsr, Real* out) noexcept {
  out[0] = speed * rpm_factor;
  out[1] = pi * (radius * radius);
  out[2] = speed * torque;
  out[3] = compute_tsr ? speed * radius / axial : Real{0};
}

template <typename Real>
void output_angles(int azimuths, int count, Real deg, Real* values) noexcept {
  for (int i = 0; i < azimuths; ++i) {
    // Fortran MODULO with a positive divisor returns positive zero.
    Real angle = std::fmod(values[i] * deg, Real{360});
    if (angle < 0) angle += Real{360};
    values[i] = angle == 0 ? Real{0} : angle;
  }
  for (int i = azimuths; i < count; ++i) values[i] *= deg;
}

template <typename Real>
void node_clearance(int count, const int* nodes, const int* channels, Real* all_out,
                    const Real* primary, const Real* secondary) noexcept {
  for (int i = 0; i < count; ++i) {
    const int node = nodes[i] - 1;  // BlOutNd is one-based, AllOuts starts at zero.
    const Real value = primary[node];
    // The GNU Release pin keeps the support sign for equal signed zeros.
    all_out[channels[i]] = secondary ? std::min(secondary[node], value) : value;
  }
}

}  // namespace

#define OFK_WRITE_OUTPUT_ABI(suffix, Real)                                                \
  extern "C" void ofk_output_clearance_##suffix(                                          \
      int count, const int* nodes, const int* channels, Real* all_out,                    \
      const Real* primary, const Real* secondary) noexcept {                              \
    node_clearance(count, nodes, channels, all_out, primary, secondary);                  \
  }                                                                                       \
  extern "C" void ofk_output_angles_##suffix(                                             \
      int azimuths, int count, Real deg, Real* values) noexcept {                         \
    output_angles(azimuths, count, deg, values);                                          \
  }                                                                                       \
  extern "C" void ofk_output_rotor_summary_##suffix(                                      \
      Real speed, Real radius, Real torque, Real axial, Real rpm_factor, Real pi,         \
      int compute_tsr, Real* out) noexcept {                                              \
    rotor_summary(speed, radius, torque, axial, rpm_factor, pi, compute_tsr != 0, out);   \
  }                                                                                       \
  extern "C" void ofk_output_kinematics_##suffix(                                         \
      Real vx, Real vy, Real axial, Real tangent, Real theta, Real phi, Real wake_alpha,  \
      int from_wake, Real pi, Real turn, Real deg, Real* out) noexcept {                  \
    section_kinematics(vx, vy, axial, tangent, theta, phi, wake_alpha, from_wake != 0,    \
                       pi, turn, deg, out);                                               \
  }                                                                                       \
  extern "C" void ofk_output_induced_##suffix(                                            \
      int n, const double* dcm, const Real* vx, const Real* vy, const Real* axial,        \
      const Real* tangent, Real* global) noexcept {                                       \
    induced_velocity(n, dcm, vx, vy, axial, tangent, global);                             \
  }                                                                                       \
  extern "C" void ofk_output_tower_velocity_##suffix(                                     \
      const double* dcm, const Real* wind, const Real* motion, Real* local) noexcept {    \
    rotate_loads(dcm, wind, motion, local, local + 3);                                    \
  }                                                                                       \
  extern "C" void ofk_output_blade_velocity_##suffix(                                     \
      const double* dcm, const Real* wind, const Real* disturbed, const Real* motion,     \
      Real* local) noexcept {                                                             \
    rotate_loads(dcm, wind, disturbed, local, local + 3);                                 \
    for (int row = 0; row < 3; ++row) local[6 + row] = hub_component(dcm, motion, row);   \
  }                                                                                       \
  extern "C" void ofk_output_hub_wind_##suffix(                                           \
      const double* dcm, const Real* wind, Real* local) noexcept {                        \
    for (int row = 0; row < 3; ++row) local[row] = hub_component(dcm, wind, row);         \
  }                                                                                       \
  extern "C" Real ofk_output_blade_power_##suffix(                                        \
      const double* dcm, const Real* moment, Real speed) noexcept {                       \
    return speed * hub_component(dcm, moment, 0);                                         \
  }                                                                                       \
  extern "C" void ofk_output_loads_##suffix(                                              \
      const double* dcm, const Real* force, const Real* moment,                           \
      Real* local_force, Real* local_moment) noexcept {                                   \
    rotate_loads(dcm, force, moment, local_force, local_moment);                          \
  }                                                                                       \
  extern "C" Real ofk_output_bemt_radius_##suffix(                                        \
      int nodes, int blades, std::size_t stride, const Real* radii) noexcept {            \
    return bemt_radius(nodes, blades, stride, radii);                                     \
  }                                                                                       \
  extern "C" Real ofk_output_speed_##suffix(                                              \
      const Real* velocity, const double* orientation) noexcept {                         \
    return rotor_speed(velocity, orientation);                                            \
  }                                                                                       \
  extern "C" Real ofk_output_skew_##suffix(                                               \
      const Real* velocity, Real axial, Real tolerance) noexcept {                        \
    return rotor_skew(velocity, axial, tolerance);                                        \
  }                                                                                       \
  extern "C" Real ofk_output_radius_##suffix(                                             \
      int nodes, const Real* position, const Real* hub, const Real* y, const Real* z,     \
      Real initial) noexcept {                                                            \
    return blade_max_radius(nodes, position, hub, y, z, initial);                         \
  }                                                                                       \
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

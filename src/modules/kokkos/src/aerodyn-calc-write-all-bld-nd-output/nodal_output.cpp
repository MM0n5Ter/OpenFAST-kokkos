#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <cstddef>

namespace {
// Private to Calc_WriteAllBldNdOutput. Keep in sync with its bind(C) enum.
enum Op : int {
  zero, one, gather, negate, component, polar, project, degrees, alpha,
  axial, tangential, wing_axial, wing_tan, pressure, reynolds, wing_re,
  mach, normal, tangent, lift, drag, force_n, force_t, circulation, thrust, valid_phi
};

template<class R, class Matrix>
R dot(const R* v, const Matrix* row) noexcept {
  // Fortran matrices are column major. Accumulate in the wider operand kind.
  return static_cast<R>(((R{0} + v[0]*row[0]) + v[1]*row[3]) + v[2]*row[6]);
}

template<class R>
void evaluate(int op, int count, const int* nodes, R* out, int axis, R scale,
              R r2d, R pi, R turn, const R* a, const R* b, const R* c,
              const double* basis) noexcept {
  // Dispatch once per span. Only this operation's operands are present.
  auto write = [&](auto value) {
    for (int j = 0; j < count; ++j)
      out[j] = value(static_cast<std::ptrdiff_t>(nodes[j]) - 1);
  };
  using I = std::ptrdiff_t;
  switch (op) {
    case zero: return write([](I) { return R{0}; });
    case one: return write([](I) { return R{1}; });
    case gather: return write([&](I i) { return a[i]; });
    case negate: return write([&](I i) { return -a[i]; });
    case component: return write([&](I i) { return a[3*i+axis]; });
    case polar: return write([&](I i) { return dot(a+3*i, b+axis); });
    case project: return write([&](I i) { return dot(a+3*i, basis+9*i+axis); });
    case degrees: return write([&](I i) { return a[i]*r2d; });
    case alpha:
      return write([&](I i) {
        // NWTC MPi2Pi uses MODULO with a positive divisor, including +0.
        R angle = std::fmod(a[i]-b[i], turn);
        if (angle < 0) angle += turn;
        if (angle == 0) angle = R{0};
        if (angle > pi) angle -= turn;
        return angle*r2d;
      });
    case axial: return write([&](I i) { return -a[i]*b[i]; });
    case tangential: return write([&](I i) { return a[i]*b[i]; });
    case wing_axial: return write([&](I i) { return -a[3*i]*b[i]; });
    case wing_tan: return write([&](I i) { return a[3*i+1]*b[i]; });
    case pressure: return write([&](I i) { return R{0.5}*scale*(a[i]*a[i]); });
    case reynolds: return write([&](I i) { return a[i]*b[i]/scale/R{1000000}; });
    case wing_re: return write([&](I i) { return a[i]/R{1000000}; });
    case mach: return write([&](I i) { return a[i]/scale; });
    case normal: return write([&](I i) { return a[i]*std::cos(c[i]) + b[i]*std::sin(c[i]); });
    case tangent: return write([&](I i) { return -a[i]*std::sin(c[i]) + b[i]*std::cos(c[i]); });
    case lift:
    case force_n: return write([&](I i) { return a[i]*std::cos(c[i]) - b[i]*std::sin(c[i]); });
    case drag: return write([&](I i) { return a[i]*std::sin(c[i]) + b[i]*std::cos(c[i]); });
    case force_t: return write([&](I i) { return -a[i]*std::sin(c[i]) - b[i]*std::cos(c[i]); });
    case circulation: return write([&](I i) { return R{0.5}*a[i]*b[i]*c[i]; });
    case thrust:
      return write([&](I i) {
        const R residual = R{1}-c[i];
        return R{4}*a[i]*b[i]*(residual*residual);
      });
    case valid_phi: return write([&](I i) { return a[i] ? R{1}-scale : R{1}; });
  }
}
template<class R>
void polar_frames(int blades, R turn, const double* hub, R* frames) noexcept {
  for (int b = 0; b < blades; ++b) {
    const R psi = turn * static_cast<R>(b) / static_cast<R>(blades);
    const R c = std::cos(psi), s = std::sin(psi);
    // Column-major R_ph. The mixed-kind MATMUL rounds only at R_pi.
    const R rotation[9] = {1, 0, 0, 0, c, -s, 0, s, c};
    for (int col = 0; col < 3; ++col) {
      for (int row = 0; row < 3; ++row) {
        double sum = 0;
        for (int k = 0; k < 3; ++k)
          sum += rotation[row + 3*k] * hub[k + 3*col];
        frames[row + 3*col] = static_cast<R>(sum);
      }
    }
    frames += 9;
  }
}
}  // namespace

#define OFK_NODAL_ABI(suffix, R)                                                       \
  extern "C" void ofk_nodal_frame_##suffix(                                            \
      int blades, R turn, const double* hub, R* frames) noexcept {                     \
    polar_frames(blades, turn, hub, frames);                                           \
  }                                                                                    \
  extern "C" void ofk_nodal_eval_##suffix(                                             \
      int op, int count, const int* nodes, R* out, int axis, R scale, R r2d, R pi,     \
      R turn, const R* a, const R* b, const R* c, const double* basis) noexcept {        \
    evaluate(op, count, nodes, out, axis, scale, r2d, pi, turn, a, b, c, basis);         \
  }

OFK_NODAL_ABI(r4, float)
OFK_NODAL_ABI(r8, double)
#undef OFK_NODAL_ABI

// One channel at a time. All four character arguments are fixed-width Fortran
// records, including trailing spaces. The first node occupies the first slot.
extern "C" void ofk_nodal_headers(int blades, int count, const int* nodes, int width,
                                  const char* name, const char* units,
                                  char* headers, char* output_units) noexcept {
  const auto bytes = static_cast<std::size_t>(width);
  for (int blade = 0; blade < blades; ++blade) {
    // AB + at most ten decimal digits + N + I3.3 fits the pin's 16 bytes.
    char prefix[16] = {'A', 'B'};
    char* digits = std::to_chars(prefix + 2, prefix + 12, blade + 1).ptr;
    *digits++ = 'N';
    const auto used = std::min(bytes, static_cast<std::size_t>(digits + 3 - prefix));
    for (int j = 0; j < count; ++j) {
      const int node = nodes[j];
      if (node < 0 || node > 999) {
        std::memcpy(digits, "***", 3);
      } else {
        digits[0] = static_cast<char>('0' + node / 100);
        digits[1] = static_cast<char>('0' + node / 10 % 10);
        digits[2] = static_cast<char>('0' + node % 10);
      }
      std::memcpy(headers, prefix, used);
      std::memcpy(headers + used, name, bytes - used);
      std::memcpy(output_units, units, bytes);
      headers += bytes;
      output_units += bytes;
    }
  }
}

extern "C" void ofk_nodal_all_nodes(int n, int* nodes) noexcept {
  for (int i = 0; i < n; ++i) nodes[i] = i + 1;
}

extern "C" void ofk_nodal_check_nodes(int n, const int* nodes, int incomplete, int sentinel,
                                      int* used, int* invalid) noexcept {
  // Even on a range error Fortran exposes the complete selected prefix.
  int count = 0;
  bool out_of_range = false;
  for (; count < n; ++count) {
    const int id = nodes[count];
    if (incomplete && id == sentinel) break;
    if (id < 1 || id > n) out_of_range = true;
  }
  *used = count;
  *invalid = out_of_range ? 1 : 0;
}

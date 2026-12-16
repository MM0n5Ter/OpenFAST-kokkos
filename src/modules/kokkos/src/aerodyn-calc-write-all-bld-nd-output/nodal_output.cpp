#include <cmath>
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
}  // namespace

#define OFK_NODAL_ABI(suffix, R)                                                       \
  extern "C" void ofk_nodal_eval_##suffix(                                             \
      int op, int count, const int* nodes, R* out, int axis, R scale, R r2d, R pi,     \
      R turn, const R* a, const R* b, const R* c, const double* basis) noexcept {        \
    evaluate(op, count, nodes, out, axis, scale, r2d, pi, turn, a, b, c, basis);         \
  }

OFK_NODAL_ABI(r4, float)
OFK_NODAL_ABI(r8, double)
#undef OFK_NODAL_ABI

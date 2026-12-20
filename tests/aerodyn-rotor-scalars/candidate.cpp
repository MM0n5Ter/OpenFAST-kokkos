// Isolated experiment. No linkage into OpenFAST.
#include <cmath>
#include <algorithm>
#ifdef OPENFAST_DOUBLE_PRECISION
using Real = double;
#else
using Real = float;
#endif

extern "C" Real probe_speed(const Real* vel, const double* matrix) noexcept {
  double sum = 0;
  for (int i = 0; i < 3; ++i) sum += vel[i] * matrix[3*i];
  return static_cast<Real>(sum);
}

extern "C" Real probe_skew(const Real* v, Real axial, Real tol) noexcept {
  Real sum = 0;
  for (int i = 0; i < 3; ++i) sum += v[i] * v[i];
  const Real norm = std::sqrt(sum);
  if (norm <= std::max(norm, Real{1}) * tol) return Real{0};
  return std::acos(std::clamp(axial / norm, Real{-1}, Real{1}));
}

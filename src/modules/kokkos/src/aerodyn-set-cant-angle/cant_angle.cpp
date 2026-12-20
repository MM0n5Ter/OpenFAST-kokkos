namespace {
// AeroDyn_IO.f90:2933-2935. Keep each subtraction, product and division
// in the original order, including at the two one-sided endpoints.
template <class Real>
Real derivative(Real x, const Real* z, const Real* f) noexcept {
  const Real x1 = z[0], x2 = z[1], x3 = z[2];
  return f[0] * (2*x - x2 - x3) / ((x1 - x2) * (x1 - x3))
       + f[1] * (2*x - x1 - x3) / ((x2 - x1) * (x2 - x3))
       + f[2] * (2*x - x1 - x2) / ((x3 - x1) * (x3 - x2));
}

template <class Real>
void slopes(int n, const Real* z, const Real* f, Real* out) noexcept {
  // The caller validates n >= 3 and strictly increasing span.
  out[0] = derivative(z[0], z, f);
  for (int i = 1; i < n - 1; ++i) {
    out[i] = derivative(z[i], z + (i - 1), f + (i - 1));
  }
  out[n - 1] = derivative(z[n - 1], z + (n - 3), f + (n - 3));
}

// ReadBladeInputs converts the complete table only after all rows parse.
// Fortran handles the override warning before clearing straight-blade angles.
template <class Real>
void convert_angles(int n, Real factor, Real* twist, Real* angle,
                    const Real* offset, int* all_zero) noexcept {
  for (int i = 0; i < n; ++i) twist[i] *= factor;
  for (int i = 0; i < n; ++i) angle[i] *= factor;
  int i = 0;
  while (i < n && offset[i] == Real{0}) ++i;
  *all_zero = (i == n);
}
}  // namespace

extern "C" void ofk_cant_slopes_r4(int n, const float* z, const float* f, float* out) noexcept {
  slopes(n, z, f, out);
}

extern "C" void ofk_cant_slopes_r8(int n, const double* z, const double* f, double* out) noexcept {
  slopes(n, z, f, out);
}

extern "C" void ofk_blade_angles_r4(int n, float factor, float* twist, float* angle,
                                    const float* offset, int* all_zero) noexcept {
  convert_angles(n, factor, twist, angle, offset, all_zero);
}

extern "C" void ofk_blade_angles_r8(int n, double factor, double* twist, double* angle,
                                    const double* offset, int* all_zero) noexcept {
  convert_angles(n, factor, twist, angle, offset, all_zero);
}

#pragma once

namespace ofk::dbemt {

// The scalar Fortran-interop build also compiles this arithmetic without Kokkos.
template <typename Real>
#if defined(__CUDACC__)
__host__ __device__
#endif
inline void advance(double dt, Real tau1, Real tau2, Real k_tau, Real k_oye,
                    double decay1, double decay2, const Real* current,
                    const Real* future, double* intermediate, double* induced) {
  for (int component = 0; component < 2; ++component) {
    const Real slope = (future[component] - current[component]) / dt;
    const Real forcing = current[component] + slope * k_oye * tau1;
    const Real transient = intermediate[component] - forcing + slope * tau1;
    const Real coupling = transient / (Real{1} - k_tau);
    intermediate[component] = transient * decay1 + forcing + slope * (dt - tau1);
    const Real remaining = induced[component] - coupling - forcing + slope * (tau1 + tau2);
    induced[component] = remaining * decay2 + forcing + slope * (dt - tau1 - tau2)
                         + coupling * decay1;
  }
}

}  // namespace ofk::dbemt

#include "continuous_rhs.hpp"
#include "node_batch.hpp"

namespace {
struct ContinuousRhs {
  KOKKOS_FUNCTION void operator()(const UaContinuousInput& s, UaContinuousOutput& out) const {
    auto& dx = out.derivative;
    for (int i = 0; i < 5; ++i) dx[i] = 0.0;
    if (s.shed) {
      for (int i = 0; i < 2; ++i) {
        dx[i] = -1.0 / s.tu * (s.b[i] + s.chord * s.u_dot / (2 * (s.speed * s.speed))) *
                s.state[i] + s.b[i] * s.a[i] / s.tu * s.alpha34[i];
      }
    }
    // The Fortran API returns the two computed downwash derivatives if its second
    // airfoil lookup fails. Model -1 requests that same partially populated output.
    if (s.model == -1) return;
    const double x4 = Kokkos::max(Kokkos::min(s.state[3], 1.0), 0.0);
    dx[3] = (s.separation - x4) / s.tf;
    if (s.model == 6) { // Oye
      dx[0] = dx[1] = 0.0;
      return;
    }
    const double attached = s.model == 4 ? s.cl_alpha * (s.alpha_e - s.alpha0) : s.attached;
    dx[2] = ((attached + s.pi * s.tu_omega) - s.state[2]) / s.tp;
    if (s.model != 5) return; // HGM and HGMV360 have no vortex derivative.
    double cv_dot = 0.0;
    if (s.vortex) {
      const auto& a = s.angles;
      const auto& c = s.coefficients;
      double slope;
      if (s.alpha_e < a[0] || s.alpha_e > a[3]) {
        slope = (c[3] - c[0]) / (a[3] - s.two_pi - a[0]);
      } else if (s.alpha_e < a[1]) {
        slope = (c[0] - c[1]) / (a[0] - a[1]);
      } else if (s.alpha_e < a[2]) {
        slope = (c[1] - c[2]) / (a[1] - a[2]);
      } else {
        slope = (c[2] - c[3]) / (a[2] - a[3]);
      }
      const double cn_dot = slope * s.omega * (1.0 - s.a[0] - s.a[1]) + dx[0] + dx[1];
      const double factor = 1.0 + Kokkos::sqrt(x4);
      cv_dot = cn_dot * (1.0 - 0.25 * (factor * factor));
      cv_dot -= s.attached * 0.25 * factor / Kokkos::sqrt(Kokkos::max(0.0001, x4)) * dx[3];
    }
    dx[4] = cv_dot - s.state[4] / (s.tv * s.tu);
  }
};
} // namespace

extern "C" int ofk_ua_continuous_rhs(int count, const UaContinuousInput* inputs,
                                    UaContinuousOutput* outputs, int device) {
  return ofk::ua::evaluate_nodes(count, inputs, outputs, device, "UA:continuous state derivatives", ContinuousRhs{});
}

#include "boeing_vertol.hpp"
#include "node_batch.hpp"

#include <Kokkos_MathematicalFunctions.hpp>

namespace {
struct BoeingVertol {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaBvInput& a, UaBvOutput& b) const {
    // The pin calls BV_getGammas at Mach zero. Its drag branch then returns gammaxD.
    const double diff = 0.06 - a.thickness;
    const double smach_lift = 0.4 + 5.0 * diff;
    const double hmach_lift = 0.9 + 2.5 * diff;
    const double max_lift = 1.4 - 6.0 * diff;
    const double slope = max_lift / (hmach_lift - smach_lift);
    b.gamma_lift = max_lift - (0.0 - smach_lift) * slope;
    b.gamma_drag = 1.0 - 2.5 * diff;
    b.transition = 0.5 * (0.9 * Kokkos::min(Kokkos::abs(a.stall_pos - a.alpha0),
                                              Kokkos::abs(a.stall_neg - a.alpha0)));

    // BV_getAlphas. K1pos is 1 and K1neg is 0.5 in UnsteadyAero.
    const bool returning = a.rate * (a.alpha - a.alpha0) < 0.0;
    const double factor = returning ? 0.5 : 1.0;
    const double cap = 2.0 * b.transition;
    const double root = Kokkos::sqrt(Kokkos::abs(a.rate));
    const double direction = Kokkos::copysign(1.0, a.rate);
    b.alpha_lift = a.alpha - (Kokkos::min(b.gamma_lift * root, cap) * factor) * direction;
    b.lag_drag = a.alpha - (Kokkos::min(b.gamma_drag * root, cap) * factor) * direction;

    // BV_delNP uses the old drag flag. Neither output calculation nor lift
    // activation may observe the new flag before the update has committed it.
    if (returning) {
      b.delta_neg = a.active_drag ? a.stall_neg - b.lag_drag : 0.0;
      b.delta_pos = a.active_drag ? b.lag_drag - a.stall_pos : 0.0;
      b.next_lift = a.active_lift && !(b.alpha_lift > a.stall_neg && b.alpha_lift < a.stall_pos);
    } else {
      b.delta_neg = a.stall_neg - a.alpha;
      b.delta_pos = a.alpha - a.stall_pos;
      b.next_lift = a.alpha <= a.stall_neg || a.alpha >= a.stall_pos;
    }

    // BV_alphaE_D and BV_UpdateActiveStates share these strictly open
    // intervals. In particular, equality with the transition length falls through.
    b.next_drag = 1;
    if (b.delta_neg > b.transition || b.delta_pos > b.transition) {
      b.alpha_drag = b.lag_drag;
    } else if (b.delta_neg > 0.0 && b.delta_neg < b.transition) {
      b.alpha_drag = a.alpha + (b.lag_drag - a.alpha) * b.delta_neg / b.transition;
    } else if (b.delta_pos > 0.0 && b.delta_pos < b.transition) {
      b.alpha_drag = a.alpha + (b.lag_drag - a.alpha) * b.delta_pos / b.transition;
    } else {
      b.alpha_drag = a.alpha;
      b.next_drag = 0;
    }
  }
};
}  // namespace

extern "C" int ofk_ua_boeing_vertol(int n, const UaBvInput* input, UaBvOutput* output, int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA Boeing-Vertol", BoeingVertol{});
}

namespace {
struct BvRate {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaBvRateInput& a, UaBvRateOutput& b) const {
    const double prev = a.first_pass ? a.alpha : a.previous_alpha;
    b.filtered_alpha = a.alpha;
    if (a.filter_alpha) {
      const double frequency = Kokkos::max(1.0, a.speed) * a.cutoff / a.pi / a.chord;
      const double low_pass = Kokkos::exp(-2.0 * a.pi * a.dt * frequency);
      b.filtered_alpha = low_pass * prev + (1.0 - low_pass) * a.alpha;
    }
    b.rate = (b.filtered_alpha - prev) / a.dt;
    if (Kokkos::abs(b.rate * a.dt) > a.pi * 0.8) {
      b.rate = a.previous_rate;
      b.filtered_alpha = a.alpha;
    }
  }
};

struct BvLoads {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaBvLoadsInput& a, UaBvLoadsOutput& b) const {
    b.cl = a.active_lift ? a.cl_local / (a.alpha_lift - a.alpha0) * (a.alpha_three_quarter - a.alpha0)
                        : a.cl_local;
    b.cd = a.cd;
    b.cm = a.cm_quarter + a.cos_half * (a.cl_three_quarter - a.cl_half) * 0.25;
    b.cn = b.cl * a.cos_half + b.cd * a.sin_half;
    b.cc = b.cl * a.sin_half - b.cd * a.cos_half;
  }
};
}  // namespace

extern "C" int ofk_ua_bv_rate(int n, const UaBvRateInput* input, UaBvRateOutput* output, int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA Boeing-Vertol rate", BvRate{});
}
extern "C" int ofk_ua_bv_loads(int n, const UaBvLoadsInput* input, UaBvLoadsOutput* output, int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA Boeing-Vertol loads", BvLoads{});
}

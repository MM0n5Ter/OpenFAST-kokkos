#include "continuous_loads.hpp"
#include "node_batch.hpp"

#include <Kokkos_MathematicalFunctions.hpp>

namespace {
struct ContinuousLoads {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaContinuousLoadsInput& a, UaContinuousLoadsOutput& b) const {
    constexpr int hgm_vortex = 5;
    constexpr int oye = 6;
    // UA_ValidateInput rejects model 8 on the pin. The shim selects this routine
    // only for HGM, HGM with a vortex state, and Oye (models 4, 5 and 6).
    b.attached = a.model == hgm_vortex ? a.attached : a.angle_lift * a.lift_slope;
    const double circulation = a.x4 * b.attached + (1.0 - a.x4) * a.separate;
    if (a.model == oye) {
      b.cl = circulation;
      b.cd = a.cd;
      b.cm = a.have_cm ? a.cm : 0.0;
    } else {
      const double drag_correction = 0.5 * (Kokkos::sqrt(a.separation_static) - Kokkos::sqrt(a.x4))
                                   - 0.25 * (a.separation_static - a.x4);
      if (a.model == hgm_vortex) {
        const double cn_circ = circulation + a.x5;
        b.cn = cn_circ + a.pi * a.tu_omega;
        b.cc = a.cl * a.sin_alpha_e - a.cd * a.cos_alpha_e;
        b.cl = b.cn * a.cos_alpha + b.cc * a.sin_alpha;
        b.cd = a.cd + a.angle_drag * b.cn + (a.cd - a.cd0) * drag_correction;
        b.cm = 0.0;
        if (a.have_cm) {
          const double ratio = Kokkos::min(1.5, (a.vortex_age / a.tu) / a.vortex_time);
          b.cm = a.cm + cn_circ * 0.0 - 0.0 * a.half_pi * a.tu_omega
               - 0.25 * (1.0 - Kokkos::cos(a.pi * ratio)) * a.x5;
        }
        return;  // For this model Cn and Cc are primary coefficients.
      }
      b.cl = circulation + a.pi * a.tu_omega;
      b.cd = a.cd + a.angle_drag * circulation + (a.cd - a.cd0) * drag_correction
           + circulation * a.tu_omega;
      b.cm = a.have_cm ? a.cm + b.cl * 0.0 - a.half_pi * a.tu_omega : 0.0;
    }
    b.cn = b.cl * a.cos_alpha + b.cd * a.sin_alpha;
    b.cc = b.cl * a.sin_alpha - b.cd * a.cos_alpha;
  }
};
}  // namespace

extern "C" int ofk_ua_continuous_loads(int n, const UaContinuousLoadsInput* input,
                                        UaContinuousLoadsOutput* output, int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA continuous loads", ContinuousLoads{});
}

#include "attached_flow.hpp"
#include "kelvin_loads.hpp"
#include "node_batch.hpp"

#include <Kokkos_Core.hpp>
#include <Kokkos_MathematicalFunctions.hpp>

namespace {

// UnsteadyAero::Get_ExpEqn. Both exponentials use the same rounded ratio.
KOKKOS_INLINE_FUNCTION
double deficiency(double step, double time_constant, double previous,
                  double forcing, double previous_forcing) {
  const double exponent = -step / time_constant;
  return previous * Kokkos::exp(exponent)
       + (forcing - previous_forcing) * Kokkos::exp(0.5 * exponent);
}

KOKKOS_INLINE_FUNCTION
void attached_flow(const UaAttachedInput& a, UaAttachedOutput& k) {
  // The Fortran caller has already applied UA_CheckMachNumber and looked up the BL parameters.
  const double mach_sq = a.mach * a.mach;
  const double beta_sq = 1.0 - mach_sq;
  const double beta = Kokkos::sqrt(beta_sq);
  k.c_nalpha_circ = a.c_nalpha / beta;
  k.ds = 2.0 * a.speed * a.dt / a.chord;

  // Pitch-rate filter (equations 1.7–1.8); preserve the special initial samples.
  const double alpha_prev = a.first_pass ? a.alpha : a.alpha_filt_minus1;
  const double cutoff = Kokkos::max(1.0, a.speed) * a.filtcutoff / a.pi / a.chord;
  const double low_pass = Kokkos::exp(-2.0 * a.pi * a.dt * cutoff);
  k.alpha_filt_cur = a.first_pass ? a.initial_alpha_filtered
                                  : low_pass * alpha_prev + (1.0 - low_pass) * a.alpha;
  k.dalpha0 = k.alpha_filt_cur - a.alpha0;
  const double delta_alpha = k.alpha_filt_cur - alpha_prev;
  const double kalpha = delta_alpha / a.dt;
  const double kalpha_prev = a.first_pass ? 0.0 : a.kalpha_f_minus1;
  k.q_cur = kalpha * a.chord / a.speed;
  const double q_prev = a.first_pass ? k.q_cur : a.q_minus1;
  const double q_f_prev = a.first_pass ? k.q_cur : a.q_f_minus1;
  k.q_f_cur = low_pass * q_f_prev + (1.0 - low_pass) * k.q_cur;
  k.kalpha_f = k.q_f_cur * a.speed / a.chord;
  k.kq = (k.q_cur - q_prev) / a.dt;
  const double kq_f_prev = a.first_pass ? 0.0 : a.kq_f_minus1;
  k.kq_f = low_pass * kq_f_prev + (1.0 - low_pass) * k.kq;

  // Compressibility, time constants, and non-circulatory normal force.
  const double ab = a.a1 * a.b1 + a.a2 * a.b2;
  k.k_alpha = 1.0 / ((1.0 - a.mach) + (a.c_nalpha / 2.0) * mach_sq * beta * ab);
  k.k_q = 1.0 / ((1.0 - a.mach) + a.c_nalpha * mach_sq * beta * ab);
  const double t_i = a.chord / a.sound_speed;
  k.t_alpha = t_i * k.k_alpha * 0.75;
  k.t_q = t_i * k.k_q * 0.75;
  k.t_f = a.t_f0 / a.sigma1;
  k.t_fc = a.t_f0 / a.sigma1c;
  k.t_fm = a.t_f0 / a.sigma1m;
  k.kprime_alpha = deficiency(a.dt, k.t_alpha, a.kprime_alpha_minus1, k.kalpha_f, kalpha_prev);
  k.cn_alpha_nc = 4.0 * k.t_alpha * (k.kalpha_f - k.kprime_alpha) / a.mach;
  k.kprime_q = deficiency(a.dt, k.t_q, a.kprime_q_minus1, k.kq_f, kq_f_prev);
  k.cn_q_nc = -k.t_q * (k.kq_f - k.kprime_q) / a.mach;
  k.cn_alpha_q_nc = k.cn_alpha_nc + k.cn_q_nc;

  // Shed vorticity can already be present in the incoming angle (FVW).
  const double delta_q = k.q_f_cur - q_f_prev;
  k.x1 = k.x2 = k.x3 = k.x4 = 0.0;
  if (a.shed) {
    const double step1 = k.ds * beta_sq * a.b1;
    const double step2 = k.ds * beta_sq * a.b2;
    k.x1 = deficiency(step1, 1.0, a.x1_minus1, a.a1 * delta_alpha, 0.0);
    k.x2 = deficiency(step2, 1.0, a.x2_minus1, a.a2 * delta_alpha, 0.0);
    if (a.gonzalez) {
      k.x3 = deficiency(step1, 1.0, a.x3_minus1, a.a1 * delta_q, 0.0);
      k.x4 = deficiency(step2, 1.0, a.x4_minus1, a.a2 * delta_q, 0.0);
    }
  }
  k.alpha_e = k.dalpha0 - k.x1 - k.x2;
  k.cn_alpha_q_circ = k.c_nalpha_circ * k.alpha_e;
  k.cn_q_circ = a.gonzalez ? k.c_nalpha_circ * k.q_f_cur / 2.0 - k.x3 - k.x4 : 0.0;
  k.k3prime_q = deficiency(a.b5 * beta_sq * k.ds, 1.0, a.k3prime_q_minus1, a.a5 * delta_q, 0.0);
  k.cm_q_circ = -a.c_nalpha * (k.q_f_cur - k.k3prime_q) * a.chord / (16.0 * beta * a.speed);
  k.cn_pot = k.cn_alpha_q_circ + k.cn_alpha_q_nc;

  const double k_mq = 7.0 / (15.0 * (1.0 - a.mach) + 1.5 * a.c_nalpha * a.a5 * a.b5 * beta * mach_sq);
  const double k_mq_sq = k_mq * k_mq;
  k.kprimeprime_q = deficiency(a.dt, k_mq_sq * t_i, a.kprimeprime_q_minus1, k.kq_f, kq_f_prev);
  const double delta_kq = k.kq_f - k.kprimeprime_q;
  if (a.minnema) {
    k.cm_q_nc = -k.cn_q_nc / 4.0
              - (k.k_alpha * k.k_alpha) * t_i * delta_kq / (3.0 * a.mach);
  } else {
    k.cm_q_nc = -7.0 * k_mq_sq * t_i * delta_kq / (12.0 * a.mach);
  }
  k.cc_pot = a.gonzalez ? k.c_nalpha_circ * k.alpha_e * a.alpha
                        : k.cn_alpha_q_circ * Kokkos::tan(k.alpha_e + a.alpha0);
  const double cn_pot_prev = a.first_pass ? k.cn_pot : a.cn_pot_minus1;
  k.dp = deficiency(k.ds, a.t_p, a.dp_minus1, k.cn_pot, cn_pot_prev);
  k.cn_prime = k.cn_pot - k.dp;
  k.alpha_f = k.cn_prime / k.c_nalpha_circ + a.alpha0;
}
struct AttachedFlow {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaAttachedInput& input, UaAttachedOutput& output) const {
    attached_flow(input, output);
  }
};
}  // namespace

extern "C" int ofk_ua_attached_flow(int n, const UaAttachedInput* input, UaAttachedOutput* output,
                                    int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA attached flow", AttachedFlow{});
}

namespace {

struct SeparationLag {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaSeparationInput& a, UaSeparationOutput& k) const {
    k.df = a.first_pass ? 0.0 : deficiency(a.ds, a.t_f, a.df_minus1, a.fprime, a.fprime_minus1);
    k.fprimeprime = a.fprime - k.df;
    // On a failed secondary lookup only the first (normal-force) lag was evaluated by Fortran.
    k.df_c = k.df_m = k.fprime_c = k.fprime_m = k.fprimeprime_c = k.fprimeprime_m = 0.0;
    if (a.normal_only) return;
    if (!a.lookup) {
      k.fprime_c = a.fprime;
      k.df_c = k.df;
      k.fprimeprime_c = k.fprimeprime_m = k.fprimeprime;
      return;
    }
    k.fprime_c = a.fprime_c;
    if (a.gonzalez) {
      const double cn = a.cl * a.cos_alpha_f + (a.cd - a.cd0) * a.sin_alpha_f;
      if (!(Kokkos::abs(cn) < 0.01)) k.fprime_m = (a.cm - a.cm0) / cn;
    }
    if (!a.first_pass) {
      k.df_c = deficiency(a.ds, a.t_fc, a.df_c_minus1, k.fprime_c, a.fprime_c_minus1);
      k.df_m = deficiency(a.ds, a.t_fm, a.df_m_minus1, k.fprime_m, a.fprime_m_minus1);
    }
    k.fprimeprime_c = k.fprime_c - k.df_c;
    if (a.gonzalez) k.fprimeprime_m = k.fprime_m - k.df_m;
  }
};

struct VortexLoad {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaVortexInput& a, UaVortexOutput& k) const {
    // Separation and lift due to accumulated vorticity (1.39, 1.47–1.52).
    const double sqrt_f = Kokkos::sqrt(a.fprimeprime);
    if (a.gonzalez) {
      const double shape = (1.0 + 2.0 * sqrt_f) / 3.0;
      k.cn_fs = a.cn_alpha_q_nc + a.cn_q_circ + a.cn_alpha_q_circ * (shape * shape);
      k.c_v = a.cn_alpha_q_circ * (1.0 - shape * shape);
    } else {
      const double shape = 0.5 + 0.5 * sqrt_f;
      k.cn_fs = a.cn_alpha_q_nc + a.c_nalpha_circ * a.alpha_e * a.fprimeprime
              + a.cn_fs_static * (1.0 - a.fprimeprime);
      k.c_v = a.cn_alpha_q_circ * (1.0 - shape * shape);
    }
    k.dalphaf = a.minnema && !a.first_pass
              ? deficiency(a.ds, 0.1 * a.t_f, a.dalphaf_minus1, a.alpha_f, a.alphaf_minus1) : 0.0;
    k.t_v = a.t_v0 / a.sigma3;
    if (a.first_pass) {
      k.cn_v = 0.0;
    } else {
      if (a.tau_v > a.t_vl && a.kalpha_f * a.dalpha0 > 0.0) {
        const double exponent = (a.gonzalez ? -2.0 * a.ds : -a.ds) / k.t_v;
        k.cn_v = a.cn_v_minus1 * Kokkos::exp(exponent);
      } else {
        k.cn_v = deficiency(a.ds, k.t_v, a.cn_v_minus1, k.c_v, a.c_v_minus1);
      }
      if (k.cn_v < 0.0) k.cn_v = 0.0;
    }
  }
};

struct DiscreteTransition {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaDiscreteInput& a, UaDiscreteOutput& k) const {
    k.t_sh = 2.0 * (1.0 - a.fprimeprime) / a.st_sh;
    k.lesf = (a.cn_prime > a.cn1) || (a.cn_prime < a.cn2);
    k.tesf = a.gonzalez ? Kokkos::abs(a.cn_prime) > Kokkos::abs(a.cn_prime_minus1)
                        : a.fprimeprime < a.fprimeprime_minus1;
    k.vrtx = a.tau_v <= a.t_vl && a.tau_v > 0.0;
    const double ka = a.kalpha_f * a.dalpha0;
    k.sigma1 = 1.0;
    k.sigma3 = 1.0;
    if (a.gonzalez) {
      // The two f'' branches in the pinned source assign identical constants.
      if (k.tesf && !k.lesf && !k.vrtx) {
        k.sigma1 = 1.0;
      } else if (a.tau_v < a.t_vl && a.tau_v > a.tau_min && k.tesf) {
        k.sigma1 = 2.0;
      } else if (k.lesf) {
        k.sigma1 = k.tesf ? 2.0 : 1.0;
      } else if (!k.tesf) {
        k.sigma1 = 0.5;
      }
    } else {
      if (k.tesf) {
        if (ka < 0.0) k.sigma1 = 2.0;
        else if (k.lesf) k.sigma1 = a.fprimeprime_minus1 <= 0.7 ? 2.0 : 1.75;
      } else {
        if (!k.lesf) k.sigma1 = 0.5;
        if (k.vrtx) k.sigma1 = 0.25;
        if (ka > 0.0) k.sigma1 = 0.75;
      }
      if (a.tau_v <= 2.0 * a.t_vl && a.tau_v >= a.t_vl) {
        k.sigma3 = k.tesf ? 3.0 : 4.0;
      } else if (k.vrtx) {
        k.sigma3 = ka < 0.0 ? 2.0 : 1.0;
      } else if (ka < 0.0) {
        k.sigma3 = 4.0;
      }
      if (!k.tesf && a.kq_f * a.dalpha0 < 0.0) k.sigma3 = 1.0;
    }

    // Advance the vortex age only after using the previous age to select the delays.
    k.tau_v = a.tau_v;
    const double shed_time = a.t_vl + k.t_sh;
    if (a.gonzalez) {
      if ((!k.lesf && !k.vrtx) || (!k.tesf && a.tau_v < 0.0001)
          || (!k.tesf && a.tau_v + a.ds > 2.0 * a.t_vl)) {
        k.tau_v = 0.0;
      } else {
        k.tau_v += a.ds;
        if (k.tau_v >= shed_time && k.tesf) k.tau_v -= shed_time;
      }
    } else {
      if (a.tau_v > 0.0 || k.lesf) k.tau_v += a.ds;
      if (k.tau_v >= shed_time && k.tesf) k.tau_v = 0.0;
    }
  }
};

struct DynamicLoads {
  KOKKOS_INLINE_FUNCTION
  void operator()(const UaLoadInput& a, UaLoadOutput& y) const {
    // Cn/Cc before and after inclusion of the steady zero-lift drag (1.53–1.55).
    const double cn = a.tau_v > 0.0 ? a.cn_fs + a.cn_v : a.cn_fs;
    const double sqrt_f = Kokkos::sqrt(a.fprimeprime_c);
    const double cc_fs = a.lookup ? a.eta_e * a.cc_pot * (sqrt_f - a.gonzalez_factor)
                                  : a.eta_e * a.cc_pot * sqrt_f;
    const double cc = a.gonzalez ? cc_fs : cc_fs + a.cn_v * a.alpha_e * (1.0 - a.tau_v / a.t_vl);
    y.cl = cn * a.cos_alpha + cc * a.sin_alpha;
    y.cd = cn * a.sin_alpha - cc * a.cos_alpha + a.cd0;
    y.cn = y.cl * a.cos_alpha + y.cd * a.sin_alpha;
    y.cc = y.cl * a.sin_alpha - y.cd * a.cos_alpha;
    y.cm_alpha_nc = y.cm_v = y.cm = 0.0;
    y.alpha_f = a.alpha_f;
    if (!a.has_cm) return;
    if (a.gonzalez && Kokkos::abs(a.alpha_f - a.alpha0) < a.moment_epsilon)
      y.alpha_f += a.alpha_f < a.alpha0 ? -a.moment_epsilon : a.moment_epsilon;
    y.cm_alpha_nc = -a.cn_alpha_nc / 4.0;
    const double cm_common = a.cm_q_circ + y.cm_alpha_nc + a.cm_q_nc;
    const double cm_fs = a.gonzalez ? a.cm0 + a.cn_fs * a.fprimeprime_m + cm_common
                                    : a.cm_static + cm_common;
    y.cm_v = -a.x_cp_bar * (1.0 - Kokkos::cos(a.pi * a.tau_v / a.t_vl)) * a.cn_v;
    y.cm = a.gonzalez && a.tau_v <= 0.0 ? cm_fs : cm_fs + y.cm_v;
  }
};
}  // namespace

extern "C" int ofk_ua_separation(int n, const UaSeparationInput* input,
                                 UaSeparationOutput* output, int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA separation lags", SeparationLag{});
}

extern "C" int ofk_ua_vortex(int n, const UaVortexInput* input, UaVortexOutput* output, int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA vortex load", VortexLoad{});
}

extern "C" int ofk_ua_discrete(int n, const UaDiscreteInput* input, UaDiscreteOutput* output, int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA discrete transition", DiscreteTransition{});
}

extern "C" int ofk_ua_loads(int n, const UaLoadInput* input, UaLoadOutput* output, int device) {
  return ofk::ua::evaluate_nodes(n, input, output, device, "UA force coefficients", DynamicLoads{});
}

// Batch clients can report the compiled execution space without including device headers.
extern "C" const char* ofk_ua_batch_backend() {
  return Kokkos::DefaultExecutionSpace::name();
}

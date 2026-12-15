// Compare the production multi-station kernel with independent calls through the scalar
// entry used by AeroDyn. Public UA time histories test that scalar entry vs frozen Fortran.
#include "unsteadyaero/attached_flow.hpp"
#include "unsteadyaero/kelvin_loads.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string_view>
#include <vector>

extern "C" void separation_witness(double alpha, double cl, double cd, double cd0, double cm, double cm0,
                                   double* sin_alpha, double* cos_alpha, double* fprime_m);
namespace {
constexpr std::size_t stations = 257; // odd size, including a partially filled last team
using Fields = std::array<double, 37>;
static_assert(sizeof(UaAttachedOutput) == sizeof(Fields),
              "Update the output observation when the UA ABI changes");

UaAttachedInput station(std::mt19937 &generator, std::size_t index) {
  std::uniform_real_distribution<double> unit(0, 1);
  UaAttachedInput a{};
  a.dt = 0.005 + 0.015 * unit(generator);
  a.pi = std::numbers::pi;
  a.sound_speed = 340;
  a.speed = index % 17 == 0 ? 0.9 : 3.0 + 60 * unit(generator);
  a.mach = a.speed / a.sound_speed;
  a.chord = 0.55 + 4.0 * unit(generator);
  a.alpha = (unit(generator) - 0.5) * 0.5;
  a.c_nalpha = 6.2; a.alpha0 = -0.04;
  a.filtcutoff = 0.35 + unit(generator);
  a.a1 = 0.3; a.b1 = 0.14; a.a2 = 0.7; a.b2 = 0.53;
  a.a5 = 1; a.b5 = 5; a.t_f0 = 3; a.t_p = 1.7;
  a.sigma1 = 0.5 + unit(generator);
  a.sigma1c = 0.5 + unit(generator);
  a.sigma1m = 0.5 + unit(generator);
  constexpr double UaAttachedInput::* histories[] = {
    &UaAttachedInput::alpha_filt_minus1, &UaAttachedInput::kalpha_f_minus1,
    &UaAttachedInput::q_minus1, &UaAttachedInput::q_f_minus1, &UaAttachedInput::kq_f_minus1,
    &UaAttachedInput::kprime_alpha_minus1, &UaAttachedInput::kprime_q_minus1,
    &UaAttachedInput::x1_minus1, &UaAttachedInput::x2_minus1, &UaAttachedInput::x3_minus1,
    &UaAttachedInput::x4_minus1, &UaAttachedInput::k3prime_q_minus1,
    &UaAttachedInput::kprimeprime_q_minus1, &UaAttachedInput::cn_pot_minus1,
    &UaAttachedInput::dp_minus1
  };
  for (auto field : histories) a.*field = (unit(generator) - 0.5) * 0.15;
  a.first_pass = (index & 1) != 0;
  // A one-ULP first-step residual may select a different stall branch later.
  a.initial_alpha_filtered = (index % 3 == 0) ? a.alpha : std::nextafter(a.alpha, (index % 3 == 1) ? 1.0 : -1.0);
  a.shed = (index & 2) != 0;
  a.gonzalez = (index & 4) != 0;
  a.minnema = !a.gonzalez;
  return a;
}

bool identical(double a, double b) {
  return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

UaSeparationInput separation_station(std::mt19937 &generator, std::size_t i) {
  std::uniform_real_distribution<double> unit(0, 1);
  UaSeparationInput a{};
  a.ds = 0.01 + unit(generator); a.t_f = 3.0; a.t_fc = 2.0; a.t_fm = 4.0;
  a.fprime = unit(generator); a.fprime_c = unit(generator);
  double alpha = unit(generator) - 0.5; a.cl = 1.2 * unit(generator) - 0.6;
  a.cd = 0.05; a.cd0 = 0.02; a.cm = unit(generator) - 0.5; a.cm0 = -0.12;
  a.df_minus1 = unit(generator); a.fprime_minus1 = unit(generator);
  a.df_c_minus1 = unit(generator); a.fprime_c_minus1 = unit(generator);
  a.df_m_minus1 = unit(generator); a.fprime_m_minus1 = unit(generator);
  a.first_pass = (i & 1) != 0; a.lookup = (i & 2) != 0; a.gonzalez = (i & 4) != 0;
  a.normal_only = i % 13 == 0;
  if (i % 7 == 0) {
    alpha = 0;
    const double cn[] = {0, std::nextafter(0.01, 0.), 0.01, std::nextafter(0.01, 1.), -0.01};
    a.cl = cn[(i/7) % 5];
  }
  a.sin_alpha_f = std::sin(alpha); a.cos_alpha_f = std::cos(alpha);
  return a;
}

void check_separation_witness() {
  UaSeparationInput a{};
  a.ds = 0.2; a.t_f = a.t_fc = a.t_fm = 3;
  a.lookup = a.gonzalez = a.first_pass = 1;
  a.cl = 0.252408148885092; a.cd = 0.10188861641675928; a.cd0 = 0.02;
  a.cm = 0.39144839836320267; a.cm0 = -0.12;
  double expected;
  separation_witness(-0.37985726387567337, a.cl, a.cd, a.cd0, a.cm, a.cm0,
                     &a.sin_alpha_f, &a.cos_alpha_f, &expected);
  for (int device : {0, 1}) {
    UaSeparationOutput out{};
    if (ofk_ua_separation(1, &a, &out, device) != 0 || expected != out.fprime_m)
      throw std::runtime_error("separation seed 1 station 920 disagrees with the Fortran moment");
  }
  std::printf("PASS separation Fortran witness seed=1 station=920\n");
}

UaVortexInput vortex_station(std::mt19937 &generator, std::size_t i) {
  std::uniform_real_distribution<double> unit(0, 1);
  UaVortexInput a{};
  a.fprimeprime = unit(generator); a.cn_alpha_q_nc = unit(generator) - 0.5;
  a.cn_q_circ = unit(generator); a.cn_alpha_q_circ = unit(generator);
  a.c_nalpha_circ = 6.2; a.alpha_e = 0.5 * unit(generator) - 0.25;
  a.cn_fs_static = unit(generator); a.ds = 0.05 + unit(generator);
  a.t_f = 3; a.dalphaf_minus1 = unit(generator); a.alpha_f = unit(generator) - 0.5;
  a.alphaf_minus1 = unit(generator) - 0.5; a.t_v0 = 6; a.sigma3 = 0.25 + unit(generator);
  a.t_vl = 11; a.tau_v = 15 * unit(generator); a.kalpha_f = unit(generator) - 0.5;
  a.dalpha0 = unit(generator) - 0.5; a.cn_v_minus1 = unit(generator); a.c_v_minus1 = unit(generator);
  a.first_pass = (i & 1) != 0; a.gonzalez = (i & 2) != 0; a.minnema = !a.gonzalez;
  return a;
}

UaDiscreteInput discrete_station(std::mt19937 &generator, std::size_t i) {
  std::uniform_real_distribution<double> unit(0, 1);
  UaDiscreteInput a{};
  a.ds = 0.05 + unit(generator); a.fprimeprime = unit(generator); a.st_sh = 0.19;
  a.cn_prime = 3 * unit(generator) - 1.5; a.cn1 = 1.2; a.cn2 = -0.6;
  a.cn_prime_minus1 = unit(generator) - 0.5; a.fprimeprime_minus1 = unit(generator);
  a.t_vl = 11; a.tau_v = 20 * unit(generator); a.kalpha_f = unit(generator) - 0.5;
  a.kq_f = unit(generator) - 0.5; a.dalpha0 = unit(generator) - 0.5;
  a.tau_min = 1e-5; a.gonzalez = (i & 1) != 0;
  // Hit strict vs inclusive threshold comparisons on both sides and at equality.
  if (i % 7 == 0) a.cn_prime = i % 2 ? a.cn1 : a.cn2;
  if (i % 13 == 0) a.fprimeprime = a.fprimeprime_minus1;
  if (i % 23 == 0) a.fprimeprime_minus1 = 0.7;
  if (i % 8 <= 3) {
    const double ages[] = {0, a.tau_min, a.t_vl, 2.0 * a.t_vl};
    a.tau_v = ages[i % 8];
  }
  return a;
}

UaLoadInput load_station(std::mt19937 &generator, std::size_t i) {
  std::uniform_real_distribution<double> unit(0, 1);
  UaLoadInput a{};
  a.t_vl = 11; a.tau_v = 15 * unit(generator); a.cn_fs = unit(generator);
  a.cn_v = unit(generator) - 0.5; a.eta_e = 0.9; a.cc_pot = unit(generator) - 0.5;
  a.fprimeprime_c = unit(generator); a.gonzalez_factor = unit(generator);
  a.alpha_e = 0.5 * unit(generator) - 0.25;
  a.cos_alpha = std::cos(a.alpha_e); a.sin_alpha = std::sin(a.alpha_e);
  a.cd0 = 0.02; a.cn_alpha_nc = unit(generator); a.cm_q_circ = unit(generator);
  a.cm_q_nc = unit(generator); a.cm_static = unit(generator) - 0.5; a.cm0 = -0.12;
  a.fprimeprime_m = unit(generator); a.alpha_f = 0.5 * unit(generator) - 0.25;
  a.alpha0 = -0.04; a.moment_epsilon = 1e-6; a.x_cp_bar = 0.2; a.pi = std::numbers::pi;
  a.gonzalez = (i & 1) != 0; a.lookup = (i & 2) != 0; a.has_cm = (i & 4) != 0;
  if (i % 11 == 0) a.alpha_f = a.alpha0;
  if (i % 13 == 0) a.alpha_f = a.alpha0 - 0.5 * a.moment_epsilon;
  if (i % 17 == 0) a.tau_v = 0;
  return a;
}

Fields observe(UaAttachedOutput o) { return std::bit_cast<Fields>(o); }
auto observe(UaSeparationOutput o) {
  return std::array{o.df, o.fprimeprime, o.df_c, o.fprimeprime_c, o.fprime_c, o.fprime_m, o.df_m, o.fprimeprime_m};
}
auto observe(UaVortexOutput o) { return std::array{o.cn_fs, o.dalphaf, o.c_v, o.t_v, o.cn_v}; }
auto observe(UaDiscreteOutput o) {
  return std::array{o.sigma1, o.sigma3, o.t_sh, o.tau_v, double(o.lesf), double(o.tesf), double(o.vrtx)};
}
auto observe(UaLoadOutput o) { return std::array{o.cl, o.cd, o.cm, o.cn, o.cc, o.cm_alpha_nc, o.cm_v, o.alpha_f}; }

template<class Input, class Output>
void check_batch(const char *name, unsigned seed, Input (*generate)(std::mt19937 &, std::size_t),
                 int (*evaluate)(int, const Input *, Output *, int)) {
  if (evaluate(-1, nullptr, nullptr, 1) == 0 || evaluate(1, nullptr, nullptr, 1) == 0 ||
      evaluate(0, nullptr, nullptr, 1) != 0 || evaluate(0, nullptr, nullptr, 2) == 0)
    throw std::runtime_error("invalid count/buffer/mode or empty batch contract");
  std::mt19937 generator(seed);
  std::vector<Input> inputs;
  std::vector<Output> reference(stations);
  Output sentinel;
  static_assert(std::is_trivially_copyable_v<Output>);
  std::memset(&sentinel, 0x41, sizeof(sentinel)); // finite marker in real fields and flags
  auto guard = observe(sentinel);
  std::vector<Output> first(stations + 2, sentinel), repeat(first);
  for (std::size_t i = 0; i < stations; ++i) {
    inputs.push_back(generate(generator, i));
    if (evaluate(1, &inputs.back(), &reference[i], 0) != 0)
      throw std::runtime_error("scalar production entry failed");
  }
  for (auto *outputs : {&first, &repeat}) {
    if (evaluate(stations, inputs.data(), outputs->data() + 1, 1) != 0)
      throw std::runtime_error("default-execution-space batch failed");
    if (observe(outputs->front()) != guard || observe(outputs->back()) != guard)
      throw std::runtime_error("output overrun");
  }
  decltype(guard) scale{}, max_diff{};
  const bool cuda = std::string_view(ofk_ua_batch_backend()) == "Cuda";
  for (std::size_t i = 0; i < stations; ++i) {
    auto ref = observe(reference[i]);
    auto result = observe(first[i + 1]);
    auto replay = observe(repeat[i + 1]);
    for (std::size_t k = 0; k < ref.size(); ++k) {
      if (identical(result[k], guard[k]) || !std::isfinite(ref[k]) || !std::isfinite(result[k]) || !identical(result[k], replay[k]))
        throw std::runtime_error("nonfinite or nondeterministic output");
      if (cuda) {
        scale[k] = std::max(scale[k], std::abs(ref[k]));
        max_diff[k] = std::max(max_diff[k], std::abs(result[k] - ref[k]));
      } else if (!identical(ref[k], result[k])) {
        throw std::runtime_error("CPU batch differs from scalar");
      }
    }
  }
  double largest_relative = 0;
  for (std::size_t k = 0; k < scale.size(); ++k) {
    if (max_diff[k] > 1e-12 * scale[k]) {
      std::fprintf(stderr, "field %zu exceeded CUDA class B: error %.17g, reference scale %.17g\n",
                   k + 1, max_diff[k], scale[k]);
      throw std::runtime_error("class B limit exceeded");
    }
    if (scale[k] > 0) largest_relative = std::max(largest_relative, max_diff[k] / scale[k]);
  }
  std::printf("PASS UA batch %s backend=%s seed=%u stations=%zu fields=%zu max_scaled_error=%.4g\n",
              name, ofk_ua_batch_backend(), seed, stations, scale.size(), largest_relative);
}

void timings() {
  constexpr int samples = 7;
  std::mt19937 generator(7);
  for (int n : {1, 64, 4096, 32768}) {
    std::vector<UaAttachedInput> inputs;
    for (int i=0; i<n; ++i) inputs.push_back(station(generator, i));
    std::vector<UaAttachedOutput> outputs(n);
    double checksum = 0;
    std::array<std::array<double, samples>, 2> micros{};
    for (int rep = -2; rep < samples; ++rep) {
      // Alternate call order to reduce bias. Both warm-up rounds are discarded.
      for (int order = 0; order < 2; ++order) {
        const int device = (rep + 2 + order) % 2;
        const auto start = std::chrono::steady_clock::now();
        const int status = ofk_ua_attached_flow(n, inputs.data(), outputs.data(), device);
        const auto stop = std::chrono::steady_clock::now();
        if (status) throw std::runtime_error("timed attached-flow call failed");
        if (rep >= 0) micros[device][rep] = std::chrono::duration<double, std::micro>(stop-start).count();
        checksum += outputs[(rep + 2) % n].cn_prime;
      }
    }
    if (!std::isfinite(checksum)) throw std::runtime_error("invalid timed output");
    for (auto &times : micros) std::sort(times.begin(), times.end());
    std::printf("UA attached ABI timing backend=%s stations=%d samples=%d host_median_us=%.3f "
                "batch_median_us=%.3f host_over_batch=%.4f checksum=%.6g\n",
                ofk_ua_batch_backend(), n, samples, micros[0][samples/2],
                micros[1][samples/2], micros[0][samples/2]/micros[1][samples/2], checksum);
  }
}
}

int main(int argc, char **argv) {
  try {
    if (argc == 2 && std::string_view(argv[1]) == "--timings") {
      timings();
      return 0;
    }
    if (argc != 1) throw std::runtime_error("usage: l0_ua_attached_batch [--timings]");
    check_separation_witness();
    for (unsigned seed : {1u, 7u}) {
      check_batch("attached", seed, station, ofk_ua_attached_flow);
      check_batch("separation", seed, separation_station, ofk_ua_separation);
      check_batch("vortex", seed, vortex_station, ofk_ua_vortex);
      check_batch("discrete", seed, discrete_station, ofk_ua_discrete);
      check_batch("loads", seed, load_station, ofk_ua_loads);
    }
  } catch (const std::exception &error) {
    std::fprintf(stderr, "FAIL UA batch: %s\n", error.what());
    return 1;
  }
}

// Compare independent stations on the default Kokkos execution space with the same production
// host bodies exercised against the frozen Fortran by l0_ua. Include exact guard boundaries.
#include "unsteadyaero/continuous_rhs.hpp"
#include "unsteadyaero/boeing_vertol.hpp"
#include "unsteadyaero/continuous_loads.hpp"
#include "unsteadyaero/attached_flow.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
constexpr int stations = 192;
void check(double host, double batch) {
  if (!std::isfinite(host) || !std::isfinite(batch) || host != batch)
    throw std::runtime_error("model batch disagrees with host");
}

void test_derivatives() {
  std::array<UaContinuousInput, stations> in{};
  std::array<UaContinuousOutput, stations> host{}, batch{};
  for (int i = 0; i < stations; ++i) {
    auto& s = in[i];
    s.model = std::array{4, 5, 6, -1}[i % 4];
    s.shed = (i / 4) % 2;
    s.vortex = (i / 8) % 2;
    s.tu = 0.03125; s.tu_omega = -0.25; s.chord = 2; s.speed = 32;
    s.pi = std::acos(-1.0); s.two_pi = 2 * s.pi;
    s.omega = -8; s.alpha0 = -0.04; s.cl_alpha = 5.8;
    s.a[0] = 0.3; s.a[1] = 0.7; s.b[0] = 0.2; s.b[1] = 0.4;
    s.alpha34[0] = 0.1; s.alpha34[1] = -0.07;
    s.separation = 0.4; s.attached = 0.75;
    s.tp = 0.05; s.tf = 0.15; s.tv = 6;
    for (int j = 0; j < 4; ++j) {
      s.angles[j] = (-1.5 + j) * 0.4;
      s.coefficients[j] = std::array{-0.8, -0.6, 0.9, 0.7}[j];
    }
    s.alpha_e = (i / 16 - 5) * 0.2;
    for (int j = 0; j < 5; ++j) s.state[j] = (j + 1) * 0.125;
    s.state[3] = std::array{-0.1, 0.0, 0.25, 1.0, 1.1}[i % 5];
  }
  if (ofk_ua_continuous_rhs(stations, in.data(), host.data(), 0) ||
      ofk_ua_continuous_rhs(stations, in.data(), batch.data(), 1))
    throw std::runtime_error("derivative dispatch failed");
  for (int i = 0; i < stations; ++i) {
    for (int j = 0; j < 5; ++j) check(host[i].derivative[j], batch[i].derivative[j]);
    if (in[i].model == 6) for (int j : {0, 1, 2, 4}) check(0.0, batch[i].derivative[j]);
    if (in[i].model == -1) for (int j : {2, 3, 4}) check(0.0, batch[i].derivative[j]);
  }
}

void test_continuous_loads() {
  std::array<UaContinuousLoadsInput, stations> in{};
  std::array<UaContinuousLoadsOutput, stations> host{}, batch{};
  for (int i = 0; i < stations; ++i) {
    auto& s = in[i];
    s.model = 4 + i % 3;
    s.have_cm = (i / 3) % 2;
    s.x4 = (i % 9) / 8.0; s.x5 = i % 2 ? 0.12 : -0.12;
    const double alpha_e = (i % 32 - 16) / 32.0;
    s.sin_alpha_e = std::sin(alpha_e); s.cos_alpha_e = std::cos(alpha_e);
    s.sin_alpha = std::sin(alpha_e + 0.02); s.cos_alpha = std::cos(alpha_e + 0.02);
    s.angle_lift = alpha_e + 0.04; s.angle_drag = alpha_e - 0.02;
    s.pi = std::acos(-1.0); s.half_pi = 0.5 * s.pi;
    s.tu = 0.025; s.tu_omega = -0.34; s.vortex_time = 3; s.vortex_age = i * 0.002;
    s.lift_slope = 5.8; s.cl = 0.58; s.cd = 0.06; s.cm = -0.05;
    s.cd0 = 0.02; s.attached = 0.76; s.separate = 0.32; s.separation_static = 0.3;
  }
  if (ofk_ua_continuous_loads(stations, in.data(), host.data(), 0) ||
      ofk_ua_continuous_loads(stations, in.data(), batch.data(), 1))
    throw std::runtime_error("continuous loads dispatch failed");
  for (int i = 0; i < stations; ++i) {
    for (auto member : {&UaContinuousLoadsOutput::cl, &UaContinuousLoadsOutput::cd,
                        &UaContinuousLoadsOutput::cm, &UaContinuousLoadsOutput::cn,
                        &UaContinuousLoadsOutput::cc, &UaContinuousLoadsOutput::attached}) {
      const double ref = host[i].*member, candidate = batch[i].*member;
      // CUDA's sin/cos may differ in their last bit from the host math library.
      if (!std::isfinite(ref) || !std::isfinite(candidate) ||
          std::abs(ref - candidate) > 1.e-15 * std::max(1., std::abs(ref)))
        throw std::runtime_error("continuous loads disagree with host");
    }
    if (!in[i].have_cm) check(0.0, batch[i].cm);
  }
}

void test_boeing_rate_and_loads() {
  constexpr int n = 8;
  std::array<UaBvRateInput, n> in{};
  std::array<UaBvRateOutput, n> host_rate{}, gpu_rate{};
  std::array<UaBvLoadsInput, n> loads{};
  std::array<UaBvLoadsOutput, n> host_loads{}, gpu_loads{};
  for (int i = 0; i < n; ++i) {
    const double alpha = (i & 2) ? 2.9 : 0.02;
    in[i] = {alpha, -0.09, 0.25, 0.01, 25.0, 3.5, 0.5, std::acos(-1.), i & 1, 0};
    loads[i] = {0.9, 0.045, -0.1, 0.62, 0.67, -0.04, 0.24, 0.32,
                std::cos(alpha), std::sin(alpha), i & 1};
  }
  if (ofk_ua_bv_rate(n, in.data(), host_rate.data(), 0) ||
      ofk_ua_bv_rate(n, in.data(), gpu_rate.data(), 1) ||
      ofk_ua_bv_loads(n, loads.data(), host_loads.data(), 0) ||
      ofk_ua_bv_loads(n, loads.data(), gpu_loads.data(), 1))
    throw std::runtime_error("Boeing-Vertol rate/loads dispatch failed");
  for (int i = 0; i < n; ++i) {
    check(host_rate[i].rate, gpu_rate[i].rate);
    check(host_rate[i].filtered_alpha, gpu_rate[i].filtered_alpha);
    if (in[i].first_pass) check(0., gpu_rate[i].rate);
    if (in[i].alpha > 2. && !in[i].first_pass) check(in[i].previous_rate, gpu_rate[i].rate);
    for (auto member : {&UaBvLoadsOutput::cl, &UaBvLoadsOutput::cd, &UaBvLoadsOutput::cm,
                        &UaBvLoadsOutput::cn, &UaBvLoadsOutput::cc})
      check(host_loads[i].*member, gpu_loads[i].*member);
  }
}

void test_boeing_vertol() {
  std::array<UaBvInput, stations> in{};
  std::array<UaBvOutput, stations> host{}, batch{};
  for (int i = 0; i < stations; ++i) {
    in[i] = {(i % 24 - 12) * 0.05, (i / 24 - 4) * 0.03, 0.18, -0.01, 0.19, -0.2,
             (i / 2) % 2, i % 2};
  }
  // At exactly the transition length the pin's strict inequalities select the static angle.
  in[0] = {-0.45, -0.03, 0.18, 1.0, 2.0, 0.0, 1, 1};
  if (ofk_ua_boeing_vertol(stations, in.data(), host.data(), 0) ||
      ofk_ua_boeing_vertol(stations, in.data(), batch.data(), 1))
    throw std::runtime_error("Boeing-Vertol dispatch failed");
  for (int i = 0; i < stations; ++i) {
    for (auto member : {&UaBvOutput::alpha_lift, &UaBvOutput::lag_drag, &UaBvOutput::alpha_drag,
                        &UaBvOutput::gamma_lift, &UaBvOutput::gamma_drag, &UaBvOutput::transition,
                        &UaBvOutput::delta_neg, &UaBvOutput::delta_pos})
      check(host[i].*member, batch[i].*member);
    if (host[i].next_lift != batch[i].next_lift || host[i].next_drag != batch[i].next_drag)
      throw std::runtime_error("Boeing-Vertol flags differ");
  }
  check(batch[0].delta_neg, batch[0].transition);
  check(batch[0].alpha_drag, in[0].alpha);
  if (batch[0].next_drag) throw std::runtime_error("transition equality changed");
}
} // namespace

int main() {
  try {
    test_derivatives();
    test_boeing_vertol();
    test_boeing_rate_and_loads();
    test_continuous_loads();
    std::printf("PASS UA model batches backend=%s stations_per_family=%d\n",
                ofk_ua_batch_backend(), stations);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL %s\n", e.what());
    return 1;
  }
}

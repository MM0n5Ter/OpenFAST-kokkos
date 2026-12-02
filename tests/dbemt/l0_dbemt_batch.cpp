#include "dbemt/dbemt_batch.hpp"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>

extern "C" void ofk_dbemt_step_r4(double, float, float, float, float, double, double,
                                 const float*, const float*, double*, double*);
extern "C" void ofk_dbemt_step_r8(double, double, double, double, double, double, double,
                                 const double*, const double*, double*, double*);

template <typename Real, typename ScalarStep>
bool check_batch(ScalarStep scalar_step) {
  using ExecutionSpace = Kokkos::DefaultExecutionSpace;
  using Node = ofk::dbemt::DiscreteNode<Real>;
  const ExecutionSpace exec;
  constexpr double dt = 0.05;
  for (const std::size_t count : {std::size_t{0}, std::size_t{1}, std::size_t{257}}) {
    Kokkos::View<Node*, typename ExecutionSpace::memory_space> device("dbemt_nodes", count);
    auto input = Kokkos::create_mirror(Kokkos::HostSpace{}, device);
    for (std::size_t index = 0; index < count; ++index) {
      auto& node = input(index);
      node.tau1 = static_cast<Real>(0.8 + 0.02 * (index % 31));
      node.k_tau = static_cast<Real>(0.39 - 0.25 * (index % 17) / 17.0);
      node.tau2 = node.tau1 * node.k_tau;
      node.k_oye = static_cast<Real>(0.6);
      node.decay1 = std::exp(-dt / node.tau1);
      node.decay2 = std::exp(-dt / node.tau2);
      node.current[0] = static_cast<Real>(-2.0 - 0.04 * index);
      node.current[1] = static_cast<Real>(0.3 + 0.01 * index);
      node.future[0] = node.current[0] + static_cast<Real>(0.3);
      node.future[1] = node.current[1] - static_cast<Real>(0.1);
      node.intermediate[0] = -1.2;
      node.intermediate[1] = 0.5;
      node.induced[0] = -1.5;
      node.induced[1] = 0.2;
    }
    Kokkos::deep_copy(exec, device, input);
    ofk::dbemt::advance_batch(exec, dt, device);
    auto actual = Kokkos::create_mirror(Kokkos::HostSpace{}, device);
    Kokkos::deep_copy(exec, actual, device);
    exec.fence();
    for (std::size_t index = 0; index < count; ++index) {
      auto expected = input(index);
      scalar_step(dt, expected.tau1, expected.tau2, expected.k_tau, expected.k_oye,
                  expected.decay1, expected.decay2, expected.current, expected.future,
                  expected.intermediate, expected.induced);
      for (int component = 0; component < 2; ++component) {
        const auto matches = [](double lhs, double rhs) {
          return std::bit_cast<std::uint64_t>(lhs) == std::bit_cast<std::uint64_t>(rhs);
        };
        if (!matches(actual(index).intermediate[component], expected.intermediate[component]) ||
            !matches(actual(index).induced[component], expected.induced[component])) {
          std::fprintf(stderr, "DBEMT batch mismatch at node %zu, component %d\n", index, component);
          return false;
        }
      }
    }
  }
  return true;
}

int main(int argc, char** argv) {
  Kokkos::ScopeGuard guard(argc, argv);
  std::printf("DBEMT batch execution space: %s\n", Kokkos::DefaultExecutionSpace::name());
  return check_batch<float>(ofk_dbemt_step_r4) && check_batch<double>(ofk_dbemt_step_r8) ? 0 : 1;
}

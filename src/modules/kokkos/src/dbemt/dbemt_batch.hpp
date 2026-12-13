#pragma once

#include <Kokkos_Core.hpp>
#include "dbemt_discrete.hpp"

namespace ofk::dbemt {

template <typename Real>
struct DiscreteNode {
  Real tau1, tau2, k_tau, k_oye;
  double decay1, decay2;
  Real current[2], future[2];
  double intermediate[2], induced[2];
};

// The caller owns the batch and supplies time constants computed for each node.
// Updates are enqueued in exec. The caller orders any subsequent transfer.
template <typename ExecutionSpace, typename Real>
void advance_batch(const ExecutionSpace& exec, double dt,
                   Kokkos::View<DiscreteNode<Real>*, typename ExecutionSpace::memory_space> nodes) {
  using Policy = Kokkos::RangePolicy<ExecutionSpace, Kokkos::IndexType<std::size_t>>;
  Kokkos::parallel_for("ofk_dbemt_advance", Policy(exec, 0, nodes.extent(0)),
                      KOKKOS_LAMBDA(std::size_t index) {
    auto& node = nodes(index);
    advance(dt, node.tau1, node.tau2, node.k_tau, node.k_oye,
            node.decay1, node.decay2, node.current, node.future,
            node.intermediate, node.induced);
  });
}

}  // namespace ofk::dbemt

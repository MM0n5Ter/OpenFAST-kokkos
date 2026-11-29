// UA's public Fortran routines are per-node. Calling their arithmetic directly on the host
// avoids a launch per node. Independent nodes can also be supplied in one host-to-device batch.
#pragma once

#ifdef OFK_UA_STATION_OBJECT
#include <Kokkos_Macros.hpp>
#include <Kokkos_MathematicalFunctions.hpp>
#include <Kokkos_MinMax.hpp>

// The Fortran driver always passes one host station. Compile this entry into a
// separate object so its callers need only the math headers at build time.
#define OFK_UA_ENTRY(name, Input, Output, label, Body)                              \
  extern "C" int name##_station(int n, const Input* in, Output* out, int device) {  \
    if (n != 1 || device != 0 || !in || !out) return 1;                             \
    Body{}(*in, *out);                                                               \
    return 0;                                                                        \
  }
#else
#include "common/ofk_runtime.hpp"
#include <Kokkos_Core.hpp>

namespace ofk::ua {
template<class Input, class Output, class Evaluate>
int evaluate_nodes(int n, const Input* input, Output* output, int device,
                   const char* label, Evaluate evaluate) {
  if (n < 0 || (device != 0 && device != 1) || (n != 0 && (!input || !output))) return 1;
  if (n == 0) return 0;
  if (device == 0) {
    for (int i = 0; i < n; ++i) evaluate(input[i], output[i]);
    return 0;
  }

  try {
    ofk::ensure_initialized();
    if (!Kokkos::is_initialized() || Kokkos::is_finalized()) return 2;
    using Exec = Kokkos::DefaultExecutionSpace;
    using Unmanaged = Kokkos::MemoryTraits<Kokkos::Unmanaged>;
    Kokkos::View<const Input*, Kokkos::HostSpace, Unmanaged> host_input(input, n);
    Kokkos::View<Output*, Kokkos::HostSpace, Unmanaged> host_output(output, n);
    Kokkos::View<Input*, Exec> inputs(Kokkos::view_alloc(Kokkos::WithoutInitializing, "UA inputs"), n);
    Kokkos::View<Output*, Exec> outputs(Kokkos::view_alloc(Kokkos::WithoutInitializing, "UA outputs"), n);
    Kokkos::deep_copy(inputs, host_input);
    Kokkos::parallel_for(label, Kokkos::RangePolicy<Exec>(0, n), KOKKOS_LAMBDA(int i) {
      evaluate(inputs(i), outputs(i));
    });
    // Synchronous copy also fences the kernel before returning to the host caller.
    Kokkos::deep_copy(host_output, outputs);
    return 0;
  } catch (...) {
    return 2;
  }
}
}  // namespace ofk::ua

#define OFK_UA_ENTRY(name, Input, Output, label, Body)                        \
  extern "C" int name(int n, const Input* in, Output* out, int device) {      \
    return ofk::ua::evaluate_nodes(n, in, out, device, label, Body{});        \
  }
#endif

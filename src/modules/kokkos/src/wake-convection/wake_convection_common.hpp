// Unit wake-convection (OLAF wake time-stepping, package F): data shared by the C API (wake_convection.cpp)
// and the two mode TUs (wake_convection_{strict,fast}.cpp). Card: tests/wake-convection/unit.md;
// analysis: notes/olaf-convection-placement.md. Every file:line is on the pin 12fa3fc.
//
// Placement (decision D3): Kokkos::DefaultHostExecutionSpace on unmanaged views of the Fortran arrays,
// obtained through the generated type views (types/FVW_Views.hpp, decision #17). No device copy, no
// handle, no state between calls. Class B in both modes (decision D2): no FMA, serial mean order.
#pragma once

#include <Kokkos_Core.hpp>

#include <cstddef>
#include <vector>

#include "types/ofk_views.hpp"

namespace ofk_wc {

using ReKi = ofk::types::ReKi;
// OFK_WC_HOST_EXEC: test trees only (tests/wake-convection, -DOFK_WC_SERIAL=ON builds the L0 on Kokkos::Serial)
#ifdef OFK_WC_HOST_EXEC
using Exec = OFK_WC_HOST_EXEC;
#else
using Exec = Kokkos::DefaultHostExecutionSpace;
#endif
using UView3 = Kokkos::View<ReKi***, Kokkos::LayoutLeft, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
using UView2 = Kokkos::View<ReKi**, Kokkos::LayoutLeft, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>;

constexpr int FWnSpan = 1;  // FVW_Subs.f90:59, a module parameter

// A Fortran array: unmanaged view + the field's lower bounds; operator() takes Fortran indices.
struct F3 {
  UView3 v;
  int l0 = 1, l1 = 1, l2 = 1;
  bool alloc = false;
  int ub(int d) const { return (d == 0 ? l0 : d == 1 ? l1 : l2) + static_cast<int>(v.extent(d)) - 1; }
  int lb(int d) const { return d == 0 ? l0 : d == 1 ? l1 : l2; }
  ReKi& operator()(int i, int j, int k) const { return v(i - l0, j - l1, k - l2); }
};
struct F2 {
  UView2 v;
  int l0 = 1, l1 = 1;
  bool alloc = false;
  int ub(int d) const { return (d == 0 ? l0 : l1) + static_cast<int>(v.extent(d)) - 1; }
  int lb(int d) const { return d == 0 ? l0 : l1; }
  ReKi& operator()(int i, int j) const { return v(i - l0, j - l1); }
};

// Per wing: the continuous-state arrays (x, dxdt, k_i, x_tmp, states(i)) and the misc velocity arrays.
struct WingX {
  F3 rNW, rFW, eNW, eFW;
  F2 gNW, gFW;
};
struct WingM {
  F3 VindNW, VindFW, VwndNW, VwndFW;
};

// The parameters this unit reads (FVW_ParameterType), copied once per call.
struct Par {
  int nWings = 0, nNWMax = 0, nNWFree = 0, nFWMax = 0, nFWFree = 0, iNWStart = 1, WakeRegMethod = 0;
  ReKi kFrozenNWStart = 0, kFrozenNWEnd = 0;
  std::vector<int> nSpan;  // p%W(iW)%nSpan, index iW-1
};

using StateX = std::vector<WingX>;  // index iW-1, size p%nWings (or size(x%W) where the pin loops on it)

}  // namespace ofk_wc

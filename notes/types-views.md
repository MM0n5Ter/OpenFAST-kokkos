# Type views: C++ access to the registry types

Decision #17 (user, 2026-12-15): **Fortran owns the registry types; C++ gets generated views of the same memory.** This note is the design, the usage and the evidence. Numbers come from `tools/ofk-registry/regen.sh` and the `ofk_types_views` test (`tests/types-views/unit.md`).

## 1. What it is

The 28.8k lines of `*_Types.f90` in the AeroDyn module are written by OpenFAST's registry from about 2.3k lines of registry text. `tools/ofk-registry` compiles the pin's registry parser unmodified and adds a second back end. For each type it writes:

| Output | Where | Content |
|---|---|---|
| `<Mod>_Views.f90` | `src/modules/aerodyn/views/` | module `<Mod>_Views`: a `bind(C)` record per type, a routine that fills it from a Fortran object, and the generic `ofk_handle(x)` |
| `<Mod>_Views.hpp` | `src/modules/kokkos/src/types/` | namespace `ofk::types::<Mod>`: a view class per type, one accessor per field |
| `<Mod>_ViewsTest.{f90,cpp}` | `tests/types-views/gen/` | a round-trip test of every field |

Hand-written: `src/modules/nwtc-library/views/ofk_views_base.f90` and `src/modules/kokkos/src/types/ofk_views.hpp` (the array descriptor, the kinds, and the views of `MeshType`, which is not a registry type, and of `OutParmType`).

Covered: 9 modules, 140 types, 1,541 fields (`AirfoilInfo` 8, `UnsteadyAero` 12, `AeroAcoustics` 10, `BEMT` 11, `DBEMT` 12, `FVW` 25, `AeroDyn` 36, `AeroDyn_Inflow` 16, `AeroDyn_Driver` 10 types). Generated: 9.1k lines of Fortran, 5.6k of C++ headers, 20.4k of test. The generator and the two base files are 1.1k lines.

The pin's `*_Types.f90` are not changed, regenerated or replaced. Nothing here runs unless a shim calls it.

## 2. How a field is exposed

| Fortran field | C++ accessor returns | Notes |
|---|---|---|
| scalar integer, real, logical | `T&` into Fortran memory | `ReKi` follows `OPENFAST_DOUBLE_PRECISION`; `Logical` is the 4-byte Fortran logical |
| array of those | `Arr<T,R>` | `a(i,j)` takes Fortran indices with the field's own lower bounds; `data()`, `extent(d)`, `lbound(d)`, `size()`, `allocated()`, `has_data()` |
| character scalar / array | `Str` / `StrArr<R>` | pointer and length, blank padded; `str()` trims, `assign()` pads |
| nested type with a view | its view class | built on use: one more call into Fortran. `<field>_handle()` gives the nested object's address without building its view |
| array of such a type | `ArrOf<U,R>` | `a(i)` builds the element's view; `a.handle(i)` is the element's address only |
| `MeshType` | `ofk::types::MeshType` | node data only (positions, motions, loads) |
| `OutParmType` | `ofk::types::OutParmType` | hand-written like `MeshType`: `Indx`, `Name`, `Units`, `SignM` |
| other framework types | `Opaque` | a handle to pass back to Fortran: mesh mapping, flow field, linearization variables, file tables. About 50 fields |

`allocated()` is Fortran's `allocated`/`associated`: false for an unallocated or unassociated field, true for an allocated one with no elements. `has_data()` is false also when the array is empty or (pointer fields) not contiguous; `data()` is then null. An unassociated nested type gives a null handle.

## 3. Use in a shim

```fortran
use AeroDyn_Views, only: ofk_handle
call ofk_rot_calc(ofk_handle(p), ofk_handle(m), ofk_handle(y))   ! bind(C) routine taking type(c_ptr), value
```

```cpp
#include "types/AeroDyn_Views.hpp"
extern "C" void ofk_rot_calc(void* ph, void* mh, void* yh) {
  ofk::types::AeroDyn::RotParameterType p(ph);
  ofk::types::AeroDyn::RotMiscVarType m(mh);
  const int nb = p.NumBlades();
  auto bemt_p = p.BEMT();              // BEMT_ParameterType view
  auto chord = bemt_p.chord();         // Arr<ReKi,2>
  for (int k = 1; k <= nb; ++k) m.SigmaCavit()(1, k) = chord(1, k);   // access only, not physics
}
```

This replaces the hand-written argument lists and pack/unpack blocks of the existing shims. Existing shims are not converted by this change.

## 4. Rules

1. **A view is a snapshot of addresses.** Build it again after Fortran allocates, deallocates or moves a field. Building one costs a call into Fortran that writes one record (64 bytes per array field); build it once per routine, not per node.
2. **Views own nothing** and never allocate. Allocation, copy, destroy, pack/unpack and interpolation of the types stay in the pin's generated Fortran.
3. **`ofk_handle(x)` on an argument that is not `TARGET`.** The standard leaves the address undefined after the call returns; we use it only during the call, and gfortran passes a derived-type scalar by reference. Declare the dummy `TARGET` in new shims where the interface gate allows it.
4. **Hot loops take raw pointers** (`data()`) or wrap them in an unmanaged `Kokkos::View` in the kernel; `operator()` is for glue. Define `OFK_VIEWS_BOUNDS_CHECK` to check indices (the test does).
5. **Pointer array fields that are not contiguous** have `allocated()` true and `has_data()` false; none occur in the test.
6. Views are built only with `OPENFAST_KOKKOS=ON`. The `OFF` configuration is the plain overlay (gate A5).
7. Maximum rank is 5 (`OFK_MAXRANK`); the generator stops on a higher one.
8. **Link anchor.** Only C++ calls the view routines, and `ofk_kernels` is last on the link line, so the linker would not take a view module out of its static library. The Fortran side of a shim calls `ofk_views_anchor_<Mod>()` once (it does nothing); that anchor calls those of the modules its types use. A CMake link dependency from `ofk_kernels` back to the Fortran libraries is not an option: it makes a cycle, and CMake then no longer orders the Fortran module builds (a clean build failed on `aerodyn_types.mod`).

## 5. Build and regeneration

`src/cmake/ofk_views.cmake` (called by the overlay) adds the base module to `nwtclibs` and each `<X>_Views.f90` to the target that compiles `<X>_Types.f90`. The generated files are checked in, as OpenFAST checks in its `*_Types.f90`.

```bash
tools/ofk-registry/regen.sh            # rewrite the generated files
tools/ofk-registry/regen.sh --check    # fail if they are stale (ctest ofk_types_views_regen)
```

To add a module, append it to `MODS` in `regen.sh`; if it lives outside `modules/aerodyn`, also give its registry path there.

## 6. What this does not do

- C++ does not own the data, so the Fortran types and the framework entry points (`AD_Init`, `AD_CalcOutput`, ...) stay.
- No view exists for the framework types other than `MeshType`, or for `AeroDyn_Inflow_C_Binding`.
- The per-step glue of `AeroDyn.f90` is the first code on the views (`tests/ad-glue/unit.md`). Setup, I/O and the existing kernels' shims are not converted.

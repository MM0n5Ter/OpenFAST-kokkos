# ad-glue: the per-step glue of AeroDyn.f90 in C++, on the type views

Status: **done on the CPU (2026-12-15).** First unit written on the generated type views ([notes/types-views.md](../../notes/types-views.md), decision #17). Base `a170da0`, pin `12fa3fc`. Results below come from the scripts in this directory.

## What it is

The control flow of the AeroDyn step (pin `AeroDyn.f90`), as plain C++ (`src/modules/kokkos/src/ad-glue/ad_glue.cpp`, no Kokkos):

| Routine | Pin lines | What the C++ does itself |
|---|---|---|
| `AD_CalcOutput` | `:2329-2407` | call order, rotor loops, early return on error; the wake-wind slices of units `ad-wind` and `wake-wind` |
| `RotCalcOutput` | `:2409-2522` | call order and the option tests; zeroes `y%NacelleLoad%Force/Moment` through the mesh view |
| `RotWriteOutputs` | `:2524-2614` | `y%WriteOutput(i) = SignM * AllOuts(Indx)`, the AeroAcoustics copies, the zero tail, `x_hat_disk`, the `R_li` slice per blade |
| `SetInputs` | `:3323-3354` | call order |
| `AD_CalcConstrStateResidual`, `RotCalcConstrStateResidual` | `:3201-3279` | rotor loop, the `allocated(z_residual%BEMT%phi)` test |
| `RotCalcContStateDeriv` | `:3282-3319` | call order |

`RotCavtCrit` was on the list in `notes/progress.md`; it is already a kernel of unit `rotor-outputs` and is called as it is.

Every other routine the glue calls stays where it is (Fortran, or Fortran with its own shim to a kernel). The C++ reaches them through 29 `bind(C)` routines (`ofk_ad_glue_thunks.inc`, compiled inside module `AeroDyn`): each turns the addresses it receives into Fortran pointers and makes the pin's call with the pin's arguments.

## How the views are used

- The overlay `AeroDyn.f90` has a 6-line shim at the top of each of the 7 routines: `if (ofk_adg_enabled() /= 0) then; call ofk_adg_<routine>(t, ofk_handle(u), ofk_handle(p), ...); return; end if`. No argument is packed or copied. `OFK_ADG=fortran` selects the pin's body, which is unchanged below the shim.
- The C++ builds views from the handles (`AD::AD_ParameterType p(ph)`), reads options (`p.Wake_Mod()`, `p.rotors()(iR)`, `p_AD.SectAvg()`), indexes arrays of types (`m.Inflow().handle(1)`, `u.rotors()(iR)`), takes addresses of nested objects for the thunks (`p.BEMT_handle()`), and reads and writes data (`y.WriteOutput()`, `m.AllOuts()`, `p.OutParam()(i).SignM()`, `u.HubMotion().Orientation()`, `m.R_li()`).
- Errors: `ofk::Err` (`common/ofk_errstat.hpp`) reproduces NWTC's `SetErrStat` on `std::string`, including the truncation to the length of the Fortran variable. `RotWriteOutputs` in the pin never initialises `ErrStat`/`ErrMsg`; the C++ keeps that (it accumulates onto the caller's previous status).

What the views needed for this, added here:

| Addition | Why |
|---|---|
| `alloc` flag in the array descriptor; `allocated()` is now Fortran's, `has_data()` the old meaning | `RotCalcConstrStateResidual` tests `allocated(phi)`; the old `allocated()` was false for an empty allocated array |
| `<field>_handle()` for nested types, `ArrOf::handle(i)` | pass an object back to Fortran without building its view |
| hand-written view of `OutParmType` (NWTC library type) | `p%OutParam(i)%Indx`, `%SignM` |
| link anchors `ofk_views_anchor_<Mod>` | only C++ calls the view routines, so the linker dropped the view modules of the other libraries (types-views.md rule 8) |

## Equivalence

Declared class: **B** (bitwise) for every output, both precisions; the glue has no floating-point arithmetic of its own except `real(SignM) * AllOuts(Indx)` (one exact product) and copies. There is no strict/fast split: one translation unit, default flags of `ofk_kernels` (`-ffp-contract=off`).

## Results (login node and `med`, GNU 12.3, Kokkos 5.3.0 OpenMP build, double precision unless said)

| Check | Script | Result |
|---|---|---|
| Fortran glue against C++ glue in one binary, 33 cases (27 of unit `ad-wind`'s table + 6 added here): every output file byte-identical, plus the full-precision `OFK_ADW_DUMP` | `l0_adg.sh` | **PASS 33/33**; the two Fortran runs of each case are also identical |
| Entry points no r-test reaches: `AD_CalcConstrStateResidual` (4 calls, unallocated and allocated residual) and `AD_CalcOutput` with `NeedWriteOutput` present | `resid.sh` (`resid_test.f90`) | **PASS**: `phi` 30 x 3 bitwise equal, max residual 5.7e-2; 106 output channels equal |
| `ofk::Err::set` against `SetErrStat`: 20,000 random sequences, 90,576 calls, 62,434 with the variable full (truncation) | ctest `ofk_ad_glue_errstat` | **PASS**, 0 failures |
| Error path: tower strike, fatal error through `SetDisturbedInflow` → `SetInputs` (C++) → `AD_UpdateStates`; all runs abort, stdout equal after masking wall-clock text, files equal | `errpath.sh` (F = 3.8, 3.9) | **PASS** both |
| Mutations: 21 (19 in `ad_glue.cpp`, 2 in the shims), each on a copy of the sources with its own build tree | `mutate.py` | **21/21 caught**; restored tree passes |
| Clean build of a fresh tree (the mutation copy) | `mutate.py` baseline | builds (this is what found the link-cycle bug, see below) |
| Type views after the changes: 140 types, 1,541 fields, `MeshType`, `OutParmType`, allocation states | ctest `ofk_types_views`, `ofk_types_views_regen` | PASS |
| ctest `^ad_\|^ua_\|utest\|OLAF$\|UA4\|UA6` on the `omp` tree | — | 31 of 32; `py_ad_B1n2_OLAF` fails on `import driver_utilities` (known build-dir layout issue, `notes/overlay.md` §4.3) |
| P2, whole-run wall time on `med` (Xeon Gold 6448Y, 1 thread, 5 runs each, modes alternated; job 2820195) | `timing.sbatch` | ratio C++/Fortran of the minima: bem 1.014, dbemt 1.006, gs 1.013, shutdown 1.005, glue5mw 1.003, mhkfix 1.000, multi 0.988 |
| A5: `off` build of `aerodynlib` against the pin (`tests/overlay/a5.sh`) | — | **PASS** for this unit: 76 `.mod` identical, 0 different; `AeroDyn.f90.o` differs in 3 of 101,734 disassembly lines, all source-line immediates (as in units S1-S6); 0 view files in the `off` configuration. `AeroDyn_IO`, `BEMTUncoupled`, `FVW_Subs`, `FVW_BiotSavart` and `mod_root1dim` objects also differ; this unit does not touch those files |
| Single precision (`omp`, `-DDOUBLE_PRECISION=OFF`) | — | builds; **PASS**: type views, `ofk::Err` test, `resid.sh`, `errpath.sh` (F = 3.8) and `l0_adg.sh` on 7 cases (bem, bemneg, bemnodal, gs, mhkfix, olaf, multi) |

**P2 reading.** The C++ glue is between 1.2 % faster and 1.4 % slower over a whole run; the two short cases (0.29 s and 1.8 s, start-up included) show the 1.3-1.4 %. The cost is the view construction per call (one Fortran call per view built, plus one per selected output channel for `OutParam`). It is not optimised; if it matters, the per-rotor views can be cached in the per-instance handle.

### Mutations and the cases that catch them

The first run caught 12 of 21. The 9 misses were not weak comparisons: the r-tests in the table never turn those options on. Cases and tests added until each was caught:

| Missed mutation | Why it was missed | Added |
|---|---|---|
| sign multiplier dropped | no channel with a minus sign | `bemneg` (`"-RtAeroFxh"`), `gluelinout` |
| `x_hat_disk` transposed; `R_li` of blade 1 for all blades | no blade-node channel in the local-polar system; 1 blade output | `bemnodal` (`Fxl`, `Fyl`, `VDisxl`, `VUndyl`, 3 blades) |
| nacelle force not zeroed | no case with nacelle drag | `gluenac`, `gluemhknac` (r-tests `*_wNacDrag`) |
| sector average skipped | no case with `SectAvg` | `gluesect` (r-test `AWT_YFix_WSt`) |
| absent `NeedWriteOutput` read as false (shim of `RotCalcOutput`) | the linear r-test has an empty AeroDyn `OutList` | `gluelinout` |
| three in `RotCalcConstrStateResidual`; `NeedWriteOutput` inverted in the `AD_CalcOutput` shim | no caller in OpenFAST | `resid_test.f90` |

Not mutated, because the pin cannot reach it: the AeroAcoustics block of `RotWriteOutputs` (`p%AA%numOuts` is 0 whenever `AA_OutputToSeparateFile`, a `.true.` parameter, `AeroAcoustics_IO.f90:15`). That block is translated but **not exercised by any test**.

## Found on the way

- **Link cycle.** My first fix for the dropped view modules was a CMake link dependency from `ofk_kernels` back to the Fortran libraries. Incremental builds passed; the clean build of the mutation copy failed on `aerodyn_types.mod`, because CMake no longer orders targets inside a dependency cycle. Replaced by the link anchors.
- **The pin's `RotWriteOutputs` leaves `ErrStat`/`ErrMsg` undefined** when it has nothing to report (`:2524-2614`: no initialisation). Callers pass their `ErrStat2` of the previous call, so a warning from the call before it would be reported twice. Kept as it is (class B); not reported upstream.
- `AD_CalcConstrStateResidual` and `AD_JacobianPConstrState` are public and have no caller in OpenFAST.

## Not tested

- CUDA configurations: the glue is host code and has no device part, but no CUDA tree was built with it.
- The full 209-case regression and the `fomp` configuration.
- An error that climbs through `AD_CalcOutput`/`RotCalcOutput` at system level (the strike case fails in `AD_UpdateStates` → `SetInputs`). Those `SetErrStat` chains are covered only by the `ofk::Err` test and by reading.
- The AeroAcoustics output block (dead in the pin, above).
- Output files hold 8 significant digits (`.out`) or compressed values (`.outb`); `WriteOutput` itself is compared at full precision only in `resid_test` (106 channels).
- Compilers other than GNU 12.3.

## Files

| File | Content |
|---|---|
| `src/modules/kokkos/src/ad-glue/ad_glue.cpp`, `ad_glue.hpp` | the glue, its C API |
| `src/modules/kokkos/src/ad-glue/ofk_ad_glue.inc`, `ofk_ad_glue_thunks.inc` | Fortran interfaces of the C API; the thunks |
| `src/modules/kokkos/src/common/ofk_errstat.hpp` | `SetErrStat` in C++ |
| `src/modules/aerodyn/src/AeroDyn.f90` | 7 shims, 2 includes, 2 `use` lines |
| `src/modules/kokkos/src/types/ofk_views.hpp`, `src/modules/nwtc-library/views/ofk_views_base.f90`, `tools/ofk-registry/gen_views.cpp` and the regenerated views | the additions listed above |
| `tests/ad-glue/` | `l0_adg.sh`, `resid.sh` + `resid_test.f90`, `errstat_test.{f90,cpp}`, `errpath.sh`, `mutate.py`, `timing.sbatch`, `test.cmake` |

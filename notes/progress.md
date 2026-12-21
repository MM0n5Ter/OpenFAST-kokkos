# Progress tracker: AeroDyn module to C++

Updated 2026-12-20. Update this file whenever a unit changes state or a branch is merged.
Line counts are from the pin (`deps/openfast` at `12fa3fc`, `wc -l`). The per-routine split of
`AeroDyn.f90` is an estimate made by hand from the routine list, not a script output.

States: **done** = kernels in C++, wired into the overlay, system gates passed, on the integration branch.
**kernels** = C++ and L0 tests exist but are not wired in, or gates are still open.
**branch** = on a colleague branch, not yet on `main`. **none** = Fortran only.

Integration branch: `main`. `unit5-aerodyn-step` and `codex/airfoilinfo` (which contains `codex/unsteadyaero-start`) were merged into it on 2026-12-15 (`b436339`).

## Now

| Item | State |
|---|---|
| Type views (decision #17) | done on `main`: generator, 9 modules / 140 types / 1,541 fields, round-trip test (`notes/types-views.md`). First user: unit `ad-glue` |
| Per-step glue of `AeroDyn.f90` on the views (unit `ad-glue`) | done on the CPU: 7 routines in plain C++, 33/33 cases byte-identical to the Fortran glue, 21/21 mutations caught (`tests/ad-glue/unit.md`). CUDA trees and the full regression not run |
| Apply `src/modules/Aero_Dyn_Setup_Linear/patches/job1-AeroDyn.patch` to the overlay | not started. The patch is against the pin and rewrites about 8.8k lines in 5 hunks; hand merge with our shim blocks |
| One layout and one build configuration for every port | not started. AeroAcoustics is in its own folder, AirfoilInfo is opt-in through `tests/airfoilinfo/overlay.cmake`, the setup port is patches |
| System gates on the merged tree | partial: one `omp` build and 31/32 AeroDyn, UA and OLAF ctest cases on 2026-12-15; the full gate set has not been run |

## AeroDyn.f90 (8,479 lines)

| Part | Routines | Lines (est.) | Target | State | Unit / where |
|---|---|---|---|---|---|
| Wind routing, wake skip | `AD_CalcWind*`, `AD_UpdateStates`, `SetInputsForFVW` | 480 | Fortran restructure | done | `ad-wind`, `wake-wind` |
| Tower influence | `TwrInfl*`, `CalculateTowerInfluence`, `getLocalTowerProps`, `CheckTwrInfl` | 555 | Kokkos (host) | done | `tower-influence` |
| Ground/surface influence | `GSInfl*`, `CalculateGSInfluence`, `getLocalGSProps`, `CheckGSInfl` | 606 | Kokkos (host) | done | `gs-influence` |
| BEMT inputs | `SetSectAvgInflow`, `SetDisturbedInflow`, `DiskAvgValues`, `SetInputsForBEMT` | 579 | Kokkos (host) | done | `bemt-inputs` |
| Buoyancy, added mass | `RotCalcBuoyantLoads`, `RotCalcAddedMassInertiaLoads` | 525 | Kokkos (host) | done | `mhk-loads` |
| Rotor outputs | `SetOutputsFromBEMT/FVW`, nacelle drag, tail fin, mesh orientation | 560–780 | Kokkos (host) | done | `rotor-outputs` |
| Per-step glue | `AD_CalcOutput`, `RotCalcOutput`, `RotWriteOutputs`, `SetInputs`, state residuals and derivatives (`RotCavtCrit` is in `rotor-outputs`) | 550 | plain C++ on the type views | done | `ad-glue` |
| Setup, validation, init | `AD_Init`, `Init_*`, `SetParameters`, `ValidateInputData`, `AD_End` | 3,060 | plain C++ | kernels (as patches on `main`, not applied) | `Aero_Dyn_Setup_Linear` |
| Linearization | `AD_InitVars`, `*Jacobian*`, `Compute_dX/dY` | 1,160 | plain C++ | kernels (same folder; coverage not yet read) | `Aero_Dyn_Setup_Linear` |

## Rest of the module (78.9k lines in total)

| Files | Lines | Target | State | Owner / where |
|---|---|---|---|---|
| `BEMT.f90`, `BEMTUncoupled.f90`, `DBEMT.f90`, `mod_root1dim.f90` | 5.0k | Kokkos | kernels (CPU acceptance recorded, gates remaining) | Haokun Wu, `main`: `bemt`, `dbemt` |
| `UnsteadyAero.f90` | 4.3k | Kokkos | kernels wired in for ten numerical routines; init, history, integrators, Jacobian and I/O stay Fortran; 7 of 30 performance pairs miss their gate | jwkl0990-glitch, `main`: `unsteadyaero` |
| `AirfoilInfo.f90` | 2.2k | plain C++ setup, Kokkos lookups | kernels, opt-in only (`tests/airfoilinfo/overlay.cmake`); the standard build runs the Fortran path | jwkl0990-glitch, `main`: `airfoilinfo` |
| `AeroAcoustics*.f90` | 3.7k | C++ | kernels (own folder `src/modules/AeroAcoustics`, not the overlay layout) | Yue Pan / OneYaYa, `main` |
| FVW: induced velocity, Biot–Savart, treecode, circulation solve | part of 7.8k | Kokkos (GPU) | done | units 1–4 |
| FVW: wake convection, `FVW.f90` glue, `FVW_IO.f90` | rest of 7.8k + 0.8k | Kokkos / plain C++ | wake convection: **kernels** (K1–K7 in Kokkos host space behind shims; L0 strict and fast = pin bitwise DP/SP, 82/82 mutants caught, BAR smoke strict byte-identical; system-gate phase skipped by the user (2026-12-20); [placement](olaf-convection-placement.md), [card](../tests/wake-convection/unit.md)). Glue and `FVW_IO`: none | us |
| `AeroDyn_IO.f90`, `AeroDyn_IO_Params.f90`, `AeroDyn_AllBldNdOuts_IO.f90`, `AA_IO` | 7.9k | plain C++ | none, except the `SetOutParam` channel lookup and the ordinary write outputs (`Calc_WriteOutput`), both host C++ on `main` | Haokun Wu: `aerodyn-setoutparam`, `aerodyn-calc-write-output` |
| C binding, `AeroDyn_Inflow.f90` | 4.2k | plain C++ | none | — |
| Drivers and tests | 6.3k | plain C++ | none, except the AeroAcoustics driver | — |
| Generated `*_Types.f90` (registry) | 28.8k | stay Fortran; C++ views generated from the registry (decision #17) | views done for 9 modules; not yet used by any routine | `tools/ofk-registry`, `tests/types-views` |

## What stands between "kernels behind shims" and "module in C++"

1. **Types.** Decided (#17): Fortran owns the registry types and C++ uses generated views, so a ported routine no longer needs a hand-written pack and unpack. Existing shims still have theirs. The per-step glue (`ad-glue`) is the first routine set written on the views.
2. **Glue and setup in plain C++.** No Kokkos: serial host code (user direction, 2026-12-13).
3. **Framework dependencies.** Meshes, mesh mapping, the linearization variable system and file parsing are in the NWTC library, outside this module.

## Open decisions (user)

- Decision #16 (AeroDyn step in the Kokkos host execution space; device path for correctness only): recorded, not confirmed.
- Upstream reports (tower/ground clearance quirk, CPU-dependent `matmul`, InflowWind IEEE fix, OLAF out-of-bounds write with `nNWPanels=0` and `WakeAtTE`, `FVW.f90:1006`, card `wake-convection` C28): nothing sent.

## Log

| Date | Event |
|---|---|
| 2026-12-13 | Unit 5 S1–S6 complete and pushed (`661ab6f`). Fetched `main` (+9 commits) and two colleague branches. |
| 2026-12-13 | `origin/main` merged; regression gate passed on the merged tree; pushed. |
| 2026-12-15 | `unit5-aerodyn-step` and `codex/airfoilinfo` merged into `main` and pushed (`b436339`); AirfoilInfo guard fixed for the standard build. |
| 2026-12-15 | Decision #17; type views generated and tested on branch `ofk-types`. |
| 2026-12-15 | Type views merged into `main` and pushed. Unit `ad-glue`: the per-step glue in C++ on the views. |
| 2026-12-15 | **branch** `codex/nodal-main`, local `f402f20` includes `afd8249`. [All-blade node output](../tests/aerodyn-calc-write-all-bld-nd-output/unit.md) passed the comparative CPU strict regression after retries. One transient repeat failure is recorded. Other system configurations remain open. |
| 2026-12-15 | Benchmark 2 (package B, cylinder flow) assigned to Haokun Wu and deferred. Coordinate Phase VI measurements with package C when scheduled. |
| 2026-12-16 | **branch** `codex/nodal-main` completed the remaining CPU runs. [OFF and omp-fast pass R6](../tests/aerodyn-calc-write-all-bld-nd-output/unit.md). The fomp-strict AeroDyn test abort also reproduces on upstream `afd8249`. Team Slurm results are unconfirmed and branch CUDA coverage remains open. |
| 2026-12-16 | **branch** `codex/nodal-main` cleared the local GNU fomp R6 blocker. The registered AeroDyn unit test passed with one and four threads after serializing only test-drive dispatch. Team results and branch CUDA coverage remain open. |
| 2026-12-20 | `codex/benchmark-2` (cylinder flow, CPU) fast-forwarded and `codex/benchmark-3` (Phase VI and BAR, CPU and H100) merged into `main`. Benchmark-only changes (`benchmarks/`, top-level README); no source changed. |
| 2026-12-20 | Unit `wake-convection` (package F) analysed: Kokkos kernels in the host execution space on the Fortran-owned state (device needs a later residency unit), all class B, 27 audit items; RK4 and the frozen near wake have no r-test case. Decisions D1–D4 open. |
| 2026-12-20 | `wake-convection` port + L0 + shim phase (CPU): K1–K7 (derivative, Euler, RK4 stages, interpolation, propagation, ground clamp, wind-point pack/unpack) ported; L0 bitwise vs pin in strict and fast, DP and SP, Serial and OpenMP 1/4/8 threads; 82/82 mutants; A1/A2/A5/A6 pass; `ad_BAR_OLAF` strict byte-identical on 4 decks (base, RK4, frozen NW, FreeWakeStart). New audit C28 (pin out-of-bounds write). Next: system gates on `med`. |

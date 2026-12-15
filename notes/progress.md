# Progress tracker: AeroDyn module to C++

Updated 2026-12-13. Update this file whenever a unit changes state or a branch is merged.
Line counts are from the pin (`deps/openfast` at `12fa3fc`, `wc -l`). The per-routine split of
`AeroDyn.f90` is an estimate made by hand from the routine list, not a script output.

States: **done** = kernels in C++, wired into the overlay, system gates passed, on the integration branch.
**kernels** = C++ and L0 tests exist but are not wired in, or gates are still open.
**branch** = on a colleague branch, not yet on `main`. **none** = Fortran only.

Integration branch: `unit5-aerodyn-step` (pushed). `origin/main` (`4bbe466`) was merged into it on 2026-12-13.

## Now

| Item | State |
|---|---|
| Merge `origin/main` (`4bbe466`) into `unit5-aerodyn-step` | done. Tree `ov14-omp`, job 2747325: R6 61/63 in 8 runs (the pin's 2 failures), before/after 561 files with 2 volatile, all unit L0 and system checks pass. Against the pre-merge run (job 2744404) every `.outb` data array is equal; text files differ only in dates, build paths and line order of the linearization frequency lists |
| Apply `src/modules/Aero_Dyn_Setup_Linear/patches/job1-AeroDyn.patch` to the overlay | not started. The patch is against the pin and rewrites about 8.8k lines in 5 hunks; hand merge with our shim blocks |
| Merge `codex/unsteadyaero-start`, `codex/airfoilinfo` | waiting for their owner to land them on `main` |

## AeroDyn.f90 (8,479 lines)

| Part | Routines | Lines (est.) | Target | State | Unit / where |
|---|---|---|---|---|---|
| Wind routing, wake skip | `AD_CalcWind*`, `AD_UpdateStates`, `SetInputsForFVW` | 480 | Fortran restructure | done | `ad-wind`, `wake-wind` |
| Tower influence | `TwrInfl*`, `CalculateTowerInfluence`, `getLocalTowerProps`, `CheckTwrInfl` | 555 | Kokkos (host) | done | `tower-influence` |
| Ground/surface influence | `GSInfl*`, `CalculateGSInfluence`, `getLocalGSProps`, `CheckGSInfl` | 606 | Kokkos (host) | done | `gs-influence` |
| BEMT inputs | `SetSectAvgInflow`, `SetDisturbedInflow`, `DiskAvgValues`, `SetInputsForBEMT` | 579 | Kokkos (host) | done | `bemt-inputs` |
| Buoyancy, added mass | `RotCalcBuoyantLoads`, `RotCalcAddedMassInertiaLoads` | 525 | Kokkos (host) | done | `mhk-loads` |
| Rotor outputs | `SetOutputsFromBEMT/FVW`, nacelle drag, tail fin, mesh orientation | 560–780 | Kokkos (host) | done | `rotor-outputs` |
| Per-step glue | `AD_CalcOutput`, `RotCalcOutput`, `RotWriteOutputs`, `SetInputs`, state residuals and derivatives, `RotCavtCrit` | 550 | plain C++ | none | — |
| Setup, validation, init | `AD_Init`, `Init_*`, `SetParameters`, `ValidateInputData`, `AD_End` | 3,060 | plain C++ | kernels (as patches on `main`, not applied) | `Aero_Dyn_Setup_Linear` |
| Linearization | `AD_InitVars`, `*Jacobian*`, `Compute_dX/dY` | 1,160 | plain C++ | kernels (same folder; coverage not yet read) | `Aero_Dyn_Setup_Linear` |

## Rest of the module (78.9k lines in total)

| Files | Lines | Target | State | Owner / where |
|---|---|---|---|---|
| `BEMT.f90`, `BEMTUncoupled.f90`, `DBEMT.f90`, `mod_root1dim.f90` | 5.0k | Kokkos | kernels (CPU acceptance recorded, gates remaining) | Haokun Wu, `main`: `bemt`, `dbemt` |
| `UnsteadyAero.f90` | 4.3k | Kokkos | branch | jwkl0990-glitch, `codex/unsteadyaero-start` |
| `AirfoilInfo.f90` | 2.2k | plain C++ setup, Kokkos lookups | branch | jwkl0990-glitch, `codex/airfoilinfo` |
| `AeroAcoustics*.f90` | 3.7k | C++ | kernels (own folder `src/modules/AeroAcoustics`, not the overlay layout) | Yue Pan / OneYaYa, `main` |
| FVW: induced velocity, Biot–Savart, treecode, circulation solve | part of 7.8k | Kokkos (GPU) | done | units 1–4 |
| FVW: wake convection, `FVW.f90` glue, `FVW_IO.f90` | rest of 7.8k + 0.8k | Kokkos / plain C++ | none ("OLAF's unfinished jobs") | us |
| `AeroDyn_IO.f90`, `AeroDyn_IO_Params.f90`, `AeroDyn_AllBldNdOuts_IO.f90`, `AA_IO` | 7.9k | plain C++ | none, except `SetOutParam` channel lookup (kernels, `main`) | Haokun Wu for `SetOutParam` |
| C binding, `AeroDyn_Inflow.f90` | 4.2k | plain C++ | none | — |
| Drivers and tests | 6.3k | plain C++ | none, except the AeroAcoustics driver | — |
| Generated `*_Types.f90` (registry) | 28.8k | registry back end that emits C++ | none | — |

## What stands between "kernels behind shims" and "module in C++"

1. **Types.** State lives in registry-generated Fortran types. Until C++ owns the data, every routine keeps a Fortran side that packs and unpacks. Needs a decision (open).
2. **Glue and setup in plain C++.** No Kokkos: serial host code (user direction, 2026-12-13).
3. **Framework dependencies.** Meshes, mesh mapping, the linearization variable system and file parsing are in the NWTC library, outside this module.

## Open decisions (user)

- Types: registry back end for C++ structs, or keep Fortran types and shims.
- Decision #16 (AeroDyn step in the Kokkos host execution space; device path for correctness only): recorded, not confirmed.
- Upstream reports (tower/ground clearance quirk, CPU-dependent `matmul`, InflowWind IEEE fix): nothing sent.

## Log

| Date | Event |
|---|---|
| 2026-12-13 | Unit 5 S1–S6 complete and pushed (`661ab6f`). Fetched `main` (+9 commits) and two colleague branches. |
| 2026-12-13 | `origin/main` merged; regression gate passed on the merged tree; pushed. |

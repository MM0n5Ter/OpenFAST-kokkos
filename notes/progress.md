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
| Apply `src/modules/Aero_Dyn_Setup_Linear/patches/job1-AeroDyn.patch` to the overlay | partly done on `ofk/ad-setup-linear` (2026-12-20). The patches are **not** against the pin (pre-GS OpenFAST); 19 routines whose base equals the pin applied, 2 kept from main, 14 need the C++ regenerated (`tests/ad-setup-linear/unit.md` §1) |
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
| Setup, validation, init | `AD_Init`, `Init_*`, `SetParameters`, `ValidateInputData`, `AD_End` | 3,060 | plain C++ | partly applied on `ofk/ad-setup-linear` (2026-12-20): 15 of 25 setup routines (2 more kept from main); `AD_Init`, `Init_MiscVars/y/u/RotInflow`, `SetParameters`, `ValidateInputData`, `ParsePrimaryFileInfo` not applied (C++ translated from a pre-pin OpenFAST without GS); smoke byte-identical, init dump partial | `tests/ad-setup-linear/unit.md` |
| Linearization | `AD_InitVars`, `*Jacobian*`, `Compute_dX/dY` | 1,160 | plain C++ | partly applied (2026-12-20): `AD_JacobianPDiscState`, `AD_VarsPackExtInput`, `Compute_dY/dX`; `AD_InitVars` and the `*Jacobian*` P-input/cont/constr routines not applied (pre-pin base); 4 linearization r-tests give the pin's `.lin` | `tests/ad-setup-linear/unit.md` |

## Rest of the module (78.9k lines in total)

| Files | Lines | Target | State | Owner / where |
|---|---|---|---|---|
| `BEMT.f90`, `BEMTUncoupled.f90`, `DBEMT.f90`, `mod_root1dim.f90` | 5.0k | Kokkos | kernels (CPU acceptance recorded, gates remaining) | Haokun Wu, `main`: `bemt`, `dbemt` |
| `UnsteadyAero.f90` | 4.3k | Kokkos | kernels wired in for ten numerical routines; init, history, integrators, Jacobian and I/O stay Fortran; 7 of 30 performance pairs miss their gate | jwkl0990-glitch, `main`: `unsteadyaero` |
| `AirfoilInfo.f90` | 2.2k | plain C++ setup, Kokkos lookups | kernels, opt-in only (`tests/airfoilinfo/overlay.cmake`); the standard build runs the Fortran path | jwkl0990-glitch, `main`: `airfoilinfo` |
| `AeroAcoustics*.f90` | 3.7k | C++ | kernels (own folder `src/modules/AeroAcoustics`, not the overlay layout) | Yue Pan / OneYaYa, `main` |
| FVW: induced velocity, Biot–Savart, treecode, circulation solve | part of 7.8k | Kokkos (GPU) | done | units 1–4 |
| FVW: wake convection, `FVW.f90` glue, `FVW_IO.f90` | rest of 7.8k + 0.8k | Kokkos / plain C++ | wake convection: **kernels** (K1–K7 in Kokkos host space behind shims; L0 strict and fast = pin bitwise DP/SP, 82/82 mutants caught, BAR smoke strict byte-identical; system-gate phase skipped by the user (2026-12-20); [placement](olaf-convection-placement.md), [card](../tests/wake-convection/unit.md)). Rest of OLAF (unit `olaf-rest`, [placement](olaf-rest-placement.md), [card](../tests/olaf-rest/unit.md)): cut into S1–S7; **S1 per-step glue** (`FVW_UpdateStates`, CCSR, `FVW_CalcOutput`, UA wrappers) in plain C++ on the views, L0 22/22 bitwise DP (in-binary A/B), smoke vs pin bitwise on 4 decks, A1/A2/A6 pass; L0 also 4/4 glue cases DP and 22/22 SP, A5 pass; re-evaluation branch not reached; mutations and system gate deferred (cluster jobs skipped by the user). **S3 wake packers** (Kokkos host space: convecting-point pack/unpack, `PackPanelsToSegments`, `SegmentsToPartWrap`, grid wind and grid packs) and **S2 host routines on the benchmark path** (plain C++: `Wings_Panelling`, `Map_LL_NW`, `Map_NW_FW` with `PlaceTipRoot`, `DistributeRequestedWind_LL`, lifting-line pack/unpack, `FVW_AeroOuts`, `AlphaVrel_Generic`) behind shims (2026-12-21): L0 bitwise vs the pin's bodies in one binary, DP 26/26 each, SP 22/22 each (`Wings_Panelling` declines in SP: compiler quirk of the pin binary, card), smoke vs `main1-pin` bitwise; A1/A2/A5/A6 pass; mutations and system gate deferred (cluster jobs skipped). Not done: `Wings_ComputeCirculation` glue, S4–S7 (VTK, source panels, init, input file) | us |
| `AeroDyn_IO.f90`, `AeroDyn_IO_Params.f90`, `AeroDyn_AllBldNdOuts_IO.f90`, `AA_IO` | 7.9k | plain C++ | Host work on main for SetOutParam, Calc_WriteOutput and Calc_WriteAllBldNdOutput. Default VTK blade geometry on branch, [local gates](../tests/aerodyn-set-vtk-default-blade-params/gates.md). [Nodal selection](../tests/aerodyn-bld-nd-outs-set-out-param/gates.md) CPU checkpoint, [nodal header fill](../tests/aerodyn-all-bld-nd-outs-init-out/unit.md) and [node selection](../tests/aerodyn-all-bld-nd-outs-set-parameters/unit.md) CPU checkpoints on branch. Blade [cant angle](../tests/aerodyn-set-cant-angle/unit.md) CPU L0, R2, modified OLAF replay, R6, R7 and P4 passed. After SIMD tuning, all five paired setup medians are within 2% of the pin. [VTK tower radii](../tests/aerodyn-set-vtk-surface/unit.md), [blade input angles](../tests/aerodyn-read-blade-inputs/unit.md) and [projected rotor radius](../tests/aerodyn-calc-max-radius/unit.md) passed CPU L0, R5–R7 and P4. [Rotor speed and skew](../tests/aerodyn-rotor-scalars/unit.md) passed CPU L0, R2, R5-R7 and P4. [Non-FVW rotor radius](../tests/aerodyn-bemt-output-radius/unit.md) passed CPU block coverage, MHK replay, R6/R7 and P4. [Hub and root load transformations](../tests/aerodyn-rotor-loads/unit.md) passed Release CPU checks. Plain -O0 differs. [Hub wind and blade power](../tests/aerodyn-hub-wind-power/unit.md) passed Release CPU checks. [Buoyancy and nacelle drag](../tests/aerodyn-buoyancy-loads/unit.md) passed Release CPU checks. [Node velocities](../tests/aerodyn-node-velocities/unit.md) passed Release CPU checks. [Global induced velocity](../tests/aerodyn-induced-velocity/unit.md) passed Release CPU checks. [Section velocities and angles](../tests/aerodyn-section-kinematics/unit.md) passed Release CPU checks. [Rotor outputs](../tests/aerodyn-rotor-summary/unit.md) passed Release CPU checks. [Output angles](../tests/aerodyn-output-angles/unit.md) passed Release CPU checks. [Blade clearance](../tests/aerodyn-node-clearance/unit.md) passed Release CPU checks. [Polar frames](../tests/aerodyn-nodal-frame/unit.md) passed same-platform CPU checks. | Haokun Wu, Job 4. Coordinate AA_IO with AeroAcoustics. |
| C binding, `AeroDyn_Inflow.f90` | 4.2k | plain C++ | `AeroDyn_Inflow.f90`: **S1 ported** (seven routines in C++ on the views behind shims; `ADI_InitInflowWind`, `concatOutputHeaders` stay Fortran); L0 Fortran = C++ byte-identical and smoke vs the pin identical on the driver and Python cases, SP L0 identical (login node); mutation, full-tree A5 and the r-test gate deferred (cluster jobs skipped by the user, 2026-12-20). C binding (S2, S3): none, waits for views of its types (Q3). [placement](adi-driver-placement.md), [card](../tests/adi-driver/unit.md) | us, branch `ofk/adi-driver` |
| Drivers and tests | 6.3k | plain C++ | none, except the AeroAcoustics driver. AeroDyn driver: analysed (S4 `dvr-step`, S5 `dvr-init` in the [placement note](adi-driver-placement.md)), not ported | — |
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
| 2026-12-16 | **branch** `codex/nodal-main` on `7334d62` added the [VTK default blade geometry](../tests/aerodyn-set-vtk-default-blade-params/unit.md) host loop. Serial R4/R8 and OpenMP R8 L0 passed ON and OFF. File and system checks remain open. |
| 2026-12-16 | **branch** `codex/nodal-main` passed [VTK geometry R5 and file checks](../tests/aerodyn-set-vtk-default-blade-params/unit.md) in Serial R4/R8 and OpenMP R8. The integrated strict R8 driver also matched all 64 files. System regression remains open. |
| 2026-12-16 | **branch** `codex/nodal-main` passed [VTK CPU R6](../tests/aerodyn-set-vtk-default-blade-params/unit.md) in strict and fast (17 each), Helix R7 and local P2/P4 by paired median. OFF and R4 drivers built. A5 retains one pre-existing BEMT symbol difference. CUDA remains open. |
| 2026-12-16 | **branch** `codex/nodal-main` resolved the [BEMT OFF threshold discrepancy](../tests/bemt/unit.md#off-critical-induction-threshold-2026-12-16). A5 matches 1,192/1,192 original module definitions. The R8 OFF driver linked and six ON/OFF comparisons passed. CUDA deferred. |
| 2026-12-16 | Job 4 [I/O inventory](aerodyn-bld-nd-outs-set-out-param-placement.md) proposes nodal channel selection next. Pin and overlay tables agree on 169 names and 156 IDs. Public-caller L0 pending. |
| 2026-12-16 | Job 4 [nodal channel selection](../tests/aerodyn-bld-nd-outs-set-out-param/unit.md) passed frozen pin self-comparison and independent predictions for 436 pairs each on R4, R8 and OpenMP R8. Eight mutations detected. Stride and instance probes passed. C++ lookup pending. |
| 2026-12-16 | Job 4 [nodal lookup](../tests/aerodyn-bld-nd-outs-set-out-param/unit.md) now uses a host C++ batch on ON builds. Six local ON/OFF CPU suites matched the pin. Serial R8 also matched a stock B1n2 OLAF initialization capture. Integrated regression and performance remain open. |
| 2026-12-16 | Job 4 [nodal selector CPU review](../tests/aerodyn-bld-nd-outs-set-out-param/unit.md) verified incremental driver and DLL links, OFF symbols and three modified decks in both modes. B1n2 fast drift matches the prior fast driver. Full system gates remain open. |
| 2026-12-16 | Job 4 [nodal selector CPU system checks](../tests/aerodyn-bld-nd-outs-set-out-param/unit.md) completed an independent R8 build. R6 passed 17/17 per mode. R7 reproduced within each mode at 1, 1 and 4 threads. Both small-case timing medians passed P4. Scaled trajectory and CUDA checks remain open. |
| 2026-12-16 | Job 4 [selector coverage](../tests/aerodyn-bld-nd-outs-set-out-param/gates.md) reached 38/46 compiler edges. The [header oracle](../tests/aerodyn-all-bld-nd-outs-init-out/unit.md) passed 412 pairs per CPU configuration and detected six mutations. Header port pending. |
| 2026-12-16 | Job 4 [nodal header fill](../tests/aerodyn-all-bld-nd-outs-init-out/unit.md) passed six CPU suites and three captured calls. Both modes passed 16 new R6 cases with one unchanged test reused. R7 matched within mode, and P4 passed by paired median on two decks. Incremental links only. |
| 2026-12-16 | Job 4 [node selection](../tests/aerodyn-all-bld-nd-outs-set-parameters/unit.md) passed six CPU suites and the saved OLAF replay. Each mode passed 16 fresh R6 cases and reused one. All 25 payloads matched the previous build per mode. R7 was repeatable within mode. Both paired P4 medians passed. Incremental links only. |
| 2026-12-17 | Job 4 [cant angle](../tests/aerodyn-set-cant-angle/unit.md) passed six direct CPU suites and 459 angle checks on private HelicalWake decks. GNU adds array dependency metadata on ON. System and timing gates remain open. |
| 2026-12-17 | Job 4 [cant angle CPU follow-up](../tests/aerodyn-set-cant-angle/unit.md) closed the R2 allocation gap. R6 matched the previous build, R7 passed within mode and P4 passed on both decks. Public calls slowed by 11–17% at 51–1001 nodes. Incremental links only. |
| 2026-12-17 | Job 4 [cant angle SIMD](../tests/aerodyn-set-cant-angle/unit.md) split the endpoints from the interior. All five setup medians are within 2% of the pin by paired ratio. New ON streams matched the pin. R6, R7 and P4 passed with incremental links. |
| 2026-12-17 | Job 4 [VTK tower radii](../tests/aerodyn-set-vtk-surface/unit.md) passed six CPU suites, 78 captured radius checks, 102 VTK file comparisons and incremental R6/R7. MHK P4 ratio 0.9995. Parent R2 remains partial. |
| 2026-12-17 | Job 4 [blade input angles](../tests/aerodyn-read-blade-inputs/unit.md) passed six CPU suites, eight edge cases, HelicalWake traces, incremental R6/R7 and both P4 decks. Fortran branch coverage remains partial. |
| 2026-12-17 | Job 4 [projected rotor radius](../tests/aerodyn-calc-max-radius/unit.md) passed CPU L0, R2, modified HelicalWake replay, incremental R6/R7 and both P4 decks. Solver step timing remains open. |
| 2026-12-17 | Job 4 [rotor speed and skew](../tests/aerodyn-rotor-scalars/unit.md) passed direct CPU comparisons, aligned and yawed OLAF replay, incremental R6/R7 and both P4 decks. Production kernel and step timing remain open. |
| 2026-12-17 | Job 4 [non-FVW output radius](../tests/aerodyn-bemt-output-radius/unit.md) uses four independent maxima. The MHK-sized scan reached near parity and the revised incremental CPU binaries passed R6, R7 and P4. |
| 2026-12-17 | Job 4 [rotor loads](../tests/aerodyn-rotor-loads/unit.md) passed Release CPU L0, HelicalWake replay, incremental R6/R7 and P4. The plain -O0 R8 pin differs by two ULPs on the first B2AeroFx case. Pin R2 remains partial. |
| 2026-12-17 | Job 4 [hub wind and blade power](../tests/aerodyn-hub-wind-power/unit.md) passed Release CPU L0, HelicalWake replay, incremental R6/R7 and P4. The R4 rounding control distinguishes a one-ULP difference. Pin R2 remains partial. |
| 2026-12-18 | Job 4 [buoyancy and nacelle drag](../tests/aerodyn-buoyancy-loads/unit.md) passed Release CPU L0, MHK replay with drag off and on, incremental R6/R7 and MHK P4. Pin R2 remains partial. |
| 2026-12-18 | Job 4 [tower and blade node velocities](../tests/aerodyn-node-velocities/unit.md) passed Release CPU L0, MHK replay, incremental R6/R7 and MHK P4. Pin R2 remains partial. |
| 2026-12-18 | Job 4 [global BEMT induced velocity](../tests/aerodyn-induced-velocity/unit.md) passed Release CPU L0, MHK replay, incremental R6/R7 and MHK P4. R2 remains partial for the empty blade guard and pin MATMUL. |
| 2026-12-18 | Job 4 [selected section velocities and angles](../tests/aerodyn-section-kinematics/unit.md) passed Release CPU L0, scoped R2, MHK and HelicalWake replay, incremental R6/R7 and both driver P4 checks. |
| 2026-12-18 | Job 4 [rotor speed, area, power and FVW TSR](../tests/aerodyn-rotor-summary/unit.md) passed Release CPU L0, scoped R2, MHK and HelicalWake replay, incremental R6/R7 and both driver P4 checks. |
| 2026-12-18 | Job 4 [output angles](../tests/aerodyn-output-angles/unit.md) passed Release CPU L0, scoped R2, MHK and HelicalWake replay, incremental R6/R7 and both driver P4 checks. |
| 2026-12-18 | Job 4 [blade clearance](../tests/aerodyn-node-clearance/unit.md) passed CPU L0, scoped R2, MHK and HelicalWake capture, two 5MW support variants, incremental R6/R7 and both driver P4 checks. |
| 2026-12-18 | Job 4 [nodal polar frames](../tests/aerodyn-nodal-frame/unit.md) passed Windows CPU L0, active driver capture, incremental R6/R7 and P4. Linux native replay matched the extracted Fortran loop. The two hosts differ by one ULP in 12 elements. R2 remains partial. |
| 2026-12-19 | [Job 4 evidence review](job4-review.md) and [four-page Benchmark 2 report](https://github.com/MM0n5Ter/OpenFAST-kokkos/blob/7492c2a63d525ed96ddec38870de9710cd54cde7/benchmarks/benchmark_cylinder.pdf) assembled from archived results. No solver runs. |
| 2026-12-19 | [Job 4 clean Windows CPU build](../tests/aerodyn-nodal-frame/unit.md#clean-windows-release-integration--2026-12-19) passed the selected smoke, R6, R7 and DLL export checks. Both modes reproduced the incremental results. Merged-tree and CUDA checks remain open. |
| 2026-12-19 | [GNU load arithmetic](../tests/aerodyn-rotor-loads/matmul-modes.csv) and [blade 3 output](../tests/aerodyn-nodal-frame/blade3.csv) checked. Debug-symbol module pairing passed with Fortran frontend optimization. Plain -O0 and cross-host equality remain limited. |
| 2026-12-20 | [Unit 23 dispatch and P1](../tests/aerodyn-nodal-frame/unit.md#dispatch-guard-and-isolated-p1-2026-12-20) covered the synthetic skip in both R8 builds. 140 timing pairs across seven blade counts. Three-blade median time ratio 1.0553. |
| 2026-12-20 | `codex/benchmark-2` (cylinder flow, CPU) fast-forwarded and `codex/benchmark-3` (Phase VI and BAR, CPU and H100) merged into `main`. Benchmark-only changes (`benchmarks/`, top-level README); no source changed. |
| 2026-12-20 | Unit `wake-convection` (package F) analysed: Kokkos kernels in the host execution space on the Fortran-owned state (device needs a later residency unit), all class B, 27 audit items; RK4 and the frozen near wake have no r-test case. Decisions D1–D4 open. |
| 2026-12-20 | `wake-convection` port + L0 + shim phase (CPU): K1–K7 (derivative, Euler, RK4 stages, interpolation, propagation, ground clamp, wind-point pack/unpack) ported; L0 bitwise vs pin in strict and fast, DP and SP, Serial and OpenMP 1/4/8 threads; 82/82 mutants; A1/A2/A5/A6 pass; `ad_BAR_OLAF` strict byte-identical on 4 decks (base, RK4, frozen NW, FreeWakeStart). New audit C28 (pin out-of-bounds write). Next: system gates on `med`. |
| 2026-12-20 | `codex/job4-cpu` (Job 4: about 20 AeroDyn geometry, output-setup, load and nodal routines in host C++) merged into `main`. Only notes conflicted. Full system gate on the merged tree next. |
| 2026-12-20 | `ofk/adi-driver` (ADI S1), `ofk/ad-setup-linear` (19 setup/linearization routines; 14 wait for C++ regenerated against the pin) and `ofk/olaf-rest` (FVW S1 step glue) merged into `main`. Cluster gates of all three deferred (cluster jobs skipped by the user). Combined `omp` build on the login node OK; smoke vs `main1-pin` (`tests/ad-setup-linear/smoke.sh`, ES25.16E3): 7/7 byte-identical (`ad_BAR_OLAF`, `ad_B1n2_OLAF`, `ad_BAR_SineMotion_UA4_DBEMT3`, `ad_MultipleHAWT`, `ad_QuadRotor_OLAF`, `Fake5MW_AeroLin_B1_UA4_DBEMT3`, `5MW_Land_Linear_Aero`). |

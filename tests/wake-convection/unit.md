# wake-convection (OLAF wake time-stepping; package F of notes/benchmarks.md)

Analysis: [notes/olaf-convection-placement.md](../../notes/olaf-convection-placement.md). Every `file:line` is on the pin `12fa3fc`.

## Status (2026-12-20)

- **System-gate phase skipped by the user (2026-12-20).** R6, R8, system claim 1 beyond the four smoke decks, P2, P4, P6 and A8 (CUDA build) are not run for this unit; the evidence is L0, the mutation check and the `ad_BAR_OLAF` smoke runs.

- **Port + L0 + shim phase done (CPU, host space).** K1–K7 run in C++/Kokkos (`DefaultHostExecutionSpace`, unmanaged views through `types/FVW_Views.hpp`) behind the frozen interfaces; every routine is shimmed in the overlay (`FVW.f90`, `FVW_Subs.f90`). L0: strict = fast = pin bitwise, double and single, OpenMP 1/4/8 threads and Serial. Mutations: every non-equivalent mutant caught. `u15-omp` and `u15-off` OpenFAST trees build and link; A1, A2, A5 pass. Smoke `ad_BAR_OLAF` (+ rk4, frozen-NW, FreeWakeStart-inside decks) vs the pin: strict byte-identical.
- Next phase (orchestrator): R6, R8, P2, P4 on `med`; the modified decks of "Tests" as full R-gates.
- Earlier: analysis done 2026-12-20. D1 decided by the user (include the wind-point pack); D2–D4 taken as recommended (user said go ahead with the port, did not object).
- Scope set by the user: port this code (decision #2, Fortran-free). Run-time gain is not a criterion for doing the unit; the P gates still apply.

## Files

| Frozen (pin) | Port (overlay) |
|---|---|
| `modules/aerodyn/src/FVW.f90` (`FVW_CalcContStateDeriv`, `FVW_Euler1`, `FVW_RK4`, `FVW_ContStates_Interp`) | shims in `src/modules/aerodyn/src/FVW.f90` (each routine `use FVW_Views, only: ofk_handle` under `#ifdef`) |
| `modules/aerodyn/src/FVW_Subs.f90` (`PropagateWake`, `FakeGroundEffect`, `SetRequestedWindPoints` NW/FW part, `DistributeRequestedWind_NWFW`) | shims in `src/modules/aerodyn/src/FVW_Subs.f90`; header `#include "wake-convection/ofk_wake_convection.inc"` (public `ofk_wc_*` interfaces, used by `FVW.f90`) |
| — | `src/modules/kokkos/src/wake-convection/`: `wake_convection.cpp` (C API, views → unmanaged `Kokkos::View`s, mode dispatch, exceptions → return 1), `wake_convection_body.hpp` (K1–K7), `_strict.cpp` / `_fast.cpp` (same body, both `-ffp-contract=off`), `_common.hpp`, `.hpp`, `ofk_wake_convection.inc`; block appended to `src/modules/kokkos/ofk_kernels.cmake` |
| — | `tests/wake-convection/`: `CMakeLists.txt` (oracle = pin `FVW_Subs`/`BiotSavart`/`VortexTools` renamed `_ref` + the four `FVW.f90` routines extracted from the pin; port = overlay files + the four routines extracted from the overlay; registry types and views compiled in the tree; `-DOFK_WC_SP=ON` single, `-DOFK_WC_SERIAL=ON` Kokkos::Serial), `extract_fvw.py`, `l0_wc_stub.f90` (stand-in `WakeInducedVelocities`), `l0_wc.f90`, `run_l0.sh`, `r7.sh`, `mutate.py`, `mut.sbatch`, `smoke_bar.sh`, `smoke.sbatch` |

## Contract (frozen)

All are module procedures, called only inside the FVW module (`scripts/callers.sh`: 0 callers outside `modules/aerodyn`). `FVW.f90` makes only `FVW_Init`, `FVW_End`, `FVW_CalcOutput`, `FVW_UpdateStates` public (`FVW.f90:28-32`); the `FVW_Subs` routines are visible to `FVW`, `FVW_Wings`, `FVW_IO`, `FVW_Tests`. Signatures stay as on the pin:

| Routine | Signature | Writes |
|---|---|---|
| `FVW_CalcContStateDeriv` | `(t, u, p, x, xd, z, OtherState, m, dxdt, ErrStat, ErrMsg)` `FVW.f90:801` | `dxdt%W(:)%{r,Eps}_{NW,FW}` (active rows for r, full arrays for Eps), `m%W(:)%Vind_{NW,FW}` (frozen and FW fills), via `WakeInducedVelocities` also `m%Uind`, `m%CPs`, `m%Sgmt`, `m%Part` |
| `FVW_Euler1` | `(t, u, p, x, xd, z, OtherState, m, ErrStat, ErrMsg)` `FVW.f90:1060` | `x` active rows, `m%dxdt` |
| `FVW_RK4` | `(t, u, utimes, p, x, xd, z, OtherState, m, ErrStat, ErrMsg)` `FVW.f90:1152` | `x` active rows, `m%dxdt = comb/dt` |
| `FVW_ContStates_Interp` | `(t, states, times, p, x, ErrStat, ErrMsg)` `FVW.f90:1023` | all of `x%W(:)` (full arrays) |
| `PropagateWake` | `(p, m, z, x, ErrStat, ErrMsg)` `FVW_Subs.f90:325` | `x` (shift + sentinels), `m%dxdt%r_{NW,FW}` (shift) |
| `FakeGroundEffect` | `(p, x, m, ErrStat, ErrMsg)` `FVW_Subs.f90:1661` | `x%W(:)%r_{NW,FW}(3,…)` active rows; prints two warnings |
| *(D1)* `SetRequestedWindPoints` | `(r_wind, x, p, m)` `FVW_Subs.f90:568` | `r_wind` (LL, NW, FW, grid, panels) |
| *(D1)* `DistributeRequestedWind_NWFW` | `(V_wind, p, m)` `FVW_Subs.f90:668` | `m%W(:)%Vwnd_{NW,FW}` |

Callers: `FVW_UpdateStates` (`FVW.f90:645-753`); `FVW_RK4`/`FVW_Euler1` call `FVW_CalcContStateDeriv`. Downstream: every OLAF user (AeroDyn driver, OpenFAST glue, FAST.Farm via AeroDyn); the state `x` is copied by the glue (`AD_CopyContState`, `modules/openfast-library/src/FAST_Funcs.f90:1617`).

## Placement and equivalence class

| Kernel | Routine | Execution space (this unit) | Class strict | Class fast |
|---|---|---|---|---|
| K1 | CCSD means, fills, `dxdt`, Eps | Kokkos host space | B | B (D2) |
| K2 | Euler update | Kokkos host space | B | B (D2) |
| K3 | RK4 stage arithmetic (copies stay Fortran, D4) | Kokkos host space | B | B (D2) |
| K4 | state interpolation | Kokkos host space | B | B |
| K5 | propagation (column-serial in place) | Kokkos host space | B | B |
| K6 | ground clamp (print stays Fortran) | Kokkos host space | B | B |
| K7 (D1) | wind-point pack/unpack | Kokkos host space | B | B |

Device placement needs wake residency and is a later unit (note §0, §4). Nothing crosses host↔device here. No handle: no C++ state between calls, so A6/A7 hold by construction.

Fusions in scope (note §5): F3 (K1 `dxdt`+Eps + K2), F4 (K5 one launch), C1, C2 (K3) — all B, behind `OFK_FUSE` until R1–R7 pass twice (F5). C3 only with D1.

## Tests

- **L0** (twin-module oracle, harness.md §1): one driver per routine, seeds 1 and 7, the cases of the audit list below.
- **L1**: `aerodyn_utest`; `ctest -R OLAF`.
- **L2 (R6)**: all OLAF r-test cases plus `5MW_Land_QuadRotor_DLL_WSt_OLAF` (overcycling + `NumCrctn=1`) and `5MW_MRSemi_DLL_WSt_WavesIrr` (overcycling).
- **Modified decks** (pin vs port on the same copy; no r-test covers these): `ad_BAR_OLAF` with `IntMethod=1` (RK4); with `nNWPanelsFree < nNWPanels` (frozen NW); with `nNWPanels = nNWPanelsFree+1` (C4); with `FreeWakeStart` inside the run.
- **R7/R8**: B in both modes, so drift must be 0 against the pin on CPU (strict and fast).

## Audit list → L0 case

Details and `file:line` for each item: note §6.

| # | Item | L0 case |
|---|---|---|
| C1 | `CoreSpreadAlpha` default-kind literal | `l0_ccsd_regage` (single + double) |
| C2 | `1_ReKi` integer literal, interpolation order | `l0_interp` |
| C3 | `fact` from DbKi times | `l0_interp` (single) |
| C4 | frozen scale ÷ 0 with one frozen row | `l0_ccsd_frozen_one_row` |
| C5 | integer `j` × ReKi order | `l0_ccsd_frozen` |
| C6 | `VmeanNWFixed` dropped | `l0_ccsd_nofrozen` |
| C7 | mean order and window | `l0_ccsd_means` |
| C8 | no free FW arms | `l0_ccsd_nofw`, `l0_ccsd_nofw_frozen` |
| C9 | FW fill writes row 1 when `nFWMax = 0` | `l0_ccsd_nfwmax0` |
| C10 | inactive `dxdt` rows untouched | `l0_ccsd_inactive_rows` |
| C11 | Eps rates on full arrays, ÷ 0, overwrite order | `l0_ccsd_eps_fullrange` |
| C12 | `iNWStart` 1 and 2 | `l0_ccsd_inwstart1`, `l0_ccsd_inwstart2` |
| C13 | `FreeWakeStart` mixed-kind compare | `l0_ccsd_freewakestart` |
| C14 | Euler ranges, no FMA | `l0_euler` |
| C15 | RK4 combination order, stored `dxdt` | `l0_rk4` |
| C16 | RK4 wind fixed over stages | `l0_rk4` |
| C17 | propagation ranges per flag | `l0_propagate` |
| C18 | propagation sentinels | `l0_propagate` |
| C19 | swapped-index `Gamma_FW` sentinel is a no-op | `l0_propagate_fw_gamma` |
| C20 | `m%dxdt` shifted, twice with overcycling | `l0_propagate_twice` |
| C21 | ground threshold, MHK, counts | `l0_ground` |
| C22 | ground call resets the caller's ErrStat | `l0_ground_errstat` |
| C23 | interpolation on full arrays, bad times | `l0_interp_bad_times` |
| C24 | ragged wings | `l0_ragged_wings` |
| C25 | re-evaluation rollback | system: `5MW_Land_QuadRotor_DLL_WSt_OLAF` |
| C26 | wind-point offsets (D1) | `l0_windpack` |
| C27 | `zGroundPush` registry default literal | `l0_ground` (single + double) |
| C28 | **Pin out-of-bounds write** (found in this phase): `nNWPanels = 0` (`nNWMax = 1`) with `WakeAtTE` (`iNWStart = 2`) zeroes `dxdt%Eps_NW(:,:,1:2)` of an array with last extent 1 (`FVW.f90:1006`). The port clamps the range to the array (no out-of-bounds write); L0 keeps the input domain (`iNWStart = 1` when `nNWMax = 1`, `nNWFree >= 1`, `FVW.f90:96-99`); a random L0 config outside it corrupted the heap of both sides | `ccsd_nnwmax1` (in-domain); open question 1 **Orchestrator check (2026-12-20):** the input is valid: `FVW_IO.f90:213` allows `nNWPanels = 0`, and `:210` requires ≥ 1 only with `CircSolvMethod = 1` (polar data). So a valid deck with prescribed circulation and `WakeAtTE` reaches the pin's out-of-bounds write. The clamp changes only undefined behaviour of the pin; candidate for an upstream report (progress.md, open decisions). |

## Gates in scope

A1–A6, A8 (A7 by construction, still run with the glue correction case); R1–R8; P2, P4, P6 (P1/P3/P5 are device gates: N/A in host space); L1–L4 as recorded in the note; F1–F5 for F3, F4, C1, C2.

## Design (port phase)

**Kernel cut.** Ported: K1 = everything in `FVW_CalcContStateDeriv` except the `WakeInducedVelocities` call (other units) and the `dxdt%W` / `Eps` allocations (`AllocAry`, Fortran); the 4 means are serial loops in the pin's order (D2), fills / `dxdt` / zero rows / Eps rates one `MDRangePolicy` launch per pin array statement. K2 = Euler update. K3 = RK4 stage arithmetic (`k_i = dt·dxdt`, `x_tmp = x + 0.5 k_i` / `x + k3`) and the final three loops (`comb`, `x += comb`, `dxdt = comb/dt`); `FVW_CopyContState`, `FVW_Input_ExtrapInterp`, the four CCSD calls and `ExitThisRoutine` stay Fortran (D4). K4 = whole-array interpolation when `x` already has the shapes of `states(1:2)` (else the pin's statements run: allocation on assignment). K5 = one launch per array over columns, serial descending shift inside (no second buffer), sentinels after. K6 = clamp + integer counts (`parallel_reduce`); the two `print*` stay in the shim. K7 = NW/FW part of the pack and the unpack, closed-form offsets; LL control points, VTK grid and source-panel parts of `SetRequestedWindPoints` stay Fortran (O(nSpan) / O(grid)).
**Stays in Fortran on purpose:** every decision on a DbKi/ReKi mixed or default-kind quantity (`t >= FreeWakeStart` C13, `visc_fact` with `CoreSpreadAlpha` C1, `dt = real(DTfvw,ReKi)`, `fact` C3, `GROUND`/`ABOVE_GROUND` C21/C27, the `-999.9_ReKi` sentinel), the error message for an unknown regularization method, allocations, the warnings.
**No fusion in this phase** (F3, C1, C2, C3 of the note not applied; F1–F5 N/A): one launch per pin statement; the porting goal (decision #2) did not need them.
**Refusal paths.** Every `ofk_wc_*` returns 1 when the C++ side throws (wrong sizes, `size(m%W) < nWings`); the shims set `ErrID_Fatal` where the routine has `ErrStat`. The pack/unpack have no `ErrStat`: on refusal (r_wind/V_wind too small, where the pin would write/read out of bounds) the pin's statements run instead.

## Gate results (2026-12-20, port + L0 + shim phase)

CPU = login node (Xeon, Sapphire Rapids) for L0; `med` for the mutation and smoke jobs. Build trees: `opt/build/u15-*`.

| Gate | Result | Evidence |
|---|---|---|
| Ref vs ref per case (pin twice) | **PASS**: 0 differing values in every case | every L0 log below, line `ref vs ref` |
| L0 claim 1, strict vs pin, DP | **PASS**: 0 differing of 1,433,080 values (seed 1), 1,611,896 (seed 7), 1,474,247 (seed 3, 1 and 8 threads); 358 cases each (55 fixed + 300 random + 3) | `u15-l0-dp/l0_wc*.log` (ctest 5/5, `u15-l0-dp.ctest.log`) |
| L0 claim 1, fast vs pin, DP | **PASS**: same counts, 0 differing | same logs |
| L0 claim 1, strict and fast, SP | **PASS**: 0 differing (seeds 1, 7; 1/8 threads) | `u15-l0-sp/` (ctest 5/5) |
| L0 Kokkos::Serial backend (DP) | **PASS**: 0 differing (seeds 1, 7) | `u15-l0-serial/` (`-DOFK_WC_SERIAL=ON`) |
| L0 stdout (FakeGroundEffect warnings) | **PASS**: identical text on all 4 sides in every ground case (29 per run, 28 with warnings) | `run_l0.sh` verdict lines |
| R2 coverage | **PASS** (by construction): every branch of note §1.3 and every audit item C1–C24, C26–C28 has a fixed case (names in `l0_wc.f90` `fixed()`); C25 is system-only. gcov not run | `l0_wc.f90` |
| R7 at L0 | **PASS**: port dumps (strict + fast, every case) md5-identical at 1/4/8 threads and across 2 processes, 22.0 MB (DP), 11.0 MB (SP); empty dumps rejected | ctest `l0_wc_r7` in `u15-l0-dp`, `-sp`, `-serial` |
| Mutation check | **PASS**: 82/82 non-equivalent mutants caught (41 mutations × DP and SP); 3 equivalent by design not counted: Eps age rates from `iNWStart+1` (row `iNWStart` is zeroed right after, `FVW.f90:1006`), means over `p%nWings` instead of `size(m%W)` (equal in L0), pack refusal → pin fallback (values identical; only the refusal message on stderr shows) | job 3005818, `opt/build/u15-jobs/ofk-wake-convection-mut.3005818.log` (the run counted 82/84 with the first of these as "caught"; reclassified in `mutate.py`) |
| A1 | **PASS**: `libaerodynlib.a` `_MOD_` list of `u15-off` = `ov-pin` (1063 = 1063, none missing or added); `u15-omp` adds no symbol of this unit (`ofk_wc_same` is internal; `ofk_wc_*` are C symbols) | `nm` comparison, this session |
| A2 | **PASS**: `FVW.f90` and `FVW_Subs.f90` preprocess without `OPENFAST_KOKKOS` to the pin's, line for line | `tests/circulation-solve/a2.sh` |
| A5 | **PASS**: `tests/overlay/a5.sh ov-pin u15-off`: 76/76 `.mod` identical; `FVW.f90.o` identical; `FVW_Subs.f90.o` differs only in 71 `movl $imm,…(%rsp)` line numbers (as units 1–4) | `opt/build/u15-a5.log` |
| A6 | **PASS** (grep): no non-const `static` in `wake-convection/`; no handle, no state between calls | grep, this session |
| Overlay builds | **PASS**: `u15-omp` (all targets) and `u15-off` (all targets) build and link; `aerodyn_driver` of `u15-omp` defines the 10 `ofk_wc_*` | `opt/build/u15-{omp,off}.build.log` |
| Smoke `ad_BAR_OLAF` vs pin (`u15-pin`, OPENMP=OFF) | **PASS (strict)**: `.out` (ES24.16E3 text) byte-identical from line 8, strict, on `ad_BAR_OLAF` and three modified decks: `rk4` (IntMethod=1), `frozen` (nNWPanelsFree=20 < 35, nFWPanelsFree=0: a fixed NW needs no free FW), `fwstart` (FreeWakeStart=2.0 inside the run). Fast differs from the pin by ≤ 2.1e-12 relative (base), 4.3e-13 (rk4), 1.5e-12 (fwstart): attributed to the other units' fast modes (this unit is class B in fast mode at L0); not isolated here | job 3006138, `opt/build/u15-jobs/ofk-wake-convection-smoke.3006138.log` (the first `frozen` deck was invalid input for both binaries; rerun on the login node, `opt/build/u15-smoke-login/`) |
| R6, R8, P2, P4 | next phase | — |

Worst L0 difference per build: 0 (DP OpenMP, SP OpenMP, DP Serial; strict and fast).

## Bitwise claims

**A. Equality with the Fortran** (pin built with its own flags, OPENMP=OFF; this unit has no OpenMP directive): strict and fast, double and single precision, on every L0 case: `x` (all six arrays, whole allocations), the `dxdt` argument, `m%dxdt`, `m%W(:)%{Vind,Vwnd}_{NW,FW}`, `m%r_wind`, ErrStat, ErrMsg and the printed ground warnings are bit-identical to the pin's (no NaN occurred in these outputs; NaN = NaN would be counted apart). Host CPU only (Sapphire Rapids); no GPU claim (decision #12, D3). Excluded: the pin's out-of-bounds write of C28 (outside the input domain).
**B. Reproducibility** (same build, same mode): identical outputs at 1/4/8 OpenMP threads, on Kokkos::Serial and across processes (L0 dumps). Says nothing about equality with the Fortran.

## Questions from the port phase (answered by the user, 2026-12-20: all yes)

1. C28: the pin writes out of bounds for `nNWPanels = 0` with `WakeAtTE`. The port clamps. Accept the clamp (a divergence only where the pin is undefined), or report upstream? **Yes: keep the clamp, report upstream later.**
2. The extracted-routine L0 (`extract_fvw.py`) tests the four `FVW.f90` routines with `WakeInducedVelocities` replaced by a stand-in; the system check (R6/R8, next phase) is where the real induced velocities meet them. Agree? **Yes.**
3. Smoke fast mode differs from the pin by ≤ 2e-12 relative; L0 shows this unit's fast mode equals the pin, so the difference should come from other units' fast modes (R1). Isolate it in the R8 phase (e.g. fast elsewhere, this unit strict)? **Yes.**
4. Fusions F3, C1, C2, C3 were not applied (porting goal). Close them as "not needed", or keep for a performance phase? **Closed as not needed.**

## Decisions

| # | Question | Recommendation |
|---|---|---|
| D1 | Include the wind-point pack/unpack (K7)? | **yes: user, 2026-12-20** |
| D2 | Fast mode B (no FMA, serial means, as #15) or R1? | B (taken as recommended, 2026-12-20) |
| D3 | Host execution space now, device with a later residency unit? | yes (taken as recommended, 2026-12-20) |
| D4 | Keep the pin's RK4 state copies for now? | yes (taken as recommended, 2026-12-20) |

## Cost

| Phase | Session | USD (API-equivalent) | Active h | Human prompts |
|---|---|---|---|---|
| analysis | `a0ac2ca4` (2026-12-20, from 22:43 UTC) | 4.81 | 0.19 | 3 |
| port (phase agent) | `a0ac2ca4`/subagent | 13.49 | 0.58 | 0 |
| review (orchestrator) | `a0ac2ca4` main, from 22:55 UTC | 1.82 | 0.24 | 3 |

Compute: 1.68 CPU core-hours (jobs 3005818, 3006138, `med`); 0.26 for the cancelled profiling job 3005111; no GPU.

Interventions: 1. The user stopped a profiling job (2026-12-20): the unit is ported because it is Fortran, not because of its share of run time.

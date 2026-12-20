# wake-convection (OLAF wake time-stepping; package F of notes/benchmarks.md)

Analysis: [notes/olaf-convection-placement.md](../../notes/olaf-convection-placement.md). Every `file:line` is on the pin `12fa3fc`.

## Status (2026-12-20)

- **Analysis done; port started 2026-12-20.** D1 decided by the user (include the wind-point pack); D2–D4 taken as recommended (user said go ahead with the port, did not object).
- Scope set by the user: port this code (decision #2, Fortran-free). Run-time gain is not a criterion for doing the unit; the P gates still apply.

## Files

| Frozen (pin) | Port (overlay) |
|---|---|
| `modules/aerodyn/src/FVW.f90` (`FVW_CalcContStateDeriv`, `FVW_Euler1`, `FVW_RK4`, `FVW_ContStates_Interp`) | shims in `src/modules/aerodyn/src/FVW.f90` (already an overlay file) |
| `modules/aerodyn/src/FVW_Subs.f90` (`PropagateWake`, `FakeGroundEffect`; with D1 also `SetRequestedWindPoints`, `DistributeRequestedWind_NWFW`) | shims in `src/modules/aerodyn/src/FVW_Subs.f90` (already an overlay file) |
| — | kernels: `src/modules/kokkos/src/wake-convection/wake_convection_{strict,fast}.cpp`, reading the state through `src/modules/kokkos/src/types/FVW_Views.hpp` |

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

## Gates in scope

A1–A6, A8 (A7 by construction, still run with the glue correction case); R1–R8; P2, P4, P6 (P1/P3/P5 are device gates: N/A in host space); L1–L4 as recorded in the note; F1–F5 for F3, F4, C1, C2.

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

Interventions: 1. The user stopped a profiling job (2026-12-20): the unit is ported because it is Fortran, not because of its share of run time.

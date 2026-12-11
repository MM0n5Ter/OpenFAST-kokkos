# wake-wind (OLAF unit 4b)

Unit 4b of the OpenFAST-kokkos port (`notes/olaf-unit4.md` §2.2, §3.1): remove dead host work at the OLAF wind points in AeroDyn, items H2-H4. Pure Fortran in the overlay, no Kokkos, class **B** (bitwise in every mode: the code is mode-independent host Fortran). Runtime A/B switch: `OFK_WW=fortran` runs the pin's code path in the same binary.

## Status (2026-12-11)

**Done.** Phase 1 (port, L0, A1/A2/A5, mutations 6/6; 2026-11-17) and phase 2 (L0 re-run, R6, outputs/VTK bitwise, R7, P2, the wind/tower re-measurement; 2026-12-11): see "Gate results" and "Phase 2 results".
- **Speed, CPU, P2 config (ov5-fomp, 8 threads, med Xeon 8480+, best of 3):** `bar-r8-tree` 16.89 s with `OFK_WW=fortran` → **9.61 s (1.76×)**; `bar-perf-tree` 24.30 → **15.64 s (1.55×)**. Against the pin+OpenMP: 43.66 → 9.61 s (4.54×), 53.38 → 15.64 s (3.41×).
- **GPU host (A100 MIG, ov5-cuda-a100):** `bar-r8-tree` 15.90–17.46 → 8.69–9.07 s; `bar-perf-tree` 22.62–22.80 → 13.23–13.30 s.
- **Wind points per step (gprof):** 93 176 → 27 993 (×0.300, r8) and 117 148 → 42 376 (×0.362, perf), against §2.2's ×0.29 and ×0.35.

## Files

| File | Change |
|---|---|
| `src/modules/aerodyn/src/AeroDyn.f90` | **new overlay** (pin copy + 161 lines under `#ifdef OPENFAST_KOKKOS`): H2 (`AD_CalcWind` optional `ofkSkipWake`), H3 (`SetInputsForFVW` optional `ofkStep`, `ofk_ww_TwrInflSlices`), H4 (`ofk_ww_zero_dead_grids`), `ofk_ww_enabled` (reads `OFK_WW` on every `AD_UpdateStates`, no module state), `ofk_ww_dump` (L0 hook, `OFK_WW_DUMP=<file>`) |
| `src/modules/aerodyn/src/FVW_Subs.f90` | adds `ofk_ww_slices` (slice bounds of the packed `r_wind`, same counts as `SetRequestedWindPoints`) and `ofk_ww_gridLive` (grid window predicate); unit 2/3/4a code untouched |
| `tests/wake-wind/l0_ww.sh`, `mkbts.py`, `mutate.py` | L0 case matrix, synthetic Grid3D wind file, mutation checks |
| `tests/wake-wind/sys.sh`, `cmpdir.py` | phase 2: whole-run A/B bitwise and R7 on every r-test `ad_*OLAF` and glue case; directory compare (every file, run date/time text masked in place) |
| `tests/wake-wind/cpu.sbatch` (`sys`, `perf`, `gprof`), `gpu_mig.sbatch` | phase 2 jobs: R6 + `sys.sh`; P2 + wsamp buckets; exact call counts (`ov5-fomp-pg`); CUDA build A/B, R7 and host buckets |

`FVW.f90` is not changed by this unit.

## Contract (frozen, pin `12fa3fc`)

> **InflowWind is an external library call** (user decision, 2026-11-17; decisions #14). 4b only changes how often and where AeroDyn calls it. **H1 and W1 are out of scope:** they are recorded only as an upstream suggestion for InflowWind's owners.

| Item | Routine (pin) | Change | Class | Interface |
|---|---|---|---|---|
| ~~H1~~ (upstream only) | `UniformField_GetVel` (`IfW_FlowField.f90:385-410`, `pure`, module-private) | Drop `use, intrinsic :: ieee_arithmetic` (`:386`): nothing from the module is used, and gfortran then saves and restores the FP environment on every call | B (bitwise: `scripts/unit4-mb` `ieeemb`, 0 differing of 5.6M points; 14.4× faster per point) | unchanged |
| H2 | `AD_UpdateStates` (`AeroDyn.f90:1942`), the two `AD_CalcWind` calls on `uInterp` (`:1996`) | Skip the `InflowWakeVel` part (`AD_CalcWind` `:2094-2121`) when `Wake_Mod = FVW`: after the loop, `m%Inflow(1)%InflowWakeVel` is the value from `:1977` (same `utimes(1)`, same `o%WakeLocationPoints`). Keep the rotor and GS parts | B | `AD_CalcWind` is private: optional argument `ofkSkipWake`; `AD_CalcWind_Rotor`/`_GS` (public, `:65-66`) are unchanged |
| H3 | `SetInputsForFVW` from `AD_UpdateStates` (`AeroDyn.f90:2027` → `:4226-4235` `TwrInflArray` over **all** `r_wind` points, existing or not) | Apply `TwrInflArray` only to the slices read after the call:<br>- `tIndx = 1`: LL, NW, FW (`FVW.f90:645`, `:1378` through `uInterp`), source panels (`FVW_Subs.f90:2105`), **and the grids `FVW_FinalWrite` may write** (see W7);<br>- `tIndx ≥ 2`: LL and panels (through `uInterp`, `FVW.f90:1378`).<br>Selected by an optional `ofkStep` argument passed only from `AD_UpdateStates`; the slices are a function of `tIndx` and `n`. The `AD_CalcOutput` call (`:2378`) and the linearization calls are unchanged | B | private (`SetInputsForFVW` is not public) |
| H4 | wind points of the grid outputs (`FVW_Subs.f90:606-620`) | **As built:** after `FVW_UpdateStates(t, n)`, in `AD_UpdateStates` where `OtherState%WakeLocationPoints = m%FVW%r_wind` (`AeroDyn.f90:2035`), the points of a grid are set to `(0,0,0)` unless `t+DTaero` or `(n+1)·DTaero` lies in `[tStart − 2·DTaero, tEnd + DTaero]` (superset of every reader's `bDoGrid`, W4/W7). `(0,0,0)` is skipped by the wind (`z ≤ 0`, `IfW_FlowField.f90:182`; Grid3D `:229`). `m%FVW%r_wind` is **not** changed, so FVW and the tower loops see the pin's points. *(Deviation from the planned site `SetRequestedWindPoints`: that routine does not see `t`, and passing it would need an `FVW.f90` edit; this site also leaves FVW's own state as in the pin.)* | B for every output and VTK file. `m%GridOutputs%uGrid` is only rebuilt when `bDoGrid` | unchanged |
| (later) | `AD_CalcOutput` wind + tower on the wake slice (`AeroDyn.f90:2365`, `:2378`) | Consumed only by grid outputs: needs an FVW query (deferred: Lane D / InflowWind on device) | B | — |

Callers that must keep working: `AD_UpdateStates`/`AD_CalcOutput` from `ADI_*` (driver), the OpenFAST glue (`FAST_Funcs.f90:459-466`, also with `NumCrctn ≥ 1`), the linearization perturbations (`AeroDyn.f90:7629-7656`: they call `AD_CalcWind_Rotor`/`_GS` and `SetInputsForFVW` directly without `ofkStep`, so they run the pin's code), and FAST.Farm/AWAE (unchanged: 4b does not touch `IfW_FlowField_GetVelAcc`).

## Audit list → L0 case (with the readers, `file:line` on the pin)

L0 = `tests/wake-wind/l0_ww.sh`: `aerodyn_driver` on variants of r-test `ad_BAR_OLAF` (TMax 2 s, DT = DTfvw = 0.1 s, `TwrPotent 1`, `TwrShadowOnWake True`) and `ad_QuadRotor_OLAF` (4 rotors, each with a tower). Each case runs three times in **one** binary: `OFK_WW=fortran` twice (reproducibility) and the default. Every output file must be byte-identical: `.outb`, every VTK file (wake, blades, grids) and the `OFK_WW_DUMP` file (at every `AD_UpdateStates`: `m%Inflow(1:2)%InflowWakeVel` outside the grid slices, `V_wind` of `u(1)` on LL+NW+FW+panels and of `u(2)` on LL+panels). The grid slices are checked through the grid VTK files, which are their only readers.

| # | Trap | Where (pin) | Readers enumerated (evidence) | What the port does | L0 case |
|---|---|---|---|---|---|
| W1 | (upstream only) IEEE wrapper in `UniformField_GetVel` | `IfW_FlowField.f90:386` | — | nothing (decision #14) | — |
| W2 | The `:1996` loop writes `m%Inflow(1)` with time `utimes(i)` and runs i = 2 then 1: the wake slice ends equal to `:1977`'s only because the last pass is i = 1 | `AeroDyn.f90:1993-2003` | `m%Inflow(1)%InflowWakeVel` is read only by `SetInputsForFVW` (`:4220`, called at `:2027` after the loop) and overwritten by `AD_CalcOutput`'s `AD_CalcWind` (`:2365`) before its own `SetInputsForFVW` (`:2378`). Inside the loop `SetInputs` reads `InflowInterp` (copied at `:1983`, before the loop), not `m%Inflow(1)`. The wake part depends only on `t`, `FlowField`, `o%WakeLocationPoints`, `p%FVW%MHK/WtrDpth`, `p%CompSeaSt`, `p%WaveField`, `m%WaveField_m` (`:2094-2121`), never on `u`: pass i=1 is the `:1977` i=1 call, pass i=2 is the `:1977` i=2 call (so no abort path is lost) and is overwritten unread | Skip only `InflowWakeVel` on both passes (`ofkSkipWake`); keep the rotor and GS recompute | `l0_ww_wake`: `base` (uniform), `grid3d` (synthetic periodic TurbSim, `mkbts.py`), `quad` (multi-rotor) |
| W3 | `r_wind` is packed `[LL CPs \| NW (all nNWMax+1 rows) \| FW \| grid \| source panels]` at **maximum** size, existing or not | `FVW_Subs.f90:568-638` (`:578-580` note); total `FVW.f90:280-289`; panel offset `FVW_Subs.f90:745-767` | `ofk_ww_slices` uses the counts of `SetRequestedWindPoints` and of `DistributeRequestedWind_Panels` (`FWnSpan` included, FW only when `nFWMax > 0`) | Slice boundaries from the same counts; H3 and H4 touch only their slices | `l0_ww_slices`: `g0` (nGridOut 0), `g2` (2 grids, one coarse in time), `fw0` (nFWPanels 0), `srcpnl` (sphere source panels moved to (−10, 0, 100) m, in the tower's potential flow), `dtfvw` (DTfvw = 2·DTaero) |
| W4 | H4's predicate is evaluated at the end of `UpdateStates` for the *next* `CalcOutput` (`t+DTaero`), with `bDoGrid`'s `DTaero/2` tolerances | `FVW.f90:1621-1625` | Wind at grid points comes only from `OtherState%WakeLocationPoints` through `AD_CalcWind` (`AeroDyn.f90:2094-2120`, the only reader; set at `:1072`, `:2035`). Its grid slice reaches `uGrid` only in `WriteVTKOutputs` (`FVW.f90:1618`), whose results are used only when `bDoGrid` (`:1626-1641`; `InducedVelocitiesAll_OnGrid_Calc` `FVW_Subs.f90:1171` and `WrVTK_FVW_Grid` `FVW_IO.f90:669-680`). Callers: `FVW_CalcOutput` (`:1539, 1541`) at `t+DTaero`, `FVW_FinalWrite` (W7) | Window `[tStart − 2·DTaero, tEnd + DTaero]` on `t+DTaero` **or** `(n+1)·DTaero` (superset with DTaero/2 to spare for every reader) | `l0_ww_grid`: `gedge` (6 grids: window on a step, on a half step, ±1e-7 inside/outside half steps, at t = 0, past TMax) |
| W5 | `TwrInflArray` has a real `!$OMP` loop: serial in every CUDA build (`OPENMP=OFF`) | `AeroDyn.f90:6123-6139` | point-wise: no state, `getLocalTowerProps`' status discarded, so one call per slice = the full call bitwise | H3/H4 cut its points; no port | (timing only: phase 2) |
| W6 | Linearization calls `SetInputsForFVW` with `tIndx = 1` on perturbed inputs | `AeroDyn.f90:7635, 7654` | they do not pass `ofkStep`: pin path. Also unreachable with OLAF: `AD_Init` rejects linearization unless `Wake_Mod` is 0 or 1 (`AeroDyn.f90:4894`); `dXdu` "not supported for FVW" (`:7680`) | none | `l0_ww_lin`: **N-A** (OLAF cannot linearize; and the linearization path is the pin's code by construction) |
| W7 (new) | `FVW_FinalWrite` reads the **grid slice of `u(1)`** left by the last `AD_UpdateStates` (the contract said the grid slice was read only from `AD_CalcOutput`) | `FVW.f90:497-519` (from `FVW_End` `:538` with `m%FVW_u(1)`, `AeroDyn.f90:1891`), `t = (iStep+1)·DTaero`, `iStep = n` (`FVW.f90:594`) | so H3 keeps the tower on the grids with `(n+1)·DTaero` in the window, and H4's window also covers a read at `(n+2)·DTaero` of points set at step `n` | H3: grid slices of `tIndx = 1` kept when live at `(n+1)·DTaero` | `l0_ww_grid`: `gend` (grids starting at TMax + 0.04, + 0.0499999, + 0.06; one at TMax − 0.05) |

Other readers checked and excluded: `have_nan` (`FVW_Subs.f90:443-488`, reads every `u%V_wind`) runs only `if (DEV_VERSION)` (`FVW.f90:760`), a `.False.` parameter (`FVW_Subs.f90:60`); `FVW_CalcContStateDeriv` reads `m%W%Vwnd_NW/FW` (`FVW.f90:952-964`; the `V_wind` line `:843` is commented); `CalcOutputForAD` (`:1444` commented); UA reads `W%Vwnd_LL`, not `V_wind`. `m%FVW_u` has 3 entries (`AeroDyn.f90:529`): with `InterpOrder = 2`, `tIndx = 3` is treated like 2 (read only through `uInterp`). Glue corrections repeat `AD_UpdateStates` at the same `(t, n)`: every predicate depends on `(tIndx, n, t)` and the counts only. MHK with `CompSeaSt`: `m%WaveField_m` is per-call interpolation scratch plus a one-time clamp-warning flag (`SeaSt_WaveField_Types.f90:57-62`): values unaffected; with MHK, `(0,0,0) + (0,0,WtrDpth)` is evaluated (no saving, still unread).

## Gate results (2026-11-17)

Evidence under `opt/build/u5-jobs/`. Builds: `ov5-omp` (OPENFAST_KOKKOS=ON, `aerodyn_driver`), `ov5-off` (OFF, `aerodynlib`), `ov5-sp-omp` (single precision, `aerodynlib`), baseline `ov-pin`.

| Gate | Result | Evidence (`opt/build/u5-jobs/`) |
|---|---|---|
| A1 | **PASS** | `nm` `libaerodynlib.a`, global `_MOD_` symbols: ov-pin 1063 = ov5-off 1063 (same set); ov5-omp 1066, none missing; added `fvw_subs::ofk_ww_slices`, `ofk_ww_gridlive` (and unit 2's `fvw_kokkos_release`). The AeroDyn routines are private. `a1.*.txt` |
| A2 | **PASS** | `tests/circulation-solve/a2.sh`: `AeroDyn.f90` (161 lines added) and `FVW_Subs.f90` preprocess to the pin's files without `OPENFAST_KOKKOS`. Files changed: the two overlay files, `tests/wake-wind/`, the two cards |
| A5 | **PASS** | `tests/overlay/a5.sh ov-pin ov5-off`: 76 `.mod` identical, `flags.make` and per-file flags identical; disassembly identical except source-line immediates of the runtime I/O calls (AeroDyn 3 lines, FVW_Subs 71, FVW_BiotSavart 3: the `#ifdef` lines shift line numbers; same class as unit 4a). `DOUBLE_PRECISION=OFF`: `ov5-sp-omp` `aerodynlib` builds. `a5.log`, `ov5-sp-omp.chain.log` |
| L0 W2 `l0_ww_wake` | **PASS** | `base`, `grid3d`, `quad`: 0 differing files (ref/ref and pin path/4b). `l0.verdicts`, `l0/l0_ww.log` |
| L0 W3 `l0_ww_slices` | **PASS** | `g0`, `g2`, `fw0`, `fwlive`, `srcpnl`, `dtfvw`: 0 differing files |
| L0 W4/W7 `l0_ww_grid` | **PASS** | `gedge` (8 grid VTK), `gend` (4 grid VTK, including the `FVW_FinalWrite` ones): 0 differing files |
| L0 W6 `l0_ww_lin` | **N-A** | OLAF cannot linearize (`AeroDyn.f90:4894`, `:7680`), and the linearization calls run the pin's code (no `ofkStep`) |
| Mutations | **6/6 caught** | window edge → `gedge gend base`; LL slice short → `base`; panel slice late → `srcpnl`; FW left out of the packing → `fwlive`; wake slices keyed on `tIndx = 2` → `base`; H2 skip on the wrong pass → `grid3d`. `mutations.log`, `mutations2.log`. First round missed two: with 35 NW panels the far wake starts only at 3.5 s > TMax (added `fwlive`), and steady wind is time-independent, so the H2 pass mutation needs `grid3d` |
| (timing glimpse, not P2) | — | login node, one run each, "Simulation CPU Time": `base` 1.07 → 0.68 s, `quad` 14.6 → 12.8 s |

## Phase 2 results (2026-12-11)

CPU = Xeon 8480+ (`med`; L0 on the login node); GPU = A100 MIG 3g.40gb (`interactive_gpu`, EPYC 7443 host). Trees rebuilt on the current source (HEAD `46ebb5d`) at `-j 6`: `ov5-omp` (all targets), `ov5-fomp`, `ov5-cuda-a100`, `ov5-fomp-pg` (`-pg`, call counts only); `aerodyn_driver` only for the last three. Evidence under `opt/build/`: job logs `u5-jobs/ofk-wake-wind-<what>.<job>.log`, outputs `u5-<what>-<job>/`.

| Gate | Result | Evidence |
|---|---|---|
| L0 (re-run, current source) | **PASS** | `ov5-omp` `aerodyn_driver`: 11/11 PASS, 0 differing files in every case (ref/ref and pin path/4b). `u5-jobs/l0-ov5-omp-p2.verdicts`, `u5-jobs/l0-ov5-omp-p2/l0_ww.log` |
| R6 | **PASS** | job 2713729 on `ov5-omp`, 1 thread, `ctest -j 8 -R 'aerodyn_utest\|OLAF\|5MW_MRSemi_DLL_WSt_WavesIrr\|MHK_RM1_Floating_MR$'` (19 tests: `aerodyn_utest`, `aerodyn_utest_trapping_flags`, the 9 `ad_*OLAF`, `py_ad_B1n2_OLAF`, `5MW_Land_QuadRotor_DLL_WSt_OLAF` (the **`NumCrctn = 1`** case), `HelicalWake_OLAF`, `EllipticalWing_OLAF`, their two `_py` cases, `MHK_RM1_Floating_MR`, `5MW_MRSemi_DLL_WSt_WavesIrr`): 19/19 pass in all four runs (default strict, `OFK_WW=fortran` strict, default fast, `OFK_WW=fortran` fast); the pass/fail sets of default and `OFK_WW=fortran` are the same in both modes. `u5-sys-2713729/ctest.<v>.{log,set}` |
| Outputs/VTK bitwise (A) | **PASS** | job 2713729, `sys.sh`: every r-test `ad_*OLAF` case (9) and the 5 glue cases above, default vs `OFK_WW=fortran` in one binary, strict and fast, 1 thread; `cmp` of every file (`.outb`, `.out`, every VTK, `.sum`, `.ech`, ...). 28 checks, 0 differing files. 35 files (glue `.outb`, `.sum`, `.ech`) are equal only after masking the run date and time: in the `.outb` the differing bytes (1–5 per file) all lie in the header's description string (last differing offset ≤ 8533 of ≥ 28 kB; the data records are byte-identical). `u5-sys-2713729/sys.verdicts`, `sys/sys.log` |
| Outputs bitwise, BAR (A) | **PASS** | `bar-r8-tree`, `bar-perf-tree`, fast, 8 threads on `ov5-fomp` (job 2713763) and 4 threads on `ov5-cuda-a100` (job 2713822): default = `OFK_WW=fortran`, 10 files each, 0 differ (the `.out` header time is the only masked text) |
| R7 | **PASS** | job 2713729: default fast mode, a second process and 8 threads vs the 1-thread run, every file, all 14 cases (28 checks, 0 differing files, same date/time masking as above). BAR: two processes identical on `ov5-fomp` (job 2713763) and on the CUDA build (job 2713822) |
| P2 | **PASS** | job 2713763 (`ov5-fomp` vs `openfast-pin-fomp`, same node, 8 threads, best of 3, sequential): `bar-r8-tree` pin 43.66 s, `OFK_WW=fortran` 16.89 s, default **9.61 s**; `bar-perf-tree` pin 53.38 s, `OFK_WW=fortran` 24.30 s, default **15.64 s**. The spread of the 3 runs is ≤ 2% |
| Wind/tower re-measurement | **done** (table below) | jobs 2713763 (wsamp buckets, CPU), 2713822 (wsamp, GPU host), 2713851 (gprof call counts, `ov5-fomp-pg`, 1 thread) |

### Wind and tower: measured vs projected (`notes/olaf-unit4.md` §2.2, §3.2)

Points per step from gprof (`uniformfield_getvel` calls / 300 steps; `getlocaltowerprops` is inlined in the `-pg` build, so the tower points are counted from the slice sizes, not measured). Times are the wsamp buckets `AD_CalcWind` and `SetInputsForFVW` (main-thread wall, one sampled run each).

| | `bar-r8-tree` pin path → 4b | `bar-perf-tree` pin path → 4b | §2.2 projection |
|---|---|---|---|
| Wind points per step (measured) | 93 176 → 27 993 (**×0.300**) | 117 148 → 42 376 (**×0.362**) | ×0.29 (r8) to ×0.35 (perf) |
| Tower points per step (from the slices, outside the grid window) | 3 × 20 643 = 61 929 → 11 043 + 87 + 20 643 = 31 773 (×0.513) | not counted | ×0.51 to ×0.58 |
| Wind time, CPU 8 threads | 9.74 → **2.82 s** (×0.29) | 12.18 → **4.27 s** (×0.35) | 0.3–0.5 s *with* H1; H1 is out of scope (decision #14), so every point still pays the IEEE wrapper and the time scales with the points |
| Tower time, CPU 8 threads | 1.36 → **0.79 s** (×0.58) | 2.53 → **1.54 s** (×0.61) | 1.45 → 0.75 s |
| Wind time, GPU host (MIG, serial Fortran) | 6.89 → **2.21 s** | 8.81 → **3.40 s** | — |
| Tower time, GPU host (serial `TwrInflArray`, W5) | 5.20 → **2.82 s** (×0.54) | 9.25 → **5.41 s** (×0.58) | 4.8 → 2.5 s (serial) |
| Whole run, CPU 8 threads | 16.89 → **9.61 s** | 24.30 → **15.64 s** | ≈ 7.3 / 12.4 s after 4a + 4b *with* H1 (§3.2) |

The gap to §3.2 (2.3 s on r8, 3.2 s on perf) is the wind that H1 would remove (2.82 s → ≈ 0.3 s; 4.27 → ≈ 0.45 s). The measured per-run gain of 4b without H1 is 7.3 s (r8) and 8.7 s (perf) on the CPU, 7.2–8.4 s and 9.4–9.5 s on the GPU host (pairwise).

**What remains on the host after 4b** (input for the AeroDyn per-step unit). Outside the grid windows, per step:
- wind: 3 wake evaluations. Only `u(1)`'s at `:1977` is read on every slice. `u(2)`'s (`:1977`, i = 2) is read only on LL + panels (the `tIndx ≥ 2` slices of H3), and `AD_CalcOutput`'s (`:2365`) only through the grid slice. This is a reading of the H3 slice list, not checked by a mutation;
- tower: of the 31 773 points (r8), 20 643 (65%) are `AD_CalcOutput`'s `TwrInflArray` over all of `r_wind` (`:2378`), read only on the grid slice (the "(later)" row of the contract);
- both need the `AD_CalcOutput` wake slice question answered (an FVW query), and the second needs `TwrInflArray` itself to take slices.

### Bitwise and reproducibility claims
Two different kinds of claim, kept apart.

**A. Equality with the pin's code path** (`OFK_WW=fortran` in the same binary runs the pin's `AD_UpdateStates`; class B):

| Port setting | Compared output | Result |
|---|---|---|
| L0, `ov5-omp`, strict, 1 thread (11 cases) | every output file and the `OFK_WW_DUMP` slices at every `AD_UpdateStates` | identical |
| r-test `ad_*OLAF` (9) and glue (5) cases, `ov5-omp`, strict and fast, 1 thread | every output file | identical (28 directory compares; 0 differing files; run date/time text masked) |
| `bar-r8-tree`, `bar-perf-tree`, fast, 8 threads (`ov5-fomp`) and 4 threads (`ov5-cuda-a100`) | every output file | identical |

The pin's code path itself is the pin only up to units 1–4a: in fast mode those units move the results within R8 (circulation-solve card, claim A), and the GPU build differs from the CPU (decision #12). 4b adds no difference to any of them.

**B. Reproducibility** (same build, same mode, run again): identical outputs across processes (all 14 r-test and glue cases, default fast mode, `ov5-omp`; BAR on `ov5-fomp` and on the CUDA build) and across 1 and 8 threads (the 14 cases on `ov5-omp`; Fortran `OPENMP=OFF` there, so the threads are the Kokkos units'). This says nothing about equality with the Fortran.

## Lessons

- The contract's reader list missed `FVW_FinalWrite` (W7): it is an end-of-run reader of `u(1)` that a step-by-step reading of `UpdateStates`/`CalcOutput` does not show. Grep every caller of the reading routine (`WriteVTKOutputs`), not just the obvious one.
- A dump hook (`OFK_WW_DUMP`) of exactly the slices the contract says are read makes a dead-work removal checkable at every step, and catches slice mutations whose effect on `.outb` would be small.

## Resume

Unit closed (2026-12-11). Nothing is queued. Open questions for the orchestrator are in the phase 2 hand-back (H5-like dead wind of `u(2)` on NW/FW; the `AD_CalcOutput` wake slice). To re-run phase 2: `sbatch -J ofk-wake-wind-sys tests/wake-wind/cpu.sbatch sys` (about 45 min; needs `ov5-omp` with all targets), `... cpu.sbatch perf` (`ov5-fomp`), `... cpu.sbatch gprof` (`ov5-fomp-pg`), `sbatch -J ofk-wake-wind-mig tests/wake-wind/gpu_mig.sbatch` (`ov5-cuda-a100`). Build log: `opt/build/u5-jobs/build-chain2.{sh,log}`.

**Build trees** (`opt/build/`), all on HEAD `46ebb5d` source:
- `ov5-omp` (omp, all targets, ctest r-test dirs populated), `ov5-fomp` and `ov5-cuda-a100` (`aerodyn_driver` only): safe to reuse.
- `ov5-fomp-pg` (`-pg`): call counts only, not for timing or outputs.
- `ov5-off`, `ov5-sp-omp`: A5 evidence from phase 1 (older source; the overlay files have not changed since).
- `u5-mut`, `u5-mut-repo`: **unsafe** (mutants).

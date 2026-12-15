# ad-wind (aerodyn-step sub-unit S1)

Unit 5, sub-unit S1 of the OpenFAST-kokkos port (`notes/aerodyn-step-placement.md` §3 D1–D3, §10; decision #16): remove the wind evaluations in `AD_UpdateStates` that no caller reads, and the per-step allocating copies. Pure Fortran in the `AeroDyn.f90` overlay under `#ifdef OPENFAST_KOKKOS`, no Kokkos, class **B** (bitwise in every mode; the code is mode-independent host Fortran). Runtime A/B switch: `OFK_ADW=fortran` runs the pin's code path for W1–W3 in the same binary (independent of 4b's `OFK_WW`).

## Status (2026-12-13)

**Second item done (2026-12-13):** OLAF wake slices proven dead by poison (25/25 cases) and skipped (WK-a, WK-b, under `OFK_ADW`); gates in "Second item" below. CPU P2 (both S1 items, 8 threads): BAR r8 −20.8 %, BAR perf −19.5 %, quad-rotor OLAF −13.3 %; wind points per step ×0.29–0.35.

**Port done; gates pass** (W1, W2, W3; W4 dropped). Evidence under `opt/build/u7-jobs/` and `opt/build/u7-<what>-<job>/`.
- **Speed (P2, ov7-fomp 8 threads / ov7-omp 1 thread, med Xeon, best of 3, interleaved):** `ad_5MW_GSPotent` 2.306 → **2.077 s (−9.9%)** / 2.250 → 2.034 s (−9.6%); `ad_MHK_RM1_Fixed` 7.603 → **7.293 s (−4.1%)** / 7.605 → 7.313 s (−3.8%); `5MW_Land_DLL_WTurb` 19.314 → **18.878 s (−2.3%)** / 19.200 → 18.654 s (−2.8%). Every run of each pair is faster than every run of the other. The note's §2.3 estimate was 7–10.5% (GSPotent) + copy, 17–26% (MHK), 0.8–1.1% + 1.0–3.7% (5MW): MHK gains less than projected: explained 2026-12-11 (`tests/tower-influence/unit.md`, "S1 ad-wind items closed here"): the r-test runs 600 steps after ≈ 3.8 s of SeaState initialisation; at TMax 600 s the saving is 18.8%, as estimated.
- **Bitwise:** default = `OFK_ADW=fortran` on every output file of 20 L0 cases (+ the per-step dump), of the R6 set (55 ctest cases, strict and fast) and of the P2 runs.

## Files

| File | Change |
|---|---|
| `src/modules/aerodyn/src/AeroDyn.f90` | overlay (4b's blocks untouched): in `AD_UpdateStates` the W1/W2 skips, the W3 borrow/return of storage (`ofk_adw_return`, contained), the dump call; after `AD_UpdateStates`: `ofk_adw_enabled` (reads `OFK_ADW` on every call, no module state), `ofk_adw_refresh_input`, `ofk_adw_same_input`, `ofk_adw_same_mesh`, `ofk_adw_spare_inflow`, `ofk_adw_dump` (L0 hook, `OFK_ADW_DUMP=<file>`). 410 lines under `#ifdef` in the file now (4b's included) |
| `tests/ad-wind/l0_adw.sh` | L0 case matrix (19 cases, driver and glue), three runs per case in one binary, `cmpdir.py` on every file + the dump |
| `tests/ad-wind/mutate.py` | 6 mutations on a copy of `src/` |
| `tests/ad-wind/cpu.sbatch` | `sys` (R6 with bitwise outputs, R7, L0, 4b's L0), `perf` (P2/P4) |
| `tests/ad-wind/poison_patch.py`, `poison.sh` | second item: poison instrumentation of a src copy; poison/control runs |
| `tests/ad-wind/mutate2.py`, `wwdump_diff.py` | second item: 9 mutations; locates the differing floats of a `ww.dump` |
| `tests/ad-wind/wake.sbatch` | second item jobs: `poison`, `sys`, `sib`, `perf`, `gpu`, `split`, `gprof` (outputs `opt/build/u13-<what>-<job>`) |
| `tests/{tower-influence/sys_twr.sh, gs-influence/sys_gs.sh, bemt-inputs/sys_bi.sh}` | all-pin comparison leaves `ww.dump` out too (second item, see gate table) |
| `tests/{tower-influence/strike.sh, gs-influence/strike_gs.sh}` | stdout mask includes the `Date:` line |

`FVW.f90`, `FVW_Subs.f90`: not changed by this unit.

## Contract (frozen, pin `12fa3fc`)

Signatures unchanged (`AD_UpdateStates` public `:1942`; `AD_CalcWind` private `:2056`; `AD_CalcWind_Rotor`/`_GS` public `:2130`/`:2271`, not touched). Side effects callers see and that stay bitwise: `m%Inflow(1)` after the call (all of it), `m%Inflow(2:size(u))` with FVW, `m%rotors(:)%BEMT_u(1:2)`, `DisturbedInflow`, every other state/output. Changed (unread) misc content: `m%Inflow(2:3)` without FVW, `m%Inflow(size(u)+1)` with FVW and `size(u) = 2`, `m%u_perturb` (see W3).

## Changes, readers and the deadness argument

| ID | Change (overlay) | Readers enumerated (pin `file:line`) | Why it is dead / equal |
|---|---|---|---|
| W1 | `:1977` loop: `exit` at `i ≥ 2` when `Wake_Mod /= FVW` | `m%Inflow(i≥2)` is read only by `SetInputsForFVW(u(i), i)` (`AeroDyn.f90:2027` → `:4170`, `:4220`, `:4229`, `:4239`; FVW only) and by the glue `FAST_Funcs.f90:1086-1096`, which first recomputes the slot it reads (`:1084`, `:1089`, `AD_CalcWind_Rotor`/`_GS` into `m%Inflow(iInput)`). All other `%Inflow(` uses in `modules/` and `glue-codes/` (grep, 45 hits) touch slot 1 only (`AeroDyn.f90:2370`, `:2397`, `:3230`, `:7543-7544`, `:7812-7814`, `:8048-8052`, `AeroDyn_Inflow.f90:332` after `AD_CalcOutput`) or are init (`:308-578`, `:5725`) | without FVW nothing reads slots ≥ 2 |
| W2 | `:1996` loop: the `i = 2` pass skipped whole (all configurations); the `i = 1` pass kept (decision #16) | inside the loop `SetInputs` reads `InflowInterp` (`:2000`, copied at `:1983` before the loop), not `m%Inflow(1)`; `AD_CalcWind` writes only `Inflow` and `m%WaveField_m` (`:2083-2121`, `:2130-2322`: `u` is `intent(in)`); the `i = 1` pass writes the same elements (same routine, same `uInterp` structure, same `ofkSkipWake`) before any reader (`SetInputsForAA :2016`, `SetInputsForFVW :2027`, `AD_CalcConstrStateResidual :3230`, next `AD_CalcOutput :2365`) | overwritten unread. The draft's `CompAA`/FVW conditions are not needed once the `i = 1` pass stays |
| W3a | `uInterp`: `move_alloc` of `m%u_perturb%rotors` into the local, refreshed by `AD_CopyInput(u(1), ·, MESH_UPDATEREFERENCE)` when the structure matches (else destroy + `MESH_NEWCOPY`, the pin's copy), moved back after the loop and in `Cleanup` | `m%u_perturb` (`AD_Init :628`, NEWCOPY of the init input) is read only by the Jacobian routines, which refresh it with `MESH_UPDATECOPY` first (`:7590`, `:7601`) and by `AD_CopyMisc`/pack (checkpoint) | `MESH_UPDATEREFERENCE` copies every field, `Position`, `RefOrientation`, `RemapFlag`, the flags (`ModMesh.f90:1989-2021`); connectivity, field mask, node and element counts are compared (`ofk_adw_same_mesh`). `UPDATECOPY` alone would be wrong: the AD driver moves the tower `Position` after `AD_Init` (`AeroDyn_Inflow.f90:591-592`), mutation 3 |
| W3b | `InflowInterp`: borrows the storage of a slot this call never reads (2 without FVW, `size(u)+1` with FVW; none when `> 3`) and is refreshed by `AD_CopyInflowType(…, MESH_UPDATECOPY)` (no reallocation when allocated); moved back after the loop | `SetInputs` (`intent(in)` for `RotInflow`/`GSInflow`, `:3323-3330`) is the only reader of `InflowInterp`; slot 2 without FVW: W1; slot `size(u)+1` with FVW: `SetInputsForFVW` reads `1..size(u)`, the glue recomputes first | same values as the pin's fresh copy (all source-allocated components copied); counts checked (`ofk_adw_spare_inflow`) |
| W4 | **dropped** | — | `IfW_FlowField_GetVelAcc` is not shown pointwise for every field type: the external/points fields index by `IStart`, Grid3D's `BoxExceedAllowIdx` compares the point index, and one packed call changes the error text and the abort point. Gain is NumBl+2 call setups per wind call |

**Not equal outside the values (stated, not hidden):**
- Error path: the skipped evaluations (u(i≥2) without FVW; `uInterp` at `t+dt`) can no longer raise their own fatal errors (Grid3D out of bounds, `IfW_FlowField.f90:1217`, `:1242`, `:1681`) or the one-time SeaState clamp warning (`GridInterp.f90:159-171`, flag in `m%WaveField_m`). A pin run that aborts or warns only there now runs on or warns later. Every successful pin run gives the same outputs.
- Misc state: `m%Inflow(2:3)` (without FVW) and `m%u_perturb` hold other (unread) values, so an OpenFAST checkpoint file differs in those bytes; a restart reads them only through the readers above.

## Audit list → L0 case

L0 = `tests/ad-wind/l0_adw.sh <tree> <work>`: each case three times in one binary (`OFK_ADW=fortran` twice, default once), `OFK_MODE=strict`, 1 thread; every output file (`.outb`, `.out`, `.lin`, VTK, `.sum`, `.ech`, ...) and the `OFK_ADW_DUMP` file (`m%Inflow(1)`, with FVW `m%Inflow(2:size(u))`, `BEMT_u(1:2)`, `DisturbedInflow` after every `AD_UpdateStates`) compared with `tests/wake-wind/cmpdir.py`.

| # | Trap | L0 case(s) |
|---|---|---|
| #13 aliasing `m` / `m%Inflow(1)` (and now `m%u_perturb` lent to `uInterp`) | `AD_CalcWind`/`SetInputs` never touch `m%u_perturb` or the lent slot through `m` (reading above); covered by every case bitwise | all (`l0_wind_alias` = all cases) |
| #14 position rounding | W4 only | N-A (W4 dropped) |
| #15 rotor loop, `StartNode`, GS from rotor 1 | `multi` (ad_MultipleHAWT, BEM), `quad` (ad_QuadRotor_OLAF), `gluequad` (5MW_Land_QuadRotor_DLL_WSt_OLAF, `NumCrctn = 1`) | `l0_wind_multirotor` |
| #16 `m%Inflow(1)` read by `AD_CalcConstrStateResidual` | the dump of `m%Inflow(1)` after every call (all cases); `aeromap` (5MW_Land_AeroMap) | `l0_wind_constr_resid` |
| #11 MHK offsets | `mhkfix`, `mhkflt` (driver, IfW with `PosOffset`), `gluemhk` (MHK_RM1_Floating) | `l0_wind_mhk` |
| #22b `Position` pointer | refresh copies `Position` by value every call; driver cases move the tower after `AD_Init` (`bem`, `gs`, `mhkfix`); mutation 3 | `l0_wind_sibling_mesh` = `bem gs mhkfix` |
| #23 the pin's comments `:1975`, `:1988` | read; the call counts change only for unread results | — |
| BEM / DBEMT / combined cases / turbulence / time series | `bem`, `dbemt`, `combined` (ad_BAR_CombinedCases), `turb` (BAR with a periodic Grid3D wind, `mkbts.py`), `shutdown`, `glue5mw` (5MW_Land_DLL_WTurb, TMax 10) | `l0_wind_bem` |
| GS | `gs` (ad_5MW_GSPotent), `gsshadow` (ad_AWT_GSShadow) | `l0_wind_gs` |
| `CompAA` | `glueaa` (IEA_LB_RWT-AeroAcoustics, TMax 2) | `l0_wind_aa` |
| OLAF | `olaf` (ad_BAR_OLAF, TMax 2), `b1n2`, `quad`, `gluequad` | `l0_wind_olaf` |
| linearization (`u_perturb`) | `gluelin` (5MW_Land_Linear_Aero) | `l0_wind_lin` |

## Gate results

| Gate | Result | Evidence |
|---|---|---|
| A1 | **PASS** | `nm` `_MOD_` of `libaerodynlib.a`: ov-pin 1063 = ov7-off 1063 (same set); ov7-omp 1066, none missing, the 3 added are 4b/unit 2's (`fvw_subs::ofk_ww_slices`, `ofk_ww_gridlive`, `fvw_kokkos_release`). The new `ofk_adw_*` routines are private to module `AeroDyn`. `u7-jobs/a1.*.txt` |
| A2 | **PASS** | `tests/circulation-solve/a2.sh`: `AeroDyn.f90` (410 lines under `#ifdef` now, 4b's included) and the other overlay files preprocess to the pin without `OPENFAST_KOKKOS` |
| A5 | **PASS** | `tests/overlay/a5.sh ov-pin ov7-off`: 76 `.mod` identical, flags identical; disassembly identical except source-line immediates of runtime I/O calls (AeroDyn 3 lines, FVW_Subs 71, FVW_BiotSavart 3; the `#ifdef` lines shift line numbers, same class as 4a/4b). `u7-jobs/a5.log` |
| L0 | **PASS 19/19** (count corrected by the orchestrator, 2026-12-11) | job 2716082 (ov7-omp, strict, 1 thread): 18 cases PASS, 0 differing files ref/ref and pin-path/S1, dump non-empty; `aeromap` (fixed input, re-run on the login node): PASS, outputs 0 differ (no `AD_UpdateStates` in `-steadystate`, so no dump). `u7-jobs/ofk-ad-wind-l0.2716082.log`, `l0-ov7-omp/l0_adw.log`, `l0-aeromap.verdict` |
| 4b's L0 | **PASS 11/11** | job 2714852, `l0_ww.sh` on ov7-omp (`u7-sys-2714852/l0ww.verdicts`) |
| Mutations | **5/5 meaningful caught; 1 equivalent** | jobs 2714771, 2715284 (`u7-jobs/ofk-ad-wind-mut*.log`): W1 FVW predicate → `olaf quad`; W2 `i=1` skipped instead of `i=2` → `bem turb` (the dump of `m%Inflow(1)`; `gs`/`glueaa` have shear-free steady wind, where both passes give the same values); W3 `UPDATECOPY` instead of `UPDATEREFERENCE` → `mhkflt multi quad` (missed on `bem gs mhkfix`, whose tower positions are unchanged after `AD_Init`); W3 FVW spare slot = `size(u)` (live) → `olaf quad`; InflowInterp not refreshed → `bem turb gs`. "Spare slot 1 without FVW" is **equivalent**: the guard `K < 2 → 0` sends it to the pin's copy. The structure check (`ofk_adw_same_input`) forced to `.false.` is equivalent by design (always the pin's NEWCOPY); forced to `.true.` is not reachable on these inputs (the structure never changes) |
| R6 | **PASS** | job 2714852, ov7-omp, `ctest -j 8 -R 'aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|OLAF|AeroAcoustics|AeroLin'` (55 tests), 1 thread: 48/55 pass in all four runs (default/`OFK_ADW=fortran` × strict/fast), same pass/fail sets. The 7 failures (`5MW_Land_BD_Linear`, `5MW_Land_BD_Linear_Aero`, `5MW_Land_Linear_Aero`, `5MW_Land_Linear_Aero_CalcSteady`, `Fake5MW_AeroLin_B1_UA4_DBEMT3`, `Fake5MW_AeroLin_B3_UA6`, `MHK_RM1_Floating_MR_Linear`) are the environment: the linearization comparison script needs `pandas`, missing from `venv-rtest` (0.1 s, `ModuleNotFoundError`); the L0 `gluelin` case runs 5MW_Land_Linear_Aero directly and its `.lin` files are bitwise |
| R6 bitwise (A) | **PASS** | every `.outb`/`.out`/`.lin` written by each ctest run kept and compared: default vs `OFK_ADW=fortran` 65 files, 0 differ (38 equal after the date/time mask), strict and fast. `u7-sys-2714852/out.*`, `cmp.*.log` |
| R7 | **PASS** | default fast, 4 threads (`-j 2`) vs 1 thread (`-j 8`): 65 files, 0 differ (job 2714852); L0 ref/ref 0 differ in every case |
| P2 | **PASS** (table in Status) | job 2715574 (`u7-perf-2715574/`); default = `OFK_ADW=fortran` bitwise there too |
| P4 | **PASS on the named and glue cases; open on 3 py_ad cases** | ctest times (−j 8, noisy): fast mode, worst default/pin ratio 1.062 (`py_ad_5MW_OC4Semi_WSt_WavesWN`, 2.4 → 2.5 s), sum 833 → 829 s; the strict run showed outliers (`py_ad_MHK_RM1_Fixed` 2.4 → 17.9 s) re-run sequentially (job 2716630, strict, 1 thread, 3 interleaved runs, ctest seconds): `IEA_LB_RWT-AeroAcoustics` 8.45–8.79 → 8.10–8.41 (faster); `py_ad_MHK_RM1_Fixed` 3.01–3.16 → 3.16–4.08, `py_ad_5MW_OC4Semi_WSt_WavesWN` 6.22–6.50 → 6.40–6.63, `py_ad_B1n2_OLAF` 2.66–3.54 → 3.08–3.63: best of 3 is 3–16% slower but inside the run-to-run spread of these Python-driven tests (up to 30%); the strict-run outlier (17.9 s) did not repeat. Not proven "not slower" for the py_ad cases: needs more repetitions. `u7-sys-2714852/p4.txt`. **Closed 2026-12-11 (S2 shim phase, job 2718482, 10 interleaved repetitions on ov7-omp): PASS**, ratios of medians 0.977 / 1.003 / 1.023 (MHK / OC4Semi / B1n2), see `tests/tower-influence/unit.md` "S1 ad-wind items closed here" |
| L, F | N-A | no kernel |

## Second item (OLAF wake slices): proven by poison, implemented (2026-12-12)

Brief `notes/agent-briefs/2026-12-12-u5-s1-ad-wind-wake-slice.md`. Pure Fortran in the overlay under `OFK_ADW` (`OFK_ADW=fortran` = the pin's path for W1–W3 and for this item), class B. Evidence under `opt/build/u13-jobs/` and `opt/build/u13-<what>-<job>/`.

### Proof (gate 1): poison and control runs, before any skip

`tests/ad-wind/poison_patch.py` instruments a **copy** of `AeroDyn.f90` (tree `ov13-poison`, root `ov13-poison-root`); `tests/ad-wind/poison.sh` runs each case unpoisoned and with `OFK_ADW_POISON=<set>` in one binary (strict, 1 thread) and compares every output file (`.outb`, `.out`, every VTK incl. grids, `.sum`, `.ech`; `cmpdir.py`). Poison = quiet NaN.
- **A** (`AD_CalcOutput`, after `SetInputsForFVW`): `m%FVW_u(1)%V_wind` and `m%Inflow(1)%InflowWakeVel` on LL+NW+FW, source panels, and every grid **not** read (read = `ofk_ww_gridLive` at `t` or at `(m%FVW%iStep+1)·DTaero`, the `FVW_FinalWrite` time, `FVW.f90:512-516`);
- **B** (`AD_UpdateStates`, after the `:1977` loop): `m%Inflow(i≥2)%InflowWakeVel` on NW+FW and all grids;
- controls: **X** NaN on the read grids of A; **Y** NaN on `m%Inflow(i≥2)` LL; **Z** NaN on `m%Inflow(i≥2)` source panels.

| Run | Result |
|---|---|
| login node, `ww_base ww_g2 ww_srcpnl` (`u13-jobs/poison-login/`) | AB: 3/3 byte-identical; X changed 3/3 (grid VTK), Y changed 3/3 (rc 139: NaN circulation), Z changed on `srcpnl` only (the others have no panels) |
| job **2743981** (`u13-poison-2743981/poison.verdicts`): 25 cases = 4b's 11 BAR variants (`base grid3d quad g0 g2 fw0 fwlive srcpnl dtfvw gedge gend`), the 9 r-test `ad_*OLAF`, and the 5 glue cases with `Wake_Mod = 3` (`5MW_Land_QuadRotor_DLL_WSt_OLAF`, `HelicalWake_OLAF`, `EllipticalWing_OLAF`, `MHK_RM1_Floating_MR`, `5MW_MRSemi_DLL_WSt_WavesIrr`; grep of the r-test inputs) | **AB: 25/25 byte-identical** (every file, rc 0). **X**: changed on all 12 cases that write grid VTK (the 9 BAR variants with grids, `ad_BAR_OLAF`, `ad_BAR_OLAF_RegFunctionPart2`, `ad_Sphere_OLAF`), unchanged on the 13 without grids (`ww_quad`, `ww_g0`, 6 `ad_*OLAF`, the 5 glue cases). **Y**: changed on 22/25; unchanged on `ad_Sphere_OLAF` (no lifting line: empty LL slice) and on `ad_HelicalWakeInf_OLAF`, `HelicalWake_OLAF` (`CircSolvMethod = 3`, prescribed circulation: the LL wind is not used). **Z**: changed on the 2 cases with source panels (`ww_srcpnl`, `ad_Sphere_OLAF`) |

What the runs cover, by the brief's list: the first call at `t = 0` (poison in every `AD_CalcOutput`, incl. the first; `gedge` has a grid at `t = 0`); `FVW_FinalWrite` (`gend`: grids that only `FinalWrite` writes); VTK output with grids (12 cases) and without (`g0`, `B1n2`, …); multi-rotor (`quad`, two glue multi-rotor cases), MHK with OLAF (`MHK_RM1_Floating_MR`), Grid3D wind (`grid3d`), source panels, `DTfvw = 2·DTaero` (`dtfvw`), the glue with `NumCrctn = 1` (`5MW_Land_QuadRotor_DLL_WSt_OLAF`). Not run, argued from the pin:
- `AD_CalcConstrStateResidual` (`AeroDyn.f90:3201-3234`): reads `m%Inflow(1)%RotInflow` and `%GSInflow` only, calls no FVW routine.
- Linearization: unreachable with OLAF (`AD_Init` rejects `Wake_Mod` other than 0/1 when linearizing, `AeroDyn.f90:4891-4894`; `dXdu` "not supported for FVW", `:7680`); the Jacobian routines' own `SetInputsForFVW`/`FVW_CalcOutput` calls (`:7635`, `:7654`) are not changed.
- Checkpoint/restart: the misc values that differ are unread (list under "Not equal outside the values"); the glue resumes with `AD_UpdateStates`, which rewrites `m%Inflow(1:size(u))` (`:1977`) and `m%FVW_u(1:size(u))%V_wind` (`:2027` → `:4220`, whole array) before FVW reads them.

### Readers (pin `file:line`)
- **(a)** `m%FVW_u(1)%V_wind` after `AD_CalcOutput` is read by `FVW_CalcOutput` → `WriteVTKOutputs` → `DistributeRequestedWind_Grid` (`FVW.f90:1539-1541`, `:1618`; used only when `bDoGrid`, `:1621-1641`) and by `FVW_FinalWrite` (`:497-519`, from `FVW_End` `:538`) when no `AD_UpdateStates` follows (glue: `UpdateStates` then `CalcOutput`; the driver calls `CalcOutput` one step behind, `:511-512`). `CalcOutputForAD`'s wind line is commented (`:1444`); `srcPnl_calcOutput` (`:1514`) takes no input; `have_nan` only under `DEV_VERSION` (`FVW_Subs.f90:60`). `m%Inflow(1)%InflowWakeVel` is read only by `SetInputsForFVW` (`AeroDyn.f90:4220`; grep: `:2094-2115`, `:4220`, `:5725` are all its uses in `modules/` and `glue-codes/`).
- **(b)** `m%FVW_u(i≥2)%V_wind` reaches FVW only through `uInterp` (`FVW_Input_ExtrapInterp`, `FVW.f90:629-630`, `:710`; RK4 `:1191-1271`), read on LL (`FVW_CalcConstrStateResidual` `:1378`) and source panels (`srcPnl_ExtVelocities_OnPanels`, `FVW_Subs.f90:2105`); NW/FW are read from `u(1)` only (`FVW.f90:645`); `FVW_CalcContStateDeriv` reads `m%W%Vwnd_NW/FW` (`:843` commented); grids only from `m%FVW_u(1)`.

### Port (overlay, `OFK_ADW` blocks of `AeroDyn.f90`)
| ID | Change | Why equal |
|---|---|---|
| WK-a | `AD_CalcOutput` with FVW: `AD_CalcWind(…, ofkSkipWake=.true.)` (4b's argument: rotor + GS as the pin) then `ofk_adw_wake_read(…, 'CO')`: the wake wind on the read grids only (`ofk_adw_grid_read`); `SetInputsForFVW` runs with `m%FVW_u(1)%V_wind` lent out (`move_alloc`), so its copy + tower block is skipped by its own `allocated` test and the rest is the pin's; then `ofk_adw_vwind_co`: copy + `TwrInflArray` on the read grids, rotor by rotor | the readers above; `IfW_FlowField_GetVelAcc`, `WaveField_GetWaveVelAcc_AD` and `TwrInflArray` are point-wise for every field type except Points (`IStart`, `IfW_FlowField.f90:298-315`), which keeps the pin path (`ofk_adw_wake_sliceable`) |
| WK-b | `AD_UpdateStates` `:1977` loop, `i ≥ 2` with FVW: `AD_CalcWind(…, ofkSkipWake=.true.)` then `ofk_adw_wake_read(…, 'U2')`: LL and source panels only | the readers above; 4b's H3 already applies the tower to these slices only (`ofk_ww_TwrInflSlices`) |
| dump | `OFK_ADW_DUMP`: `m%Inflow(i≥2)%InflowWakeVel` on LL + panels only (was all); new `ofk_adw_dump_co`: `t` and the read grids of `m%FVW_u(1)%V_wind` after every `AD_CalcOutput` with FVW | — |

### Gate results (second item)
Trees (`opt/build/`): `ov13-omp` (all targets), `ov13-fomp`, `ov13-cuda-a100` (`aerodyn_driver`, `openfast`), `ov13-off` (`aerodynlib`), `ov13-fomp-pg` (`-pg`, counts only), `ov13-head-fomp` (HEAD `0fced72` source, i.e. without this item, for the split timing). Build chain: `u13-jobs/build-chain.{sh,log}`.

| Gate | Result | Evidence |
|---|---|---|
| 1 poison/control | **PASS** | above (job 2743981) |
| A1 | **PASS** | `nm` global text `_MOD_` symbols of `libaerodynlib.a`: ov-pin 787 = ov13-off 787 (same set); ov13-omp 790, none missing, the 3 added are 4b/unit 2's (`fvw_subs::fvw_kokkos_release`, `ofk_ww_gridlive`, `ofk_ww_slices`); the new `ofk_adw_*` routines are private to `AeroDyn`. `u13-jobs/a1.*.txt` |
| A2 | **PASS** | `tests/circulation-solve/a2.sh`: every overlay file preprocesses to the pin without `OPENFAST_KOKKOS` (`AeroDyn.f90`: 1704 lines under `#ifdef` now, all units) |
| A5 | **PASS** | `tests/overlay/a5.sh ov-pin ov13-off`: 76 `.mod` identical, flags identical; disassembly identical except source-line immediates of runtime I/O calls (AeroDyn 3 lines, FVW_Subs 71, FVW_BiotSavart 3), as in S1/4b. `u13-jobs/a5.log` |
| L0 `l0_adw.sh` (27 cases: S1's 19 + `olafgrid olafgedge olafgend olafsrc olafturb olaffw gluemhkmr gluemrsemi`) | **PASS 27/27** | job 2744404 (`u13-sys-2744404/l0adw.verdicts`); every output file and the `OFK_ADW_DUMP` (now also the read grids after every `AD_CalcOutput`) default = `OFK_ADW=fortran` |
| R6 | **PASS** | job 2744404, ov13-omp, `ctest -R 'aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'` (63 tests), 8 runs (default / `OFK_ADW=fortran` / all pin paths × strict, fast at 1 thread; default strict and fast at 8 threads): 61/63 in every run, same pass/fail set; the 2 failures are the pin's own (`5MW_Land_BD_Linear`, `MHK_RM1_Floating_MR_Linear`) |
| R6 bitwise (B/A), R7 | **PASS** | 561 output files per run, 267 equal only after the date/time mask; in all 6 comparisons (default vs `OFK_ADW=fortran`, vs all pin paths, strict and fast; 1 vs 8 threads) the same 2 files differ: `5MW_Land_BD_Linear.ModeShapeVTK.chkp`, `5MW_Land_Linear_Aero_CalcSteady.ModeShapeVTK.chkp` (non-OLAF linearization checkpoints; they differ between two default runs as well, 1 vs 8 threads, so they are run-volatile, not this item). `u13-sys-2744404/cmp.*.log` |
| 4b `l0_ww.sh` | **PASS 11/11** | job 2744404 |
| `sys_mhk_ro.sh` | **PASS 12/12** | job 2744404 |
| `sys_twr.sh`, `sys_gs.sh`, `sys_bi.sh` | **FAIL in 2744404, diagnosed, harness fixed, re-run: see next row** | 2744404: `sys_twr` 10/4 (`quad olaf olafrf strike`), `sys_gs` 6/1 (`quad`), `sys_bi` 11/4 (`kite vawt b1n2 quad`; all four are OLAF cases: `ad_Kite_OLAF`, `ad_VerticalAxis_OLAF`, `ad_B1n2_OLAF`, quad rotor OLAF). In each OLAF case the one differing file of the **all-pin-paths vs default** comparison is `ww.dump` (4b's `OFK_WW_DUMP`), which records `m%Inflow(2)%InflowWakeVel(:,1:iWake_end)`, i.e. also the NW/FW slice that WK-b leaves unevaluated; `OFK_ADW=fortran` (part of "all pin paths") evaluates it. `tests/ad-wind/wwdump_diff.py` locates every differing float: in all 10 dumps (`u13-jobs/wwdump-diff-{ad,glue}.txt`) all differing floats lie in the `Inflow(2)` chunk, starting exactly after its LL points (first differing float − chunk start = 3·(LL+P) for the driver cases), none in `V_wind(2)` (the LL+panels copy FVW reads). The `default vs OFK_<unit>=fortran` comparisons (0 diff) and R7 still compare `ww.dump`. `strike` (non-OLAF, `ad_BAR_CombinedCases`): the masked stdout differs only in `- Date: 12/12/2026` vs `12/13/2026` (the job crossed midnight); outputs 0 differ. Fixes: the three scripts leave `ww.dump` out of the all-pin comparison only (as they already did for `adw.dump`, same reason); `strike.sh` and `strike_gs.sh` mask the `Date:` line |
| siblings re-run (fixed harnesses, ov13-omp) | **PASS**: `sys_twr.sh` 14/14 (incl. `strike`), `sys_gs.sh` 7/7, `sys_bi.sh` 15/15 | job 2745785 (`u13-jobs/ofk-ad-wind-sib.2745785.log`, `u13-sib-2745785/`) |
| Mutations (gate 4) | **7/9 caught; 2 equivalent** | `u13-jobs/mutations.log` (`mutate2.py`, tree `ov13-mut`): (b) LL one point short → `olaf olafgrid quad`; (b) panels one point late → `olafsrc`; (b) applied to `u(1)` → `olaf quad`; (a) wind on a read grid one point short, last grid skipped, `V_wind` copy one point short, no tower on the grids → each `olafgrid olafgedge olafgend`. **Missed: the two read-window mutations** (drop the `t` term; drop the `(iStep+1)·DTaero` term). They are equivalent on every call sequence of the driver and the glue: each `AD_CalcOutput` after `AD_UpdateStates(n)` runs at `t = (n+1)·DTaero = (m%FVW%iStep+1)·DTaero`, and the first one (`t = 0`, `iStep = 0`) tests `0` vs `DTaero`, which lie in the same windows for every grid read at `t = 0` (the window reaches `DTaero` past `tEnd`). A glue grid case would not separate them either, so none was added; the two terms are kept as a guard for callers whose `t` is off the `DTaero` grid |
| P2 (CPU, `ov13-fomp`, 8 threads, med Xeon) | **PASS** (table below) | job 2744507 |
| P2 (GPU host, `ov13-cuda-a100`, 4 threads = cores of the allocation, A100 MIG) | **PASS** (table below; noisy) | job 2744695 |
| L, F | N-A | no kernel |

**Timing.** `default vs OFK_ADW=fortran` switches **both** S1 items (W1–W3 and WK-a/b), so it is not the wake skip alone: on the no-OLAF control `5MW_Land_DLL_WTurb` it gives −3.4 % (18.994 → 18.345 s, ranges disjoint), which is W1–W3 only (WK-a/b are inactive without FVW: `ofk_adw_wake_sliceable` is false; S1 measured −2.3 % there on ov7). The wake skip alone is `ov13-head-fomp` (HEAD, W1–W3 on) vs `ov13-fomp`, both default (job 2745965, "split"). Split outputs: equal to the HEAD tree's (text files after masking run date/time, compile date and the `at commit` string, which differs because the HEAD tree was built from `git archive`; `.outb` data arrays bitwise equal), `u13-jobs/split-A.txt`. So on OLAF cases nearly all of the gain is the wake skip (−20.5/−19.4/−12.9 % alone vs −20.8/−19.5/−13.3 % with W1–W3), and on the no-OLAF control the −3.4 % is W1–W3 only.

| Case (5 interleaved reps, median [min–max], s) | `OFK_ADW=fortran` (CPU) | default (CPU) | both S1 items | wake skip alone (split, CPU) | GPU host: fortran → default |
|---|---|---|---|---|---|
| `bar-r8-tree` | 9.505 [9.390–9.607] | 7.531 [7.379–7.610] | −20.8 % | 9.054 [9.045–9.065] → 7.199 [7.192–7.298]: **−20.5 %** | 9.143 [6.949–11.056] → 5.669 [5.052–10.189] |
| `bar-perf-tree` | 15.269 [15.097–15.739] | 12.284 [11.773–12.351] | −19.5 % | 14.601 [14.588–14.613] → 11.762 [11.743–11.771]: **−19.4 %** | 9.689 [9.620–11.382] → 7.052 [6.426–7.106] |
| `5MW_Land_QuadRotor_DLL_WSt_OLAF` | 42.262 [40.307–42.313] | 36.635 [36.398–37.164] | −13.3 % | 39.012 [38.941–39.129] → 33.961 [33.873–34.086]: **−12.9 %** | 31.197 [29.512–31.709] → 26.783 [26.091–28.258] |
| `EllipticalWing_OLAF` | 0.096 [0.091–0.100] | 0.096 [0.083–0.114] | 0.0 % (5 steps, too short to time) | 0.093 [0.084–0.114] → 0.087 [0.084–0.115] (ranges overlap: no claim) | 1.296 [0.435–2.563] → 0.645 [0.432–1.322] (noise) |
| `5MW_Land_DLL_WTurb` (no OLAF) | 18.994 [18.868–19.032] | 18.345 [18.202–18.403] | −3.4 % (W1–W3 only) | 18.292 [18.188–18.339] → 18.237 [18.035–18.274]: −0.3 %, ranges overlap (no effect, as expected without FVW) | 17.648 [17.530–18.022] → 17.057 [17.013–17.142] |

Outputs default = `OFK_ADW=fortran` in every P2 run (rep 1, `cmpdir.py`: 0 differ).

**Wind points per step** (gprof, `ov13-fomp-pg`, 1 thread, job 2744858: `uniformfield_getvel` calls / `ad_updatestates` calls). The `OFK_ADW=fortran` column also contains W2's one extra rotor + GS pass per step (not separated; it is the blade, tower, hub, nacelle and GS nodes of one `AD_CalcWind` call):

| Case (steps) | `OFK_ADW=fortran` | default | ratio |
|---|---|---|---|
| `bar-r8-tree` (300) | 27 993 | 9 835 | ×0.351 |
| `bar-perf-tree` (300) | 42 376 | 14 629 | ×0.345 |
| `5MW_Land_QuadRotor_DLL_WSt_OLAF` (200 `AD_UpdateStates`) | 51 009 | 14 700 | ×0.288 |
| `EllipticalWing_OLAF` (5) | 1 084 | 619 | ×0.571 |

The `OFK_ADW=fortran` values for the BAR cases equal 4b's post-4b counts (27 993, 42 376), as expected. Tower points are not counted (`TwrInflArray` runs as unit S2's kernel; the slice sizes give them: on BAR the `AD_CalcOutput` call drops from all `r_wind` points to the live grids).

### Behaviour differences (not hidden)
- Skipped wind evaluations cannot raise their own errors or warnings (WaveField clamp warning, Grid3D errors on wake points of `u(i≥2)` NW/FW or of `AD_CalcOutput` off the read grids). Points-type fields keep the pin path. A pin run that aborts or warns only there now runs on or warns later; every successful pin run gives the same outputs.
- In `AD_CalcOutput` the tower influence on the read grids is applied after `SetDisturbedInflow` (the pin: before). Both are point-wise with no shared state; outputs bitwise. `CheckTwrInfl` still runs on the same `u` in `RotCalcOutput`/`SetDisturbedInflow` of the same call.
- Misc values that nothing reads now differ (so a checkpoint file differs in those bytes): `m%Inflow(1)%InflowWakeVel` and `m%FVW_u(1)%V_wind` off the read grids after `AD_CalcOutput`; `m%Inflow(i≥2)%InflowWakeVel` and `m%FVW_u(i≥2)%V_wind` on NW/FW and the grids; `m%GridOutputs(:)%uGrid` of grids not output at that call. The debugging dump `OFK_WW_DUMP` differs between default and `OFK_ADW=fortran` in the NW/FW part of `m%Inflow(2)` (above).

### Requests (second item)
About 123 tool requests for the second item (my own count, an estimate; budget 140 + the orchestrator's 60 for the follow-up). Phase stopped once by the harness (hand-back while jobs ran), then resumed for the orchestrator's follow-up list.

Earlier reading (kept for the record):
- `AD_CalcOutput` with OLAF: `AD_CalcWind(u)` (`AeroDyn.f90:2365`) fills `m%Inflow(1)%InflowWakeVel` over all of `r_wind`; `SetInputsForFVW(p,u,1,m)` (`:2378`) copies it into `m%FVW_u(1)%V_wind` (`:4220`) and adds `TwrInflArray` over all points (`:4229`); `FVW_CalcOutput` (`:2381`, `FVW.f90:1472-1547`) reads `u%V_wind` only in `WriteVTKOutputs` → `DistributeRequestedWind_Grid` (`FVW.f90:1618`, grids with `bDoGrid`); `CalcOutputForAD`'s `DistributeRequestedWind_LL` is commented (`:1444`); `srcPnl_calcOutput` (`:1514`) does not take `u`. The next `AD_UpdateStates` rewrites `m%Inflow(1)` (`:1977`) and all of `m%FVW_u(1)%V_wind` (`:4220`) before FVW reads them; `FVW_FinalWrite` reads `m%FVW_u(1)`'s grid slice only (`FVW.f90:497-519`). So the wake part of `:2365` and `:2378` looks needed only on the live grid slices. Not checked: the linearization path (unreachable with OLAF), `AD_CalcConstrStateResidual` with FVW, and the first call (`t = 0`) of `FVW_CalcOutput`. Needs a slice-aware wind call (an `ofkSkipWake`-like option plus a call per live grid slice, `StartNode` kept) and 4b's grid VTK cases plus a dump of the read slices.
- NW/FW part of `u(2)`'s wake wind (`:1977`, `i = 2`): `m%FVW_u(2)%V_wind` reaches FVW only through `uInterp` (`FVW_Input_ExtrapInterp` in `FVW_UpdateStates`), whose read slices are LL (`FVW.f90:1378`) and panels (`FVW_Subs.f90:2105`); NW/FW are read from `u(1)` only (`FVW.f90:645`). 4b's H3 already left the tower influence off those slices with bitwise outputs, which supports the reading, but no mutation shows those values are unread (4b's mutation proved the opposite direction only).

## Resume

Port and second item complete; no job queued. Open: `pandas` for the linearization r-tests (environment, not this unit).

To re-run: `tests/ad-wind/l0_adw.sh <ov7-omp> <work>` (glue cases need the tree's built `5MW_Baseline`, or `OFK_BASELINE`); `sbatch -J ofk-ad-wind-sys tests/ad-wind/cpu.sbatch sys` (R6 + bitwise + R7 + L0 + 4b's L0, about 1.5 h); `... cpu.sbatch perf` (needs ov7-fomp); mutations: `python3 tests/ad-wind/mutate.py <copy root> <build dir> <work> [indices]` with `OFK_BASELINE` set. Build log: `opt/build/u7-jobs/build-chain1.{sh,log}`.

**Build trees, second item** (`opt/build/`): `ov13-omp` (all targets, ctest dirs populated), `ov13-fomp`, `ov13-cuda-a100`, `ov13-off`: current source, safe. `ov13-head-fomp`: HEAD `0fced72` (without the second item), timing reference only. `ov13-fomp-pg`: counts only. `ov13-poison` (+`-root`), `ov13-mut` (+`-root`): **unsafe** (instrumented / mutants). `ov13-impl` (+`-root`): pre-check copy, superseded.

**Build trees, first item** (older source): `ov7-omp` (all targets, ctest dirs populated), `ov7-fomp` (`aerodyn_driver`, `openfast`), `ov7-off` (`aerodynlib`, A5): safe to reuse. `u7-mut`, `u7-mut-repo`: **unsafe** (mutants).

# ad-wind (aerodyn-step sub-unit S1)

Unit 5, sub-unit S1 of the OpenFAST-kokkos port (`notes/aerodyn-step-placement.md` §3 D1–D3, §10; decision #16): remove the wind evaluations in `AD_UpdateStates` that no caller reads, and the per-step allocating copies. Pure Fortran in the `AeroDyn.f90` overlay under `#ifdef OPENFAST_KOKKOS`, no Kokkos, class **B** (bitwise in every mode; the code is mode-independent host Fortran). Runtime A/B switch: `OFK_ADW=fortran` runs the pin's code path for W1–W3 in the same binary (independent of 4b's `OFK_WW`).

## Status (2026-12-11)

**Port done; gates pass** (W1, W2, W3; W4 dropped). Second item not done (reading only, below). Evidence under `opt/build/u7-jobs/` and `opt/build/u7-<what>-<job>/`.
- **Speed (P2, ov7-fomp 8 threads / ov7-omp 1 thread, med Xeon, best of 3, interleaved):** `ad_5MW_GSPotent` 2.306 → **2.077 s (−9.9%)** / 2.250 → 2.034 s (−9.6%); `ad_MHK_RM1_Fixed` 7.603 → **7.293 s (−4.1%)** / 7.605 → 7.313 s (−3.8%); `5MW_Land_DLL_WTurb` 19.314 → **18.878 s (−2.3%)** / 19.200 → 18.654 s (−2.8%). Every run of each pair is faster than every run of the other. The note's §2.3 estimate was 7–10.5% (GSPotent) + copy, 17–26% (MHK), 0.8–1.1% + 1.0–3.7% (5MW): MHK gains less than projected: explained 2026-12-11 (`tests/tower-influence/unit.md`, "S1 ad-wind items closed here"): the r-test runs 600 steps after ≈ 3.8 s of SeaState initialisation; at TMax 600 s the saving is 18.8%, as estimated.
- **Bitwise:** default = `OFK_ADW=fortran` on every output file of 20 L0 cases (+ the per-step dump), of the R6 set (55 ctest cases, strict and fast) and of the P2 runs.

## Files

| File | Change |
|---|---|
| `src/modules/aerodyn/src/AeroDyn.f90` | overlay (4b's blocks untouched): in `AD_UpdateStates` the W1/W2 skips, the W3 borrow/return of storage (`ofk_adw_return`, contained), the dump call; after `AD_UpdateStates`: `ofk_adw_enabled` (reads `OFK_ADW` on every call, no module state), `ofk_adw_refresh_input`, `ofk_adw_same_input`, `ofk_adw_same_mesh`, `ofk_adw_spare_inflow`, `ofk_adw_dump` (L0 hook, `OFK_ADW_DUMP=<file>`). 410 lines under `#ifdef` in the file now (4b's included) |
| `tests/ad-wind/l0_adw.sh` | L0 case matrix (19 cases, driver and glue), three runs per case in one binary, `cmpdir.py` on every file + the dump |
| `tests/ad-wind/mutate.py` | 6 mutations on a copy of `src/` |
| `tests/ad-wind/cpu.sbatch` | `sys` (R6 with bitwise outputs, R7, L0, 4b's L0), `perf` (P2/P4) |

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

## Second item (AD_CalcOutput wake slice with OLAF): not done

Budget did not allow an implementation; this is a reading (pin `file:line`), **unverified by a dump or mutation**.
- `AD_CalcOutput` with OLAF: `AD_CalcWind(u)` (`AeroDyn.f90:2365`) fills `m%Inflow(1)%InflowWakeVel` over all of `r_wind`; `SetInputsForFVW(p,u,1,m)` (`:2378`) copies it into `m%FVW_u(1)%V_wind` (`:4220`) and adds `TwrInflArray` over all points (`:4229`); `FVW_CalcOutput` (`:2381`, `FVW.f90:1472-1547`) reads `u%V_wind` only in `WriteVTKOutputs` → `DistributeRequestedWind_Grid` (`FVW.f90:1618`, grids with `bDoGrid`); `CalcOutputForAD`'s `DistributeRequestedWind_LL` is commented (`:1444`); `srcPnl_calcOutput` (`:1514`) does not take `u`. The next `AD_UpdateStates` rewrites `m%Inflow(1)` (`:1977`) and all of `m%FVW_u(1)%V_wind` (`:4220`) before FVW reads them; `FVW_FinalWrite` reads `m%FVW_u(1)`'s grid slice only (`FVW.f90:497-519`). So the wake part of `:2365` and `:2378` looks needed only on the live grid slices. Not checked: the linearization path (unreachable with OLAF), `AD_CalcConstrStateResidual` with FVW, and the first call (`t = 0`) of `FVW_CalcOutput`. Needs a slice-aware wind call (an `ofkSkipWake`-like option plus a call per live grid slice, `StartNode` kept) and 4b's grid VTK cases plus a dump of the read slices.
- NW/FW part of `u(2)`'s wake wind (`:1977`, `i = 2`): `m%FVW_u(2)%V_wind` reaches FVW only through `uInterp` (`FVW_Input_ExtrapInterp` in `FVW_UpdateStates`), whose read slices are LL (`FVW.f90:1378`) and panels (`FVW_Subs.f90:2105`); NW/FW are read from `u(1)` only (`FVW.f90:645`). 4b's H3 already left the tower influence off those slices with bitwise outputs, which supports the reading, but no mutation shows those values are unread (4b's mutation proved the opposite direction only).

## Resume

Port complete; no job queued. Open: the second item (above); `pandas` for the linearization r-tests (environment, not this unit).

To re-run: `tests/ad-wind/l0_adw.sh <ov7-omp> <work>` (glue cases need the tree's built `5MW_Baseline`, or `OFK_BASELINE`); `sbatch -J ofk-ad-wind-sys tests/ad-wind/cpu.sbatch sys` (R6 + bitwise + R7 + L0 + 4b's L0, about 1.5 h); `... cpu.sbatch perf` (needs ov7-fomp); mutations: `python3 tests/ad-wind/mutate.py <copy root> <build dir> <work> [indices]` with `OFK_BASELINE` set. Build log: `opt/build/u7-jobs/build-chain1.{sh,log}`.

**Build trees** (`opt/build/`, current source): `ov7-omp` (all targets, ctest dirs populated), `ov7-fomp` (`aerodyn_driver`, `openfast`), `ov7-off` (`aerodynlib`, A5): safe to reuse. `u7-mut`, `u7-mut-repo`: **unsafe** (mutants).

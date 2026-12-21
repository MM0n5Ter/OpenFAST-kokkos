# adi-driver: AeroDyn_Inflow, its C binding and the AeroDyn driver in plain C++

Brief: [notes/agent-briefs/2026-12-20-adi-driver.md](../../notes/agent-briefs/2026-12-20-adi-driver.md) (on `main`). Placement note: [notes/adi-driver-placement.md](../../notes/adi-driver-placement.md). Branch `ofk/adi-driver` from `main` f9b889e, pin `12fa3fc`.

## Status (2026-12-20)

- **Analysis done** (placement note): every routine HOST, plain C++ on the type views, class B; five sub-units in the brief's order: S1 `adi` (AeroDyn_Inflow.f90), S2 `cbind-step`, S3 `cbind-init`, S4 `dvr-step`, S5 `dvr-init`.
- **S1 `adi` ported** (CPU): `ADI_Init`, `ADI_ReInit`, `ADI_End`, `ADI_UpdateStates`, `ADI_CalcOutput`, `Init_MeshMap_For_ADI`, `Set_Inputs_For_ADI` run in C++ (`src/modules/kokkos/src/adi-driver/adi.cpp`) behind 6-line shims in the overlay `src/modules/aerodyn/src/AeroDyn_Inflow.f90`; `OFK_ADI=fortran` selects the pin's bodies. `ADI_InitInflowWind` and `concatOutputHeaders` stay Fortran (Q1, Q2). L0 and smoke vs the pin pass on the login node (below).
- **S4 `dvr-step` ported** (CPU): `Dvr_TimeStep`, `Set_Mesh_Motion`, `Shift_ADI_Inputs`, `Dvr_CalcOutputDriver` run in C++ (`src/modules/kokkos/src/adi-driver/dvr_step.cpp`) behind shims in the overlay `src/modules/aerodyn/src/AeroDyn_Driver_Subs.f90`. `OFK_ADI=fortran` selects the pin's bodies, the same switch as S1. `Dvr_WriteOutputs`, `WrVTK_Surfaces`/`WrVTK_Lines` and `userHubMotion` stay Fortran behind thunks: they do file and screen output (A4), and no benchmark deck uses the user hub function. Gates: see "S4 gate results".
- **S2/S3 (C binding) stopped by the user (2026-12-20)**: the benchmarks never use the C binding. Q3 was approved and S2 was drafted, but the drafts were reverted, not committed: no `regen.sh`, view or overlay change of the C binding is on the branch. The draft interface, thunks and header are in the session scratchpad only. The py_ad_* cases still run through the pin's C binding (on the S1 and S4 C++ bodies) and pass.
- **S5 `dvr-init` not started** (time box; see Resume).
- **Cluster jobs skipped by the user (2026-12-20)**: the mutation run, the full-tree A5, the single-precision smoke vs a pin SP tree and the r-test system gate are deferred; the commands are listed under "Deferred". No GPU work in this unit. The `off` and single-precision trees were built on the login node (`-j2`, driver and C-binding targets only).

## Files

| File | What |
|---|---|
| `src/modules/aerodyn/src/AeroDyn_Inflow.f90` | overlay copy of the pin; module-level `use` of `iso_c_binding` and the views, the interface include, one shim per ported routine, the thunk include; all under `#ifdef OPENFAST_KOKKOS` |
| `src/modules/kokkos/src/adi-driver/adi.cpp`, `adi.hpp` | the seven routines in C++ (no Kokkos), C API `ofk_adi_*` |
| `src/modules/kokkos/src/adi-driver/ofk_adi.inc` | Fortran interfaces of the C API, `ofk_adi_consts_t`, the holder type of `u_AD(:)` |
| `src/modules/kokkos/src/adi-driver/ofk_adi_thunks.inc` | 37 `bind(C)` thunks `ofk_adi_cb_*` (inside module `AeroDyn_Inflow`): each makes one pin call with the pin's arguments |
| `src/modules/kokkos/ofk_kernels.cmake` | `adi.cpp` and `dvr_step.cpp` added to `ofk_kernels` |
| `src/modules/aerodyn/src/AeroDyn_Driver_Subs.f90` | S4: overlay copy of the pin. Under `#ifdef OPENFAST_KOKKOS`: module-level `use` of `iso_c_binding` and the views, the interface include, a shim in each of `Dvr_TimeStep`, `Set_Mesh_Motion`, `Shift_ADI_Inputs`, `Dvr_CalcOutputDriver`, and the thunk include |
| `src/modules/kokkos/src/adi-driver/dvr_step.cpp` | S4: the four routines in C++ (no Kokkos), C API `ofk_dvr_*` |
| `src/modules/kokkos/src/adi-driver/ofk_dvr.inc`, `ofk_dvr_thunks.inc` | S4: Fortran interfaces and `ofk_dvr_consts_t`; 17 `bind(C)` thunks `ofk_dvr_cb_*` inside module `AeroDyn_Driver_Subs`, one pin call each (interpTimeValue, EulerConstruct/Extract, Transfer_Point_to_Point, AD_CopyInput, Set_Inputs_For_ADI, ADI_CalcOutput/UpdateStates, SeaSt_CalcOutput, Dvr_WriteOutputs, WrVTK_*, userHubMotion, the wind setter and the unreachable `STOP`s) |
| `tests/adi-driver/l0_adi.sh` | L0 (Fortran vs C++ in one build) and smoke (vs a pin tree), one verdict line per case |
| `tests/adi-driver/py_run.py` | runs an r-test `py_ad_*` driver on a given `.so` and dumps all channels as raw float64 |
| `tests/adi-driver/smoke_cmp.py` | pin-vs-port directory and stdout comparison (version banner and dates masked) |
| `tests/adi-driver/api.sh` | A1 (`_MOD_` lists) and A3 (`nm -D` of `libaerodyn_inflow_c_binding.so`) |
| `tests/adi-driver/mutate.py`, `mut.sbatch` | 32 mutations (deferred) |
| `tests/adi-driver/build.sbatch` | tree builds on `med` |

## Contract (frozen)

The seven routines keep the pin's interfaces (`AeroDyn_Inflow.f90:35,147,177,220,270,495,622`). Callers: `AeroDyn_Driver_Subs.f90:235,280,283,333,338,365,437,498,572,582`; `AeroDyn_Inflow_C_Binding.f90:679,1136,1253,1276,1489,1579`. A2: no caller changes. A3: the C binding source is not overlaid in S1, so its `bind(C)` names and argument lists are the pin's.

## Placement and equivalence class

HOST, plain C++, no Kokkos, no state in C++ (A6/A7 by construction). Declared class **B** for every output, both precisions: the only arithmetic is the tower re-alignment of `Init_MeshMap_For_ADI` (subtractions, one division and one multiply-add per tower node component, in `ReKi`, compiled with `-ffp-contract=off`; `TwoNorm` and `Num2LStr` are NWTC calls through thunks; the literal `0.1` is passed from Fortran, audit A3) and element copies.

## Design

- The pattern of unit `ad-glue`: views built from handles (`ADI::ADI_ParameterType P(p)`, `ADI::FED_Data(FED).WT()`, `u.AD().rotors()(iWT).TowerMotion()`), writes through the views (`P.dt()`, `y.WriteOutput()(i)`, `y.HHVel()(k,iWT)`, tower `Position`/`RefOrientation`), calls into Fortran through thunks with addresses only.
- Fortran-owned temporaries: `InitOut_IW`, `InitOut_AD` of `ADI_Init` and the automatic array `u_AD(size(utimes))` of `ADI_UpdateStates` are allocated and freed by thunks (default initialisation as the pin's locals).
- Errors: `ofk::Err` (`common/ofk_errstat.hpp`) for `SetErrStat`; direct assignments (`errStat=ErrID_Fatal; errMsg='…'` in `Init_MeshMap_For_ADI`) are reproduced as assignments; `ADI_End` passes the caller's own `(errStat, errMsg)` through each callee, in and out, with the caller's length (audit A1).
- Views are rebuilt after any Fortran allocation they would see (`ED_P_2_AD_P_R`, `AD_P_2_AD_L_B`).

## Audit list → L0 case

| # (note §6) | Case(s) |
|---|---|
| A1 `ADI_End` overwrite semantics | every case (normal end); `twr10`, `twrneg` (error ends) |
| A2 `ADI_Init` cleanup on failure | `twrneg` (AeroDyn rejects the descending tower in `AD_Init`: `Failed()` + `cleanup()` of `ADI_Init`, error text and rc compared) |
| A3 literal `0.1` | `twr9` (8.1 %, passes), `twr10` (14.4 %, fatal), double and single precision |
| A4 direct `errStat`/`errMsg` assignment, no return | `twr10` (stdout compared). The two tower-order messages (`:550-558`) are **not reachable** from driver inputs: `AD_Init` requires increasing tower elevations (`ValidateInputData`), so `twrHeightAD < 0` cannot occur for a non-floating turbine; the floating branch is `mhkflt` (no error) |
| A5 `Num2LStr` in the message | `twr10` |
| A6 `u_AD` automatic array | every case |
| A7 `WriteOutput` index arithmetic | `turb` (IfW channels), `py5mw`, `pyb1n2`, `pymhk`, `bem`, `dbemt` |
| A8 `HHVel` per rotor | `multi`, `quad`, `pyhh` |
| A9 `PLExp` | every driver case |
| A10 `Eye` on the tower-base orientation | every case with a tower (equivalent in the driver, see mutate.py) |
| A11 unguarded `allocate` of the maps | `combined` (several cases, `ADI_ReInit`) |
| A12 MHK branches | `mhkfix`, `mhkflt` |
| A13 TailFin `Committed` | no case (no tail-fin deck in `modules/aerodyn`): **not tested** |
| A14 `CompInflow == 1` gate | `turb`, `py*` vs `bem` |
| A15 `FlowField` association | 0: driver decks; 1: `turb`, `py*`; 2 (external FlowField pointer of the C binding): **not tested** |
| A16 `InitOut%Ver` | every case (`.out` banner) |

## Gate results (2026-12-20, login node, GNU 12.3, Kokkos 5.3.0 OpenMP install; build `u18-omp` from job 3007712)

L0 = `OFK_ADI=fortran` twice (ref/ref) and the C++ once, in the same build; smoke = the pin tree `opt/build/main1-pin` (plain pin, `OPENMP=OFF`, DP; read only) vs `u18-omp` with `OFK_MODE=strict`. Driver decks write text at `ES24.16E3` plus `.outb`; Python cases dump every channel as raw float64.

Cases (r-test dir, variant): `bem` ad_BAR_SineMotion; `dbemt` ad_BAR_SineMotion_UA4_DBEMT3; `combined` ad_BAR_CombinedCases (ADI_ReInit); `turb` ad_BAR_SineMotion with InflowWind on a synthetic `.bts` (CompInflow 1); `shutdown` ad_timeseries_shutdown; `gs`, `gsshadow` ad_5MW_GSPotent, ad_AWT_GSShadow; `mhkfix`, `mhkflt` ad_MHK_RM1_*; `multi` ad_MultipleHAWT; `quad` ad_QuadRotor_OLAF (TMax 2); `olaf` ad_BAR_OLAF (full); `b1n2` ad_B1n2_OLAF; `rna` ad_BAR_RNAMotion; `regf` ad_BAR_OLAF_RegFunctionPart2 (TMax 2); `sphere`, `kite`, `vawt`, `ellip`, `helix` the other OLAF decks (TMax 2); `vtk` ad_BAR_SineMotion with WrVTK 2, type 3 (TMax 1); `twr9` nacelle at 149 m vs AeroDyn tower 137 m (8.1 %: passes, tower rescaled); `twr10` nacelle at 160 m (14.4 %: the fatal 10 % message); `twrneg` AeroDyn tower nodes going down (AD_Init rejects them: the failure path of ADI_Init); `py5mw`, `pyb1n2`, `pymhk` the three `py_ad_*` r-tests through `libaerodyn_inflow_c_binding.so`; `pyhh` py5mw with `store_hub_height_velocity` and `write_vtk=2`.

| Case | rc ref/ref/C++ | ref/ref files differing | Fortran/C++ files differing | Fortran/C++ stdout | smoke: text output | smoke: files differing | smoke: stdout | L0 / smoke |
|---|---|---|---|---|---|---|---|---|
| `bem` | 0/0/0 | 0 | 0 of 8 | equal | identical from line 8 (78 lines) | 0 of 6 | equal | PASS / PASS |
| `dbemt` | 0/0/0 | 0 | 0 of 8 | equal | identical from line 8 (196 lines) | 0 of 6 | equal | PASS / PASS |
| `combined` | 0/0/0 | 0 | 0 of 12 | equal | identical from line 8 (110 lines) | 0 of 10 | equal | PASS / PASS |
| `turb` | 0/0/0 | 0 | 0 of 9 | equal | identical from line 8 (78 lines) | 0 of 7 | equal | PASS / PASS |
| `shutdown` | 0/0/0 | 0 | 0 of 8 | equal | identical from line 8 (9008 lines) | 0 of 6 | equal | PASS / PASS |
| `gs` | 0/0/0 | 0 | 0 of 12 | equal | identical from line 8 (2408 lines) | 0 of 10 | equal | PASS / PASS |
| `gsshadow` | 0/0/0 | 0 | 0 of 12 | equal | identical from line 8 (2408 lines) | 0 of 10 | equal | PASS / PASS |
| `mhkfix` | 0/0/0 | 0 | 0 of 30 | equal | identical from line 8 (608 lines) | 0 of 28 | equal | PASS / PASS |
| `mhkflt` | 0/0/0 | 0 | 0 of 30 | equal | identical from line 8 (608 lines) | 0 of 28 | equal | PASS / PASS |
| `multi` | 0/0/0 | 0 | 0 of 10 | equal | identical from line 8 (11 lines) | 0 of 8 | equal | PASS / PASS |
| `quad` | 0/0/0 | 0 | 0 of 16 | equal | identical from line 8 (8 lines) | 0 of 14 | equal | PASS / PASS |
| `olaf` | 0/0/0 | 0 | 0 of 29 | equal | identical from line 8 (68 lines) | 0 of 27 | equal | PASS / PASS |
| `b1n2` | 0/0/0 | 0 | 0 of 72 | equal | identical from line 8 (68 lines) | 0 of 70 | equal | PASS / PASS |
| `rna` | 0/0/0 | 0 | 0 of 12 | equal | identical from line 8 (108 lines) | 0 of 10 | equal | PASS / PASS |
| `regf` | 0/0/0 | 0 | 0 of 29 | equal | identical from line 8 (28 lines) | 0 of 27 | equal | PASS / PASS |
| `sphere` | 0/0/0 | 0 | 0 of 18 | equal | no .out | 0 of 16 | equal | PASS / PASS |
| `kite` | 0/0/0 | 0 | 0 of 17 | equal | identical from line 8 (28 lines) | 0 of 15 | equal | PASS / PASS |
| `vawt` | 0/0/0 | 0 | 0 of 12 | equal | identical from line 8 (208 lines) | 0 of 10 | equal | PASS / PASS |
| `ellip` | 0/0/0 | 0 | 0 of 17 | equal | identical from line 8 (9 lines) | 0 of 15 | equal | PASS / PASS |
| `helix` | 0/0/0 | 0 | 0 of 14 | equal | identical from line 8 (28 lines) | 0 of 12 | equal | PASS / PASS |
| `vtk` | 0/0/0 | 0 | 0 of 187 | equal | identical from line 8 (18 lines) | 0 of 185 | equal | PASS / PASS |
| `twr9` | 0/0/0 | 0 | 0 of 8 | equal | identical from line 8 (78 lines) | 0 of 6 | equal | PASS / PASS |
| `twr10` | 1/1/1 | 0 | 0 of 6 | equal | no .out | 0 of 4 | equal | PASS / PASS |
| `twrneg` | 1/1/1 | 0 | 0 of 6 | equal | no .out | 0 of 4 | equal | PASS / PASS |
| `py5mw` | 0/0/0 | 0 | 0 of 136 | equal | channels.f64 identical (1520 B) | 0 of 134 | equal | PASS / PASS |
| `pyb1n2` | 0/0/0 | 0 | 0 of 316 | equal | channels.f64 identical (13440 B) | 0 of 314 | equal | PASS / PASS |
| `pymhk` | 0/0/0 | 0 | 0 of 163 | equal | channels.f64 identical (6216 B) | 0 of 161 | equal | PASS / PASS |
| `pyhh` | 0/0/0 | 0 | 0 of 136 | equal | channels.f64 identical (1520 B) | 0 of 134 | equal | PASS / PASS |

Totals: **L0 28/28 PASS, smoke vs pin 28/28 PASS** (`bash tests/adi-driver/l0_adi.sh opt/build/u18-omp opt/build/u18-l0` with `PIN=opt/build/main1-pin OFK_NP=4`; verdicts `opt/build/u18-l0.verdicts.log`, details `opt/build/u18-l0/l0_adi.log`, run directories `opt/build/u18-l0/r/modules/aerodyn/<case>.{ref1,ref2,adi,pin}`). The four driver decks and two Python cases the brief names (`ad_BAR_OLAF`, `ad_B1n2_OLAF`, `ad_BAR_SineMotion_UA4_DBEMT3`, `ad_MultipleHAWT`, `py_ad_5MW_OC4Semi_WSt_WavesWN`, `py_ad_B1n2_OLAF`) are `olaf`, `b1n2`, `dbemt`, `multi`, `py5mw`, `pyb1n2`.

Masks used against the pin (`smoke_cmp.py`), all run-volatile or build-identity text: the version banner and build date/commit (the pin tree has a git hash, the worktree build `HEAD-HASH-NOTFOUND`), run dates and times, the wall-clock lines of `RunTimes`/`SimStatus`, the run directory suffix, the port's `[ofk…]` mode announcements and Kokkos' `OMP_PROC_BIND` warning (printed by earlier units' runtime; the script now sets `OMP_PROC_BIND=false`), VTK-reader warnings of the Python reader. Within one build (L0) only dates, times, wall-clock lines and the run directory suffix are masked.

| Gate | Result | Evidence |
|---|---|---|
| L0 (Fortran vs C++ bodies, one build, DP) | **PASS 28/28**; ref/ref also identical in every case | table above |
| Smoke vs pin (strict, DP) | **PASS 28/28**: `.out` identical from line 8, `.outb` identical after the version string, Python channels bitwise, other files identical after masks, same stdout and exit codes | table above |
| A1 | **PASS**: `_MOD_` lists of `libadilib.a`, `libaerodyn_driver_subs.a`, `libaerodynlib.a`: off = pin exactly (156, 107, 1063); omp loses none and adds only compiler-generated symbols of the `ofk_*` types and the view modules | `bash tests/adi-driver/api.sh opt/build/main1-pin opt/build/u18-off opt/build/u18-omp opt/build/u18-api` |
| A2 | **PASS**: changed files are the brief's list only (`src/modules/aerodyn/src/AeroDyn_Inflow.f90`, `src/modules/kokkos/src/adi-driver/`, `src/modules/kokkos/ofk_kernels.cmake`, `tests/adi-driver/`, `notes/adi-driver-placement.md`, `notes/README.md`, `notes/progress.md`); no caller changed | `git diff --name-only f9b889e` |
| A3 | **PASS**: `nm -D` of `libaerodyn_inflow_c_binding.so`: 3379 pin exports all present with the same type; `ADI_C_*` 12/12; new exports: 428 `ofk_*` C symbols, 540 Kokkos, 42 C++ runtime, and 1023 others that are all Fortran view modules (`__*_views_MOD_*`), earlier units' module symbols and C++ in `ofk_*` namespaces; this unit adds `ofk_adi_*` and 7 compiler-generated `__aerodyn_inflow_MOD_*Ofk_adi_*` symbols. The C binding source is the pin's (not overlaid), so the `bind(C)` argument lists are unchanged | same script, `opt/build/u18-api/so.*` |
| A4 | **PASS**: driver `.out` (from line 8) and `.outb` (after the version) byte-identical to the pin, VTK files identical (`vtk`: 185 files), screen messages and exit codes identical (`twr10`, `twrneg`: rc 1, same text) | table above |
| A5 (this unit's files) | **PASS** on the `off` tree built on the login node (targets `aerodyn_driver aerodyn_inflow_c_binding`, `-j2`): `aerodyn_inflow.mod` identical, 82/82 `.mod` identical; `AeroDyn_Inflow.f90.o` differs from the pin in 2 instructions, both `movl $imm,…(%rsp)` line numbers of the two `STOP`/`print` statements (0x295→0x2d5, 0x21d→0x257), as in units 1–4; the other differing objects are earlier units' files | `opt/build/u18-a5.log`; full-tree A5 deferred |
| A6 | **PASS**: no non-const `static` in `adi.cpp` (only `static const char RoutineName[]`); no state kept between calls; several rotors in one instance (`multi`, `quad`) pass | `grep -n static src/modules/kokkos/src/adi-driver/adi.cpp` |
| R3 (literal) | `0.1` passed from Fortran (`ofk_adi_cb_consts`); `twr9`/`twr10` straddle it (DP) | SP: see below |
| Single precision | **PASS (L0)**: `u18-omp-sp` (`-DDOUBLE_PRECISION=OFF`, targets `aerodyn_driver aerodyn_inflow_c_binding`, login node `-j2`) builds; L0 15/15 byte-identical Fortran vs C++ (`bem dbemt combined turb mhkfix mhkflt multi olaf twr9 twr10 twrneg vtk py5mw pyb1n2 pyhh`; `twr9`/`twr10` straddle the single-precision `0.1`). No pin SP tree with the driver exists, so no SP smoke vs the pin | `opt/build/u18-l0-sp.verdicts.log` |
| Mutation check | **deferred: cluster jobs skipped by user** (`mutate.py --check`: 32 patterns, each found once) | see "Deferred" |
| R6 r-test system gate | **deferred: cluster jobs skipped by user** | see "Deferred" |
| P2 | not measured (decision #2: porting, not speed); S1 adds a handful of view builds and thunk calls per step | — |


## S4 gate results (2026-12-20, login node; trees `u18-omp`, `u18-off`, `u18-omp-sp` rebuilt incrementally with `OFK_JOBS=2`)

`OFK_ADI=fortran` now selects the pin's bodies of S1 and S4 together. So L0 compares the whole Fortran driver step and AeroDyn_Inflow against their C++ versions, in one build.

| Gate | Result | Evidence / command |
|---|---|---|
| L0 + smoke, DP, all 28 cases | **PASS 28/28**. Byte-identical Fortran vs C++ (ref1 = ref2 as well), and identical to the pin tree `main1-pin` (`.out` from line 8, `.outb` after the version token, masked stdout). The cases include the benchmark driver decks `ellip` (ad_EllipticalWingInf_OLAF), `olaf` (ad_BAR_OLAF, full length), `mhkfix`/`mhkflt` (MHK, floating base motion from file), `bem`/`dbemt` (BEM), and `rna` (RNA motion) | `PIN=opt/build/main1-pin bash tests/adi-driver/l0_adi.sh opt/build/u18-omp opt/build/u18-l0-s4` → `opt/build/u18-l0-s4.verdicts.log` |
| Found and fixed by L0 | The first run failed only `mhkflt`: `PtfmYaw` was -0 in Fortran and +0 in C++. The cause: gfortran's inline `matmul` starts each sum at 0, and the port's 3x3 product started at the first term. The fix starts it at 0; mhkflt then passed, and the full rerun above is with the fix | `opt/build/u18-l0-s4.try1.verdicts.log`, `u18-l0-s4.quick.log` |
| A1 | **PASS**: `libaerodyn_driver_subs.a` off = pin (107 `_MOD_`); omp loses none and adds only `ofk_dvr_putmsg`, `ofk_dvr_seast_loc`, `ofk_dvr_consts_t`'s compiler symbols and the `AeroDyn_Driver_Views` module; `libadilib.a` and `libaerodynlib.a` as in S1 | `bash tests/adi-driver/api.sh opt/build/main1-pin opt/build/u18-off opt/build/u18-omp opt/build/u18-api-s4` |
| A3 | **PASS**: the 3379 pin exports of `libaerodyn_inflow_c_binding.so` are all present with the same type; `ADI_C_*` 12/12; the C-binding source is the pin's (not overlaid) | same |
| A2, A4 | **PASS**: no caller changed (`AeroDyn_Driver.f90`, `Dvr_InitCase` call the same routines). Output files, screen text and exit codes are identical to the pin (smoke) | — |
| A5 (this unit's files) | **PASS** on `u18-off`: `aerodyn_driver_subs.mod` identical to the pin; the disassembly of `AeroDyn_Driver_Subs.f90.o` is identical (0 differing lines) | `objdump -d` of `main1-pin` vs `u18-off` |
| Single precision | **PASS (L0) 16/16** (16 cases: `bem dbemt combined turb mhkfix mhkflt multi olaf ellip twr9 twr10 twrneg vtk py5mw pyb1n2 pyhh`), byte-identical Fortran vs C++. No pin SP tree exists, so there is no SP smoke vs the pin | `opt/build/u18-l0-sp-s4.verdicts.log` |
| Mutation (S4), full-tree A5, r-test system gate | deferred: cluster jobs skipped by user | `sbatch tests/adi-driver/mut.sbatch` (after adding S4 mutations to `mutate.py`); full-tree A5 and r-test as under "Deferred" |

S4 bitwise notes: every S4 sum, product and kind conversion follows the pin's evaluation order and kinds. Examples: `(freq*amp)` in ReKi times `cos` in DbKi; the rate updates `RotationVel + Orientation(row,:)*rate` summed in R8Ki and then rounded to ReKi; `MODULO` done the gfortran way (fmod, shift into the sign of p, zero takes the sign of p); `real(dT*(nt-1)*rotSpeed, ReKi)*R2D`. EulerConstruct and EulerExtract are called through thunks, so their R4/R8 generic resolution is the pin's. R2D, D2R and RPS2RPM come from the NWTC module variables.

## Bitwise claims

- **A. Equality with the Fortran.** S1 has no strict/fast split. In one build, the C++ bodies give byte-identical output files, stdout and exit codes to the pin's Fortran bodies on all L0 cases. Against the plain pin tree, the overlay build in `OFK_MODE=strict` gives `.out` byte-identical from line 8, `.outb` identical after the version string, every other output file identical after masking dates and the version, and the same exit codes and screen output, on all smoke cases, including the four driver decks and the two Python cases the brief names. Single precision: L0 byte-identical (15 cases); no SP smoke vs the pin (no pin SP driver tree).
- **B. Reproducibility.** The two `OFK_ADI=fortran` runs of every case are byte-identical (ref/ref column). Thread counts are not relevant to S1 (serial C++; `OMP_NUM_THREADS=1` for the other units' kernels).

## Deferred: cluster jobs skipped by user

| Gate | Command (from the worktree) |
|---|---|
| Mutation check (32 mutations, `tests/adi-driver/mutate.py`; `--check` passes: every pattern found once) | `sbatch -J ofk-adi-driver-mut tests/adi-driver/mut.sbatch` |
| A5 (full `off` tree vs pin, `.mod` and objects) | `sbatch -J ofk-adi-driver-build tests/adi-driver/build.sbatch "off:u18-off"` then `bash tests/overlay/a5.sh <pin tree> opt/build/u18-off` |
| Single-precision smoke vs a pin SP tree | `sbatch -J ofk-adi-driver-build tests/adi-driver/build.sbatch "pin:u18-pin-sp" "aerodyn_driver aerodyn_inflow_c_binding"`, then `PIN=opt/build/u18-pin-sp bash tests/adi-driver/l0_adi.sh opt/build/u18-omp-sp <work>` |
| R6 r-test system gate (`ctest -R '^ad_|^py_ad_'` on `u18-omp`, strict and default) | full build of `u18-omp` (job above with config `omp:u18-omp`), then `ctest -R '^ad_\|^py_ad_'` in a `med` job; the full system gate runs on merged `main` later (brief) |

## Questions (conservative option taken)

- **Q1** `ADI_InitInflowWind` stays Fortran (InflowWind set-up on IfW types without views). Port it once IfW views exist?
- **Q2** `concatOutputHeaders` stays Fortran (`move_alloc` on allocatable character arrays; also used by `UA_Dvr_Subs.f90`).
- **Q3** S2/S3 (C binding) need views of `AeroDyn_Inflow_C_Binding_Types` (one line in `tools/ofk-registry/regen.sh`) or one accessor thunk per module variable. The registry change is outside this brief's file list. Allow it?
- **Q4** `AeroDyn_Driver.f90`'s `program` stays Fortran (entry point and exit-code handling through `ProgAbort`/`NormStop`).
- **Q5** The shared pin r-test tree (`deps/openfast/reg_tests/r-test/modules/aerodyn/`) carries 20 untracked self-links `<case>/<case>` created at 20:46–20:47 today, pointing into `wt/ad-setup-linear` (not by this unit; `git -C deps/openfast/reg_tests/r-test status`). This unit did not remove them (never edit `deps/openfast`); `l0_adi.sh` skips them. Who cleans them up?

## Build trees

| Tree | Config | Built by | Reuse |
|---|---|---|---|
| `opt/build/u18-omp` | omp, DP, targets `aerodyn_driver aerodyn_inflow_c_binding` | job 3007712, then incremental on the login node (`OFK_JOBS=2`) for S4 | safe (matches the S4 commit's sources) |
| `opt/build/u18-off` | off, DP, same targets | login node `-j2`, incremental for S4 | safe |
| `opt/build/u18-omp-sp` | omp, SP, same targets | login node `-j2`, incremental for S4 | safe |
| `opt/build/main1-pin` | plain pin, DP (not this unit's; read only) | earlier | reference only, do not rebuild |

## Resume

Done: S1 `adi` and S4 `dvr-step`, both with gates passing on the login node. S2/S3 (C binding) are stopped by the user: the benchmarks never use the C binding.

Next, in order (benchmark path first; the user's plan of 2026-12-20):
1. **S5 `dvr-init`** (once per run or case; placement note §S5). Suggested cut, smallest first:
   - `Init_Meshes` (:615-718): arithmetic on point-mesh positions and orientations. `matmul(transpose(R), v)` is mixed R8Ki/ReKi; each sum starts at 0, as in S4. `CreateInputPointMesh`, `MeshMapCreate`, the two `allocate`s and the list-directed `print*` block stay behind thunks (A4).
   - Then `Dvr_InitCase` (:143-308) and `Init_ADI_ForDriver` (:447-612): control flow.
   - Then `Dvr_InitializeDriverOutputs` (:1553-1639) and `setVTKParameters` (:1778-1920).
   - `Dvr_ReadInputFile`, `ValidateInputs` and `Dvr_InitializeOutputs` parse input or write file headers: keep them Fortran, or port them last.
   Use the same pattern: `ofk_dvr_*` entries, thunks in `ofk_dvr_thunks.inc`, the `OFK_ADI=fortran` switch, and L0 on all 28 cases.
2. The S4 leftovers: `Dvr_WriteOutputs`, `WrVTK_*` and `userHubMotion` (output and user code; not needed for the benchmarks' arithmetic).
3. S2/S3 (C binding) only if the user brings them back. Q3 is approved; the drafts of `ofk_adic.inc`, `ofk_adic_thunks.inc` and `adic.hpp` were not committed.
4. Deferred cluster gates (mutation with S4 mutations added, full-tree A5, r-test system gate), when cluster jobs are allowed again.

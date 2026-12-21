# olaf-rest (the rest of OLAF: glue, setup, I/O, host routines)

Analysis: [notes/olaf-rest-placement.md](../../notes/olaf-rest-placement.md). Every `file:line` is on the pin `12fa3fc`. Branch `ofk/olaf-rest` (from `main` f9b889e), worktree `wt/olaf-rest`.

## Status (2026-12-20)

- **Analysis done**: placement note with the inventory of what is already ported, the cut into sub-units S1–S7 (+ a later kernel unit for the segment treecode and quad panels), the glue audit list G1–G22, the branches only modified decks reach.
- **S1 `fvw-step-glue` ported** (plain C++ on the type views, behind shims in `FVW.f90`): `FVW_UpdateStates`, `FVW_CalcConstrStateResidual`, `CalcOutputForAD`, `FVW_CalcOutput`, `CalculateInputsAndOtherStatesForUA`, `UA_UpdateState_Wrapper`, `UA_SetGammaDyn`. L0 (in-binary A/B) passes bitwise: 26/26 cases in double precision (22 AeroDyn-driver cases incl. 8 modified decks, 4 OpenFAST glue cases) and 22/22 in single precision; the smoke vs the pin tree passes bitwise on 4 decks; A1, A2, A5, A6 pass. See "Gate results".
- **Cluster jobs skipped by the user (2026-12-20)**: no Slurm job was run for this unit (the one submitted build job, 3007721, was cancelled while it configured). Every gate that needs a cluster job is marked *deferred: cluster jobs skipped by user* below, with the command that runs it.
- **S3 `fvw-wake-pack` and S2 `fvw-step-host` ported on the benchmark path (2026-12-21)**: see their section; L0 bitwise DP 26/26 and SP 22/22 each, smoke vs `main1-pin` bitwise on 5 decks, A1/A2/A5/A6 pass. S4-S7 and the rest of S2 (`Wings_ComputeCirculation` glue): not started (Resume).

## Sub-unit S1 `fvw-step-glue`

### Files

| Frozen (pin) | Port (overlay) |
|---|---|
| `modules/aerodyn/src/FVW.f90` (7 routines above) | shims in `src/modules/aerodyn/src/FVW.f90`: module-level `use iso_c_binding`, `use FVW_Views, only: ofk_views_anchor_FVW`, `#include "olaf-rest/ofk_fvw_glue.inc"` (interfaces + `ofk_fvwg_consts_t`); a 10-line shim at the top of `FVW_UpdateStates`, `FVW_CalcConstrStateResidual`, `FVW_CalcOutput`; the thunks `#include "olaf-rest/ofk_fvw_glue_thunks.inc"` at the end of the module. All under `#ifdef OPENFAST_KOKKOS` |
| — | `src/modules/kokkos/src/olaf-rest/`: `fvw_glue.cpp` (the 7 routines), `fvw_glue.hpp` (C API), `ofk_fvw_glue.inc`, `ofk_fvw_glue_thunks.inc` (33 thunks); block appended to `src/modules/kokkos/ofk_kernels.cmake` |
| — | `tests/olaf-rest/`: `l0_fvwg.sh` (L0), `smoke.sh` (vs a pin tree), `mutate.py` (23 mutations), `build.sbatch` |

### Design

- **Switch**: `OFK_FVWG=fortran` runs the pin's body (unchanged below the shim) in the same binary; default is C++. Read on every call (no state).
- **Entry**: the shims of the public `FVW_UpdateStates`/`FVW_CalcOutput` and of `FVW_CalcConstrStateResidual` call C++. The C++ `UpdateStates` reaches CCSR through its Fortran entry (thunk), so the `intent(out)` deallocation of `z_out` happens as on the pin (G5). The four internal routines are called C++ → C++.
- **Arrays of types** `u(:)`, `AFInfo(:)`: the shim passes `ofk_handle(u(1))` and `size(u)`; it falls back to the pin's body unless `is_contiguous(u)`, `is_contiguous(AFInfo)`, `size(u) >= 2`, `size(AFInfo) >= 1` (the callers pass allocatable arrays, `AeroDyn.f90:2031`). Thunks rebuild the arrays with `c_f_pointer(…, [n])`.
- **Locals** `uInterp`, `z_guess`: Fortran objects allocated by a thunk at entry and destroyed (`FVW_Destroy*`, `deallocate`) by an RAII guard on every exit, as `CleanUp` (G6).
- **Kept in Fortran on purpose**: every allocation/copy/destroy/interpolation of a registry object (#17); the milestone notices with their `save` flags (thunk `ofk_fvwg_cb_notices`, G1: shared by all instances as on the pin, and no C++ static, A6); `NodeText` (`Num2LStr`, `character(25)`); `WrScr`; every call into another sub-unit or module.
- **Arithmetic of its own** (class B, `-ffp-contract=off`): re-evaluation and wake-step tests (double), `ShedScale` (double quotient rounded once to ReKi), `iStepFVW = floor(t/DTfvw + 1e-6)`, `v_ac = (sin α·U, cos α·U)`, the dynamic-gamma average `0.5·Cl·U·c` and `(a+b)·0.5` left to right, copies and zero fills.
- **Errors**: `ofk::Err` (`common/ofk_errstat.hpp`, checked against `SetErrStat` by unit ad-glue). Pin quirks kept: `FakeGroundEffect` and `UA_SetGammaDyn` get and reset the routine's own pair (G3, G4); the status of `FVW_CopyContState` and `AllocAry` is not checked; `UA_UpdateState_Wrapper` adds the last node's warning twice (G18).
- **Not ported (dead or compile-time false)**: `DEV_VERSION`/`OLAF_PROFILING` blocks, `nP`/`nNWEff`/`nFWEff` (only used by the `DEV_VERSION` print), `if(.false.) print*`. The `Invalid time integration method` branch is ported though unreachable (`FVW_IO.f90:191`).

### Equivalence

Declared class **B** for every output in both precisions. No strict/fast split (one TU, plain C++, default `ofk_kernels` flags: `-ffp-contract=off`, `-fno-math-errno`, `-fno-trapping-math`). No OpenMP, no Kokkos, no handle, no state between calls (A6, A7 by construction).

### Gate results (2026-12-20, login node only)

Build tree: `opt/build/u17-omp` (config `omp`, DP, `OPENMP=OFF`), built on the login node with `OFK_JOBS=2`. Pin tree for the smoke: `opt/build/u15-pin` (plain pin, DP, `OPENMP=OFF`; the pin is frozen, so the tree of unit wake-convection is reused).

| Gate | Result | Evidence |
|---|---|---|
| Ref vs ref per case (pin glue twice, same binary) | **PASS**: 0 differing files in all 22 cases | `opt/build/u17-l0-dp.verdicts`, `u17-l0-dp/l0_fvwg.log` |
| L0, C++ glue vs pin glue, DP, strict | **PASS 22/22**: every output file byte-identical (`.out` at ES24.16E3, `.outb`, all VTK, summaries) and stdout identical after masking wall-clock text. Cases: the 9 r-test OLAF decks (`bar`, `barpart`, `b1n2`, `ell`, `helix`, `kite`, `quad`, `sphere`, `vawt`), modified decks `rk4`, `frozen`, `fwstart`, `dtfvw` (overcycling, DTfvw = 2 DT), `noind`, `noindcp`, `dstall` (Kite + DStallOnWake), `kiterk4` (UA + RK4), the wake-wind variants `srcpnl`, `g2`, `gedge`, `gend`, `fwlive`. Each modified deck's output differs from its base deck (the option took effect); the three milestone notices appear in the stdout compared | `tests/olaf-rest/l0_fvwg.sh`, same log |
| L0 glue cases (`openfast`, TMax 2 s where trimmed) | **PASS 4/4**: `gluequad` (overcycling DT 0.025/DTfvw 0.05, UA, `NumCrctn=1`), `gluemrsemi` (overcycling, UA), `glueell`, `gluehelix`: every file byte-identical, stdout identical. **The re-evaluation branch (G7, G8) is not reached**: no `reevaluation` info line in `gluequad`'s stdout on either side, so `NumCrctn=1` does not call `FVW_UpdateStates` twice at the same `t` in this deck; open | `opt/build/u17-l0-glue.verdicts` |
| L0 single precision (`u17-sp`, `-DDOUBLE_PRECISION=OFF`) | **PASS 22/22** (the AeroDyn-driver cases; ref/ref 0 diff in all) | `opt/build/u17-l0-sp.verdicts` |
| Smoke vs pin tree, strict | **PASS**: `ad_BAR_OLAF`, `ad_B1n2_OLAF`, `ad_EllipticalWingInf_OLAF`, `ad_Kite_OLAF`: `.out` byte-identical from line 8; VTK 19/19 and 61/61 files byte-identical (Elliptical, Kite write no VTK) | `opt/build/u17-smoke-login.verdicts`; `tests/olaf-rest/smoke.sh $B/u15-pin/modules/aerodyn/aerodyn_driver $B/u17-omp/modules/aerodyn/aerodyn_driver <work>` |
| A1 | **PASS**: every `_MOD_` symbol of `libaerodynlib.a` of `u15-off` is in `u17-omp`; S1 adds only `__fvw_MOD___copy_fvw_Ofk_fvwg_consts_t` (the bind(C) constants type, as ad-glue's `ofk_adg_consts_t`); `ofk_fvwg_*` are C symbols | `nm` comparison, this session |
| A2 | **PASS**: `FVW.f90` preprocessed without `OPENFAST_KOKKOS` is the pin's, line for line (191 lines under `#ifdef`) | `tests/circulation-solve/a2.sh` |
| A5 | **PASS**: `tests/overlay/a5.sh ov-pin u17-off`: 76/76 `.mod` identical; `FVW.f90.o` identical (27,370 lines), compile flags identical; the other differing objects are other units' files (source-line immediates, as recorded in their cards) | `opt/build/u17-a5.log` |
| A6 | **PASS** (grep): no non-const `static` in `olaf-rest/`; no C++ state between calls | grep |
| Mutation check | **deferred: cluster jobs skipped by user**. 23 mutations, patterns verified (`mutate.py --check`) | `sbatch -p med -c 16 -J ofk-olaf-rest-mut --wrap "python3 tests/olaf-rest/mutate.py $B/u17-mut-root $B/u17-mut $B/u17-mut-work"` |
| R6/R8 system gate (all OLAF r-tests, glue cases), P2/P4 | **deferred: cluster jobs skipped by user** (and the full system gate runs on merged `main`, brief) | `sbatch -J ofk-olaf-rest-build-omp tests/olaf-rest/build.sbatch omp $B/u17-omp`, then `ctest -R OLAF` in the tree and `l0_fvwg.sh` on all cases with `OFK_NP=12` |
| GPU | N/A (plain host C++; no GPU jobs in this phase) | — |

### Bitwise claims

**A. Equality with the Fortran** (DP, `OFK_MODE=strict`, host CPU of the login node): on the 22 L0 cases, every output file and the filtered stdout of the C++ glue equal those of the pin's FVW glue in the same binary; on the 4 smoke decks, the overlay binary equals the plain pin binary (`u15-pin`). The same holds in single precision on the 22 AeroDyn-driver cases, and in double precision on 4 OpenFAST glue cases. Not claimed: the re-evaluation branch (not reached), fast mode (S1 has no fast mode; the kernels it calls keep their own claims), GPU.
**B. Reproducibility**: two runs of the pin glue in the same binary are identical on all 22 cases.

### Audit list → L0 case

| # | L0 / check |
|---|---|
| G1 notice flags in Fortran | `b1n2`, `fwlive`, `frozen` stdout (notices present and identical) |
| G2 `iStepFVW` | same |
| G3, G4 caller's pair reset | review; `dstall` |
| G5 intent(out) z_out | every case (CCSR through the Fortran entry) |
| G6 locals destroyed | every case; error path: open |
| G7, G8 re-evaluation | **open**: no case reaches it (`gluequad` does not re-evaluate); needs a driver that calls `FVW_UpdateStates` twice at one `t` |
| G10 ShedScale | every case; `dtfvw` |
| G11 overcycling interpolation | `dtfvw`, `gluequad`, `gluemrsemi` |
| G12 counts of u/utimes | `rk4`, `kiterk4` |
| G13–G15 CCSR allocations, source panels | every case; `srcpnl` |
| G16 Vind copy / zero | every case; `noind` |
| G17 UA inputs | `kite`, `kiterk4`, `dstall`; `noindcp` |
| G18, G19 UA wrapper messages | review (no UA warning in the decks) |
| G20 dynamic gamma | `dstall` |
| G22 VTK step | `b1n2` (VTK at every step), `bar` |

## Sub-units S3 `fvw-wake-pack` and S2 `fvw-step-host` (benchmark path only; 2026-12-21)

Brief: [2026-12-20-olaf-rest-s2s3](../../notes/agent-briefs/2026-12-20-olaf-rest-s2s3.md). Scope cut by the user: only what the benchmark decks run (benchmark 1 elliptical wing `ad_EllipticalWingInf_OLAF`/`EllipticalWing_OLAF` and its `wake` deck with one grid; the BAR OLAF decks of benchmark 3: Euler, `VelocityMethod` 1 and 2, `ShearModel` 0, `WakeAtTE`, grids only in the visualisation decks).

### Files

| Frozen (pin) | Port (overlay) |
|---|---|
| `FVW_Subs.f90`: `PackConvectingPoints`/`UnPackInducedVelocity` (`:1416-1481`), `CountCPs` (`:900`), `PackPanelsToSegments` (`:913-1005`) with `CountSegments` (`:860`), `SegmentsToPartWrap` (`:1188-1232`), `DistributeRequestedWind_Grid` (`:699-737`), the packs of `InducedVelocitiesAll_OnGrid_Calc` (`:1133-1185`); `FVW_VortexTools.f90` callees `LatticeToPoints`, `LatticeToSegments`, `VecToLattice`, `SegmentsToPart`, `FlattenValues`, `DeflateValues` (`:189-451`) | **S3**: shims in `src/modules/aerodyn/src/FVW_Subs.f90` (under `#ifdef OPENFAST_KOKKOS`, the pin's body after them); C++/Kokkos host space in `src/modules/kokkos/src/olaf-rest/fvw_pack.cpp` (+ `fvw_pack.hpp`, `ofk_fvw_pack.inc`) |
| `FVW_Subs.f90`: `Map_LL_NW` (`:191-254`), `Map_NW_FW` (`:257-322`) with `PlaceTipRoot`, `GammaTrailed`, `CurvilinearDist` (`FVW_VortexTools.f90:102-185`), `DistributeRequestedWind_LL` (`:642-665`), `PackLiftingLinePoints`/`UnPackLiftingLineVelocities` (`:1601-1654`) with `LatticeToPoints2D`, `VecToLattice2D`, `interpextrap_cp2node` (`FVW_VortexTools.f90:234-280, 528-552`), `FVW_AeroOuts` (`:1719-1782`), `AlphaVrel_Generic` (`:1785-1804`); `FVW_Wings.f90`: `Wings_Panelling` (`:129-237`) with NWTC `TwoNorm`, `Cross_Product`, `InterpArray`, `EqualRealNos` | **S2**: shims in the same `FVW_Subs.f90` and in `src/modules/aerodyn/src/FVW_Wings.f90`; plain C++ (serial) in `src/modules/kokkos/src/olaf-rest/fvw_host.cpp` (+ `fvw_host.hpp`, `ofk_fvw_host.inc`) |
| — | `ofk_kernels.cmake`: the two TUs listed; `tests/olaf-rest/l0_fvwg.sh` takes `OFK_L0_REF` (switch of the reference runs) and `OFK_L0_MODE`; `smoke.sh` takes `glue:<deck>` |

`FVW_VortexTools.f90` is **not overlaid**: its routines on the path are ported as C++ callees of the shimmed `FVW_Subs`/`FVW_Wings` routines (their Fortran bodies keep serving other callers).

### Design

- **Switches**: `OFK_FVWP=fortran` (S3) and `OFK_FVWH=fortran` (S2) run the pin's bodies in the same binary; default C++. Read on every call. Every C++ entry checks shapes and bounds **before any write** and returns 1 to refuse; the shim then runs the pin's body (so a refusal is never a wrong result; the L0 stdout comparison catches any refusal message).
- **S3** (Kokkos `DefaultHostExecutionSpace`, unmanaged pointers from the type views): every `iHead` counter becomes a closed-form offset (per wing for the point packs; per panel row for `LatticeToSegments`: `rowStart = (iDepth-iDepthStart)*((nSpan-1)*(1+bShed)+1)`, the last row adds segment 4-3), so every launch writes disjoint elements; fills before copies as on the pin. Pin quirks kept: `SegConnct`, `SegPoints`, `SegGamma` set to -1 over the whole arrays but not `SegEpsilon`; `SegConnct(3, iHeadC_bkp:) += nNW` to the **end of the array**; mirror after; `m%CPs = -999.9`, the `Vind_NW`/`Vind_FW` sentinels -9999 and the 2222 tail, `Part%* = -99999.99` (sentinels passed from Fortran in kind ReKi). `SegmentsToPartWrap` is ported for `allocPart = .false.` only (the pin's per-step calls); `allocPart = .true.` stays Fortran.
- **S2** (plain C++): `Map_NW_FW`'s `Gamma_t`/`sCoord` are allocated and freed unused on the pin (not ported); `PlaceTipRoot` leaves `Gamma_max` (intent out) unset when `nSpan <= 2`, so `FWGamma(iW)` keeps its 0 (kept); `minloc`/`maxval` first-index ties; `sum` in order from 0. Default-kind literals (`0.15`, `0.85`, `1e-6`, `3.14`, `1.3`, `1.7`, `4.`, `3.`): OpenFAST compiles DP with `-fdefault-real-8`, so a default literal has the kind of ReKi in both builds; `OFK_LIT` uses the float literal in SP (no double rounding). Mixed kinds of `Wings_Panelling` (Position ReKi + TranslationDisp R8Ki; `DP*Orientation` R8Ki) evaluated in R8Ki and rounded once. `MATMUL` of an explicit-shape R8Ki(3,3) and a ReKi(3) (inlined by gfortran) summed from 0 over k in R8Ki. `Wings_Panelling` receives the mesh handles through a local `type(c_ptr)` array built in the shim.
- **Overlap rule**: the units already on `main` keep their entry points (`ofk_iv_*` sources/evaluation after the S3 packs, `ofk_wc_*` for the wake's NW/FW wind slices, `ofk_cs_*` inside the circulation solve); S2/S3 port only what those leave in Fortran.

### Coverage (each C++ entry is executed)

A temporary build with a call trace in each entry (reverted; evidence `opt/build/u17-s23-trace.txt`), on `bar`, `g2`, `kite`, `noindcp`: all 15 entries are called (`ofk_fvwp_{pack_cps, unpack_uind, pack_segments, seg2part, wind_grid, grid_pack, grid_deflate}`, `ofk_fvwh_{map_ll_nw, map_nw_fw, wind_ll, wings_panelling, alpha_vrel, aero_outs, pack_ll, unpack_ll}`); `alpha_vrel` only in the UA deck `kite`; the `InductionAtCP = F` branch of the LL pack in `noindcp`; `seg2part` with `VelocityMethod` 2 (`bar`, `noindcp`). `Map_NW_FW`'s `PlaceTipRoot` branch runs once the NW is full with `nFWPanels > 0` (the "near wake is at full extent" notice in `bar`, `rk4`, `frozen`, `fwstart`, `fwlive`; `fwlive` also fills the far wake).

### Skipped (not on a benchmark path), with the reason

| Routine | Why |
|---|---|
| `PackPanelsToSegments` mirror branch (`bMirror`) | ported, but no deck has `ShearModel = 1`: not exercised by any L0 case |
| `SegmentsToPartWrap(allocPart = .true.)` | not called per step on the benchmark path (Fortran body kept) |
| `LatticeToPoints*`/`VecToLattice*`/`FlattenValues`/`DeflateValues` as standalone Fortran routines | their callers are shimmed; `FVW_VortexTools.f90` not overlaid |
| `DistributeRequestedWind_Panels`, all source-panel routines | S5, out of scope (only the 4b `srcpnl` variant) |
| `Wings_ComputeCirculation`, the Fortran left in `Wings_ComputeCirculationPolarData`/`CirculationFromPolarData` | not done in the time box (Resume); the iteration itself is unit `circulation-solve` |
| `interpolation_array`, `ReadAndInterpGamma`, `Output_Gamma` | init-only (S6) or no caller |

### Equivalence (S2, S3)

Class **B** for every output in both modes and both precisions. S3: one TU for both modes (copies, plus the few operations of `LatticeToSegments` (`Gamma` differences, `(a+b)/2`) and `SegmentsToPart` (`sqrt`, divisions) in the pin's order); S2: plain C++, serial. Both under the default `-ffp-contract=off` of `ofk_kernels`. No handle, no state between calls (A6, A7 by construction).

**SP quirk** (`tests/olaf-rest/sp_quirk.sh`, verdicts `opt/build/u17-sp-quirk.verdicts`): in single precision the pin's `Wings_Panelling` stores `P_ref = Position + TranslationDisp` (R8Ki sum) as ReKi, but gfortran 12.3 `-O3` uses the **unrounded** sum in the next statement for components 1-2 and the rounded one for component 3 (20000 random samples: 0 mismatches each way as stated). An emulation of that lane pattern did not reproduce the real routine (`bar` still differed), so in SP the C++ `Wings_Panelling` declines silently and the shim runs the pin's body. In DP `P_ref` is exact (R8Ki = ReKi) and the C++ runs.

### Gate results (2026-12-21, login node only)

Build trees: `opt/build/u17-omp` (DP, `aerodyn_driver` + `openfast`), `opt/build/u17-sp` (SP, `aerodyn_driver`), `opt/build/u17-off` (A5). Pin tree for the smoke: `opt/build/main1-pin`.

| Gate | Result | Evidence |
|---|---|---|
| L0 S3, DP strict, C++ vs `OFK_FVWP=fortran` in one binary | **PASS 26/26** (22 driver + 4 glue cases): every output file byte-identical, stdout identical (no refusal message), ref/ref 0 diff | `opt/build/u17-s3-final-dp.verdicts`, `u17-s3-final-dp/l0_fvwg.log`; `OFK_L0_REF=OFK_FVWP=fortran tests/olaf-rest/l0_fvwg.sh $B/u17-omp <work>` |
| L0 S2, DP strict, C++ vs `OFK_FVWH=fortran` | **PASS 26/26** | `opt/build/u17-s2-final-dp.verdicts` |
| L0 S3, SP | **PASS 22/22** | `opt/build/u17-s3-final2-sp.verdicts` |
| L0 S2, SP | **PASS 22/22** (`Wings_Panelling` runs the pin's body in SP: SP quirk above; the first SP run with the C++ `Wings_Panelling` failed 17/22, `u17-s2-final-sp.verdicts`) | `opt/build/u17-s2-final2-sp.verdicts` |
| L0 S3, DP **fast** (`OFK_L0_MODE=fast`) | **PASS 22/22** (driver cases; `[ofk] OFK_MODE=fast` in the logs): every file byte-identical, so the worst difference is **0** | `opt/build/u17-s3-fast-dp.verdicts` |
| Coverage | all 15 C++ entries called (trace build, reverted) | `opt/build/u17-s23-trace.txt` |
| Smoke vs `main1-pin`, strict | **PASS 5/5**: `ad_EllipticalWingInf_OLAF`, `ad_BAR_OLAF` (VTK 19/19), `ad_B1n2_OLAF` (VTK 61/61), `ad_Kite_OLAF`, glue `EllipticalWing_OLAF`: `.out` byte-identical from line 8 | `opt/build/u17-s23-smoke.verdicts`; `tests/olaf-rest/smoke.sh $B/main1-pin/modules/aerodyn/aerodyn_driver $B/u17-omp/modules/aerodyn/aerodyn_driver <work> ad_EllipticalWingInf_OLAF ad_BAR_OLAF ad_B1n2_OLAF ad_Kite_OLAF glue:EllipticalWing_OLAF` |
| A1 | **PASS**: all 1063 `_MOD_` symbols of `u15-off`'s `libaerodynlib.a` are in `u17-omp`'s; S2/S3 add none (C entry points only) | `nm` comparison, this session |
| A2 | **PASS**: `FVW_Subs.f90` (509 lines under `#ifdef`) and `FVW_Wings.f90` (124) preprocessed without `OPENFAST_KOKKOS` are the pin's | `tests/circulation-solve/a2.sh` |
| A5 | **PASS**: `tests/overlay/a5.sh main1-pin u17-off`: 76/76 `.mod` identical; `FVW_Wings.f90.o` identical; `FVW_Subs.f90.o` differs only in 71 `movl $imm,…(%rsp)` source-line immediates (as recorded by wake-convection) | `opt/build/u17-s23-a5.log` |
| A6 | **PASS** (grep): no non-const `static`, no `thread_local` in `fvw_pack.cpp`, `fvw_host.cpp` | grep |
| Mutation check | **deferred: cluster jobs skipped by user** (no S2/S3 mutations written yet) | would run as S1's: `sbatch -p med -c 16 -J ofk-olaf-rest-mut --wrap "python3 tests/olaf-rest/mutate.py …"` after adding S2/S3 mutations |
| R6/R8, P2/P4 | **deferred: cluster jobs skipped by user** | `sbatch -J ofk-olaf-rest-build-omp tests/olaf-rest/build.sbatch omp $B/u17-omp`, then `ctest -R OLAF` and `l0_fvwg.sh` with `OFK_NP=12` |

### Bitwise claims (S2, S3)

**A. Equality with the Fortran** (host CPU of the login node, `OFK_MODE=strict`): on the 26 L0 cases in DP and the 22 driver cases in SP, every output file and the filtered stdout with the C++ S3 (resp. S2) equal those with the pin's bodies in the same binary; on the 5 smoke decks the overlay binary equals the plain pin binary `main1-pin` (DP). S3 also in fast mode on the 22 driver cases (worst difference 0: the S3 kernels are mode-independent; the other units' fast kernels run on both sides). Not claimed: `Wings_Panelling` in SP (pin body), the mirror branch of `PackPanelsToSegments` (no deck), `allocPart = .true.`, GPU.
**B. Reproducibility**: two runs with the pin's bodies are identical on every case.

## Questions (taken conservatively, for the user)

1. Q1–Q4 of the placement note §8 (S1 leaves `WriteVTKOutputs` to S4; S3 in the Kokkos host space; port S6/S7 although they are mostly thunk calls; keep the pin's process-wide notice flags).
2. Stray symlinks in the shared pin checkout: `deps/openfast/reg_tests/r-test/modules/aerodyn/<case>/<case>` (20 untracked links, created 20:46–20:47 on 2026-12-20, pointing into `wt/ad-setup-linear`) are not from this unit; they make `cp -rL` of those r-test dirs report a cyclic link. Not touched here (another worktree's).
3. S2, SP quirk of `Wings_Panelling`: taken: in SP the C++ declines and the pin's body runs (the pin binary's rounding of `P_ref` is a gfortran code-generation artefact; emulating it lane by lane did not reproduce the real routine). Alternative: accept a documented SP difference instead. The benchmarks run DP.
4. S3, `PackPanelsToSegments` mirror branch (`ShearModel = 1`): ported but no L0 deck reaches it; a modified `ad_BAR_OLAF` with `ShearModel = 1` would cover it.
5. `tests/circulation-solve/a2.sh` now reports several overlay files of other units as differing from the pin without `OPENFAST_KOKKOS` (AeroAcoustics bindings that are not on the pin, `AeroDyn_IO.f90`, `AeroDyn_AllBldNdOuts_IO.f90`, `AirfoilInfo.f90`, `BEMTUncoupled.f90`, `Job2_HostBridge.f90`, …), as merged from `main`; not this unit's files, not investigated.

## Resume

Next steps, in order:
1. Re-evaluation (G7, G8): a small Fortran driver (as `tests/ad-glue/resid_test.f90`) that calls `AD_UpdateStates` twice at the same `t` with OLAF, run with `OFK_FVWG=fortran` and default; or find a glue deck that re-evaluates.
2. Cluster (when allowed): the mutation run and R6/R8 (commands in the table). Expect mutation 1 ("no rollback") to be MISSED until item 1 exists.
3. Rest of S2: `Wings_ComputeCirculation` (`FVW_Wings.f90:241-309`) and the Fortran left around the circulation-solve shim in `Wings_ComputeCirculationPolarData`/`CirculationFromPolarData` (on every benchmark step, O(nSpan)); then S4 (VTK), S5 (source panels), S6 (init), S7 (input file). S2/S3 mutations for `mutate.py`.
4. A modified deck with `ShearModel = 1` for the mirror branch (question 4).

Build trees (login node, `OFK_JOBS=2`): `opt/build/u17-omp` (DP, `aerodyn_driver` + `openfast`), `opt/build/u17-sp` (SP, `aerodyn_driver`), `opt/build/u17-off` (`aerodynlib`, A5): built from this worktree with S2 and S3 (final sources of the S2/S3 commits), safe to reuse for incremental builds of this branch. L0/smoke work dirs `opt/build/u17-s*-*` can be deleted.

## Cost

No ledger rows (brief). Compute: login node only; no Slurm job ran to completion (job 3007721 cancelled while configuring).

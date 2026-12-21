# olaf-rest (the rest of OLAF: glue, setup, I/O, host routines)

Analysis: [notes/olaf-rest-placement.md](../../notes/olaf-rest-placement.md). Every `file:line` is on the pin `12fa3fc`. Branch `ofk/olaf-rest` (from `main` f9b889e), worktree `wt/olaf-rest`.

## Status (2026-12-20)

- **Analysis done**: placement note with the inventory of what is already ported, the cut into sub-units S1–S7 (+ a later kernel unit for the segment treecode and quad panels), the glue audit list G1–G22, the branches only modified decks reach.
- **S1 `fvw-step-glue` ported** (plain C++ on the type views, behind shims in `FVW.f90`): `FVW_UpdateStates`, `FVW_CalcConstrStateResidual`, `CalcOutputForAD`, `FVW_CalcOutput`, `CalculateInputsAndOtherStatesForUA`, `UA_UpdateState_Wrapper`, `UA_SetGammaDyn`. L0 (in-binary A/B) passes bitwise: 26/26 cases in double precision (22 AeroDyn-driver cases incl. 8 modified decks, 4 OpenFAST glue cases) and 22/22 in single precision; the smoke vs the pin tree passes bitwise on 4 decks; A1, A2, A5, A6 pass. See "Gate results".
- **Cluster jobs skipped by the user (2026-12-20)**: no Slurm job was run for this unit (the one submitted build job, 3007721, was cancelled while it configured). Every gate that needs a cluster job is marked *deferred: cluster jobs skipped by user* below, with the command that runs it.
- S2–S7: not started (Resume section).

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

## Questions (taken conservatively, for the user)

1. Q1–Q4 of the placement note §8 (S1 leaves `WriteVTKOutputs` to S4; S3 in the Kokkos host space; port S6/S7 although they are mostly thunk calls; keep the pin's process-wide notice flags).
2. Stray symlinks in the shared pin checkout: `deps/openfast/reg_tests/r-test/modules/aerodyn/<case>/<case>` (20 untracked links, created 20:46–20:47 on 2026-12-20, pointing into `wt/ad-setup-linear`) are not from this unit; they make `cp -rL` of those r-test dirs report a cyclic link. Not touched here (another worktree's).

## Resume

Next steps, in order:
1. Re-evaluation (G7, G8): a small Fortran driver (as `tests/ad-glue/resid_test.f90`) that calls `AD_UpdateStates` twice at the same `t` with OLAF, run with `OFK_FVWG=fortran` and default; or find a glue deck that re-evaluates.
2. Cluster (when allowed): the mutation run and R6/R8 (commands in the table). Expect mutation 1 ("no rollback") to be MISSED until item 1 exists.
3. S2 `fvw-step-host` per the placement note (plain C++; extracted-routine L0 like `tests/wake-convection/extract_fvw.py`, both precisions because of the default-kind literals of `PlaceTipRoot`), then S3-S7.

Build trees (login node, `OFK_JOBS=2`): `opt/build/u17-omp` (DP, `aerodyn_driver` + `openfast`), `opt/build/u17-sp` (SP, `aerodyn_driver`), `opt/build/u17-off` (`aerodynlib`, A5): all built from this worktree at commit 2684e25 (+ test-script and card changes only), safe to reuse for incremental builds of this branch.

## Cost

No ledger rows (brief). Compute: login node only; no Slurm job ran to completion (job 3007721 cancelled while configuring).

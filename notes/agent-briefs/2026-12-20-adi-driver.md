# Brief: unit `adi-driver`, analysis + port of AeroDyn_Inflow, its C binding, then the AeroDyn driver

2026-12-20. Orchestrator → phase agent. Process: `notes/process.md` §1–3; skills `ofk-analyze-unit`, then `ofk-port-unit`.

You are doing **analysis, then port + L0 + shim** for unit **`adi-driver`** of the OpenFAST-kokkos port. **Work only in the worktree `/weka/scratch/jhu/zli426/zzhan381/Transformation/wt/adi-driver`** (branch `ofk/adi-driver`, from `main` f9b889e; `deps/openfast` there is a symlink to the frozen pin: never edit it). The repo's `CLAUDE.md` and both skills apply.

**Goal.** Port, in this order: (1) `AeroDyn_Inflow.f90` (682 lines: the ADI glue between AeroDyn and InflowWind), (2) `AeroDyn_Inflow_C_Binding.f90` (2,932 lines: the C API used by Python and other codes, `libaerodyn_inflow_c_binding.so`), (3) the AeroDyn driver, `AeroDyn_Driver_Subs.f90` (2,307 lines) with `AeroDyn_Driver.f90` (107 lines), all in `deps/openfast/modules/aerodyn/src/`. Done for this phase: a placement note `notes/adi-driver-placement.md` with the routine inventory, the boundary (what stays a Fortran call: NWTC file parsing, ModMesh, InflowWind, AeroDyn's own `AD_*` entry points, registry copy/destroy routines) and the sub-unit order; then as many sub-units as the budget allows ported behind shims with L0, in that order.

**Read first:** `notes/olaf-convection-placement.md` (structure to copy for the note), `tests/ad-glue/` and `notes/types-views.md` (plain C++ glue on generated views: `AeroDyn_Inflow_Views.hpp`, `AeroDyn_Driver_Views.hpp` exist), `tests/wake-convection/unit.md` (latest L0/mutation/smoke example), `notes/criteria.md` A1–A6, `notes/downstream.md` (who uses the C binding), `notes/process.md` §1–3.

**Already decided:** #2 port everything (the goal is porting, not speed: do not profile to decide); #14 other modules (InflowWind) are library calls; #17 Fortran owns registry types, C++ uses generated views, the NWTC framework stays Fortran; glue, setup, drivers and I/O are **plain C++, no Kokkos** (user, 2026-12-13). Class B (bitwise with the pin) is the target.
**Hard constraints:** A3: the shared library's exported C symbols and their signatures are unchanged (`nm -D` of `libaerodyn_inflow_c_binding.so`, pin vs port); the `bind(C)` names stay exported with the same ABI, whether the body is Fortran or C++. A4: the driver's input format, output files (`.out`, `.outb`, VTK), screen messages and exit codes are unchanged. A2: callers unchanged. Python users (`pyOpenFAST`, r-test `py_ad_*`) must run unchanged.

**Scope.**
- May change, in the worktree only: overlay copies `src/modules/aerodyn/src/AeroDyn_Inflow.f90`, `AeroDyn_Inflow_C_Binding.f90`, `AeroDyn_Driver_Subs.f90`, `AeroDyn_Driver.f90` (copy from the pin first; check `src/cmake/ofk_overlay.cmake` picks them up, extend it only if needed), `src/modules/kokkos/src/adi-driver/` (new), your block in `src/modules/kokkos/ofk_kernels.cmake`, `tests/adi-driver/` (new: card, L0, scripts), `notes/adi-driver-placement.md`, `notes/README.md`, `notes/progress.md` rows "C binding, AeroDyn_Inflow" and "Drivers and tests". **You may commit on your branch** `ofk/adi-driver`; never push, never touch `main` or other worktrees.
- Build trees: prefix `u18-*` only. **The login node has 4 cores at load 20+: build full OpenFAST trees in `med` jobs** (`sbatch -p med -c 16`); login node only for small test builds (`-j 2`).
- Jobs: `ofk-adi-driver-<what>`; no GPU jobs. Load `gcc/12.3.0 cmake/3.31.12 openblas/0.3.28` (`bash -lc`); r-test Python at `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest`.
- No ledger rows.

**Decision points.** If the analysis finds a choice the user should make, take the conservative option (keep it Fortran, or keep the pin's behaviour), record it in the card as a question, and continue.

**Gates per ported sub-unit:** ref vs ref per case; L0 strict = pin bitwise, double and single; mutation check on a copy of `src/`; A1, A2, A3 (C binding), A4 (driver), A5, A6; smoke: the AeroDyn driver r-test decks (`ad_BAR_OLAF`, `ad_B1n2_OLAF`, `ad_BAR_SineMotion_UA4_DBEMT3` (BEM), `ad_MultipleHAWT`) and the Python binding cases (`py_ad_5MW_OC4Semi_WSt_WavesWN`, `py_ad_B1n2_OLAF`) strict, byte-identical from line 8 of full-precision text output vs a pin tree. The full system gate runs on merged `main` later.

**Output discipline.** Scripts print one verdict line per gate; read logs with `grep`.

**Budget.** About **300 requests / 40 USD** (API-equivalent). At the cap, write a "Resume" section in `tests/adi-driver/unit.md`, commit, and hand back.

**Hand back** (one final report, after your jobs have finished): the sub-unit cut and what was ported, gate table per sub-unit with evidence and job IDs, bitwise claims, open questions, commits on your branch, build trees safe/unsafe to reuse.

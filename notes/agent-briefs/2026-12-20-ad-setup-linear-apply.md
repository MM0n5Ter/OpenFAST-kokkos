# Brief: unit `ad-setup-linear`, apply the setup/linearization port to the overlay

2026-12-20. Orchestrator → phase agent. Process: `notes/process.md` §3; skill `ofk-port-unit`.

You are doing **apply + L0 + smoke** for unit **`ad-setup-linear`** of the OpenFAST-kokkos port. **Work only in the worktree `/weka/scratch/jhu/zli426/zzhan381/Transformation/wt/ad-setup-linear`** (branch `ofk/ad-setup-linear`, from `main` f9b889e; `deps/openfast` there is a symlink to the frozen pin: never edit it). The repo's `CLAUDE.md` and the `ofk-port-unit` skill apply.

**Goal.** `src/modules/Aero_Dyn_Setup_Linear/` holds a C++ port of AeroDyn's setup, validation, init and linearization (`AeroDynSetup.cpp` 7.5k lines, `HostFrame.*`, `Job2_HostBridge.f90`) and two patches written **against the pin**: `patches/job1-AeroDyn.patch` (5 hunks) and `patches/job4-AeroDyn_IO.patch` (2 hunks). They were never applied: our overlay copies `src/modules/aerodyn/src/AeroDyn.f90` and `AeroDyn_IO.f90` have since gained many shim blocks (units 5, ad-glue, Job 4). Done for this phase: the patches' changes are merged by hand into the overlay copies, the C++ is built into the overlay build (`OPENFAST_KOKKOS=ON`; the `off` build must still give the pin's code, A5), and the result is shown equal to the pin.

**Read first:** `notes/progress.md` (rows "Setup, validation, init" and "Linearization"); `src/modules/Aero_Dyn_Setup_Linear/CMakeLists.txt` and the patch headers (`grep -n '^@@'`); `notes/overlay.md`; `notes/architecture.md` §1–2; `src/cmake/ofk_overlay.cmake`; the unit cards of Job 4 (`tests/aerodyn-*/unit.md`) for routines Job 4 already ported.

**Already decided:** #2 port everything; #17 Fortran owns registry types, the NWTC framework stays Fortran; glue and setup are plain C++ (no Kokkos; user, 2026-12-13); A2 callers unchanged.
**Rule for overlaps, fixed now:** where a routine (or block) is already ported on `main` (a shim block in the overlay file, with an L0 test in `tests/`), **keep `main`'s port** and drop that part of the patch; record each such case in the card. Everything else in the patches is applied. Where a patch hunk and a `main` shim interleave inside one routine, merge so both survive, and say how.

**Scope.**
- May change, in the worktree only: `src/modules/aerodyn/src/AeroDyn.f90`, `AeroDyn_IO.f90`, `src/modules/Aero_Dyn_Setup_Linear/` (move into `src/modules/kokkos/src/ad-setup-linear/` if the overlay build needs it; keep the history readable), `src/cmake/ofk_overlay.cmake` or `src/modules/kokkos/ofk_kernels.cmake` (only what wiring needs), `tests/ad-setup-linear/` (new: card `unit.md`, L0, scripts), `notes/progress.md` rows of this unit. **You may commit on your branch** `ofk/ad-setup-linear`; never push, never touch `main` or other worktrees.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `u16-*` only. **The login node has 4 cores at load 20+: build full OpenFAST trees in `med` jobs** (`sbatch -p med -c 16`), and use the login node only for small test builds (`-j 2`).
- Jobs: `ofk-ad-setup-linear-<what>`; no GPU jobs. Load `gcc/12.3.0 cmake/3.31.12 openblas/0.3.28` (`bash -lc`).
- No ledger rows (the orchestrator writes them).

**Gates for this phase:** A1, A2, A5 (`off` build = pin), A6; L0 or replay checks that the C++ setup produces the same initialized `p`/`m`/`x`/`InitOut` as the pin on the AeroDyn r-test decks (strict, bitwise: use the type views or a field-by-field dump); linearization: `aerodyn_utest` and the r-test linearization cases (`grep -l Linearize` in `deps/openfast/reg_tests/r-test/glue-codes/openfast/*/*.fst`) give the pin's `.lin` output; smoke: `ad_BAR_OLAF`, `ad_BAR_SineMotion_UA4_DBEMT3` (BEM, UA, DBEMT) and one glue case strict, byte-identical from line 8 of full-precision text output vs a pin tree. The full system gate runs on merged `main` later.

**Output discipline.** Scripts print one verdict line per gate; read logs with `grep`.

**Budget.** About **200 requests / 25 USD** (API-equivalent). At the cap, write a "Resume" section in `tests/ad-setup-linear/unit.md`, commit, and hand back.

**Hand back** (one final report, after your jobs have finished): what was applied, what was dropped under the overlap rule (routine by routine), gate table with evidence and job IDs, bitwise claims, open questions, commits on your branch, build trees safe/unsafe to reuse.

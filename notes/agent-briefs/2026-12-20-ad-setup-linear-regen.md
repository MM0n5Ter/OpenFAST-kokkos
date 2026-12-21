# Brief: unit `ad-setup-linear`, second phase: the 14 routines whose C++ predates the pin

2026-12-20. Orchestrator → phase agent. Process: `notes/process.md` §3; skill `ofk-port-unit`.

You are porting the remaining **14 setup/linearization routines** of unit **`ad-setup-linear`**. **Work only in the worktree `/weka/scratch/jhu/zli426/zzhan381/Transformation/wt/ad-setup-linear`**, on branch `ofk/ad-setup-linear`. The branch has been fast-forwarded to `main` 8866011, which already contains phase 1 of this unit plus the merged `adi-driver` and `olaf-rest` S1 work. `deps/openfast` in the worktree is a symlink to the frozen pin: never edit it. `git add` refuses because of that symlink; stage with `git update-index --add`. The repo's `CLAUDE.md` and the `ofk-port-unit` skill apply.

**Background (read first).**
- `tests/ad-setup-linear/unit.md` §1 says why these routines were not applied: the C++ in `src/modules/Aero_Dyn_Setup_Linear/AeroDynSetup.cpp` and the patches translate an older OpenFAST. That version has no general-support-structure (GS) features, reads a 7-column tower table where the pin reads 10, and tests `p%MHK > 0` where the pin tests `/= MHK_None`.
- Also read: §4 of the card (open items), and `tests/ad-setup-linear/merge_patches.py` (how phase 1 applied routines).

**User decision (2026-12-20).** Extend the existing C++ **by hand** so it matches the pin's text of each routine. The original translator is not available.

**The 14 routines**, with the helpers the card lists: `AD_Init`, `Init_MiscVars`, `Init_y`, `Init_u`, `Init_RotInflow`, `SetParameters`, `ValidateInputData`, `ParsePrimaryFileInfo`, `AD_InitVars`, `AD_JacobianPInput`, `AD_JacobianPContState`, `RotJacobianPContState`, `AD_JacobianPConstrState`, `RotJacobianPConstrState`.

**For each routine:**
1. Diff the patch's base text against the pin's routine.
2. Bring the C++ (and its `Job2_HostBridge.f90` bridge entries) up to the pin's version.
3. Add the routine to the overlay copy in phase 1's form: `#ifdef OPENFAST_KOKKOS` → patched routine, `#else` → pin routine.

**Rules:**
- **Overlap rule (unchanged):** where `main` already ports a routine or block that these routines call (for example `AD_CalcWind_GS` from unit 5/S3 `tests/gs-influence`, and Job 4's routines), call the existing entry point. Don't re-translate it.
- **Registry types:** where a routine allocates or copies registry types or meshes, go through Fortran (decision #17).
- **No Kokkos:** this is plain C++ (user direction, 2026-12-13).
- **Also fix open item 4:** rename the bridge's exported C symbols `j2_*` to `ofk_j2_*` (C++ and Fortran) so A3 can pass.

**Scope.**
- **Files you may change, in the worktree only:**
  - `src/modules/aerodyn/src/AeroDyn.f90` and `AeroDyn_IO.f90`;
  - `src/modules/Aero_Dyn_Setup_Linear/`;
  - wiring in `src/cmake/ofk_overlay.cmake` or `ofk_ad_setup_linear.cmake`, only what it needs;
  - `tests/ad-setup-linear/`;
  - this unit's rows in `notes/progress.md`.
- **Commits:** commit on your branch only. Never push, and never touch `main` or another worktree.
- **No cluster jobs** (user, 2026-12-20): no `sbatch`, no `srun`. Build on the login node, `OFK_JOBS=2` (4 cores, often heavily loaded). Build trees go under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/` with prefix `u16-*` only. `u16-omp` and `u16-off` can be rebuilt incrementally. Load `gcc/12.3.0 cmake/3.31.12 openblas/0.3.28`.
- **Gates that need the cluster:** mark them "deferred: cluster jobs skipped by user" in the card, with the command that would run each.
- **Ledger:** write no ledger rows; the orchestrator writes them.

**Gates for this phase:**
- **API:** A1, A2, A3 (after the rename), A5 (`tests/overlay/a5.sh main1-pin u16-off`), A6.
- **Smoke:** `tests/ad-setup-linear/smoke.sh main1-pin u16-omp …` on at least:
  - the 15 phase-1 cases;
  - both GS cases (`ad_5MW_GSPotent`, `ad_AWT_GSShadow`) and glue `5MW_Land_QuadRotor_DLL_WSt_OLAF`. These now run C++ GS paths. If the glue case takes too long on the login node, mark it deferred.
  - Every case must be byte-identical from line 8 at `ES25.16E3`.
- **Linearization:** the 5 linearization cases give the pin's `.lin`, run one at a time because of memory. `Compute_dY`, `Compute_dX` and `AD_JacobianPDiscState` must now appear in the `AD_JOB2_TRACE` union. Report which ones do.
- **Init dump:** `init_dump/` on the same 6 cases. p, x, xd, z, OtherState, InitOut, InitInp and status stay bitwise. u, y and m are no worse than phase 1's slots against `u16-base-omp`.
- **Error paths:** construct at least one invalid deck per new validation branch in `ValidateInputData` (GS, tower table), and compare the error message and exit code with the pin.

**Output discipline.** Scripts print one verdict line per gate; read logs with `grep`.

**Budget.** About **250 requests / 35 USD** (API-equivalent). If you reach the cap first, write a "Resume" section in the card, commit, and hand back. A partial result is fine, as long as every routine you applied passes its gates.

**Hand back** one final report:
- routines ported, and any left unported with the reason;
- the gate table with evidence paths;
- bitwise claims;
- open questions;
- your commits;
- build trees: which are safe to reuse.

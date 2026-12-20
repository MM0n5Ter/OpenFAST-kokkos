# Brief: unit `wake-convection`, port + L0 + shim phase (CPU)

2026-12-20. Orchestrator → phase agent. Process: `notes/process.md` §3; skill `ofk-port-unit`.

You are doing **port + L0 + shim** for unit **`wake-convection`** (OLAF wake time-stepping, package F) of the OpenFAST-kokkos port. Repo: `/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos`. The repo's `CLAUDE.md` and the `ofk-port-unit` skill (`.claude/skills/ofk-port-unit/SKILL.md`) apply.

**Goal.** Port K1–K7 of the card to Kokkos (host execution space) behind the frozen Fortran interfaces, with the L0 oracle tests and the shims in the overlay. Done for this phase: strict = pin bitwise at L0 (double and single precision) on every audit case and seeded random cases; fast = strict (class B, decision D2); every routine shimmed; the overlay `omp` and `off` builds compile and link; mutation check passed. System gates (R6, R8, P2, P4 on `med`) are the next phase; run a smoke `ad_BAR_OLAF` comparison only.

**Read first** (grep and read ranges):
- `tests/wake-convection/unit.md`: contract, classes, audit list C1–C27 with L0 case names, decisions D1–D4;
- `notes/olaf-convection-placement.md` (§0, §3–§6): kernels K1–K7, shapes, fusions, audit details with pin `file:line`;
- `notes/types-views.md` and `tests/ad-glue/`: how a shim hands registry objects to C++ through the generated views (`src/modules/kokkos/src/types/FVW_Views.hpp`), the latest worked example;
- `tests/circulation-solve/` and `src/modules/kokkos/src/circulation-solve/` (host-space Kokkos inside the FVW overlay files, oracle from FVW files); `tests/mhk-loads/` (extracted oracle, mutation harness);
- `notes/process.md` §3, `notes/criteria.md` (R, F), `notes/build-kokkos-fortran.md` §6.

**Already decided** (do not reopen): #2 port everything (porting, not speed, is the goal); #12 no CPU↔GPU bitwise; #14 InflowWind and other modules are library calls; #15 FMA-free default where it decides exactness; #17 Fortran owns registry types, C++ uses generated views. Card D1: the wind-point pack/unpack (K7: NW/FW part of `SetRequestedWindPoints`, `DistributeRequestedWind_NWFW`) is in the unit. D2: class B in **both** modes (no FMA, serial mean order). D3: `Kokkos::DefaultHostExecutionSpace` on unmanaged views of the Fortran arrays; no device copies, no handle. D4: RK4 keeps the pin's `FVW_CopyContState` copies; only its stage arithmetic is ported.
**Ruled out:** device placement and residency (a later unit); changing any registry type or caller (A2); "fixing" pin quirks C19 and C22 (reproduce them).

**Scope.**
- May change: `src/modules/kokkos/src/wake-convection/` (new); your own block appended to `src/modules/kokkos/ofk_kernels.cmake` (branch `codex/job4-cpu` also edits that file: append only); shim blocks in `src/modules/aerodyn/src/FVW.f90` and `src/modules/aerodyn/src/FVW_Subs.f90` (overlay copies; keep the existing `ofk_*` blocks of other units intact); `tests/wake-convection/` (new files; update the card's status, gate table and Resume); the skill's lessons (short). Never: `deps/openfast`, other units' kernel or test directories, other build trees.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `u15-*` only. At most `-j 8`. Mutations on a copy of `src/`.
- Jobs: name them `ofk-wake-convection-<what>`; `med` for anything longer than a few minutes. **No GPU jobs in this phase.** Load `gcc/12.3.0 cmake/3.31.12 openblas/0.3.28` in a login shell (`bash -lc`).
- No commits and no ledger rows. The orchestrator does both.

**Gates for this phase:** ref vs ref per case (exactly 0); L0 claim 1, strict and fast vs pin, bitwise, double and single, Kokkos-OpenMP at 1 and 8 threads and Serial; R2 (every branch of §1.3 of the note and every audit item has a case; gcov on the oracle if cheap); R7 at L0 (threads, processes; reject empty dumps); A1, A5 (OFF build matches the pin's `_MOD_` list); A6 grep (no non-const statics); mutation check (one per guard, range, order and sentinel; report caught/total); a smoke run of `ad_BAR_OLAF` with the `u15` overlay tree vs a pin tree, strict, compared from line 8 of full-precision text output.

**Output discipline.** Scripts print one verdict line per gate and write details to log files. Read logs with `grep`, never `cat` a whole log. Reuse the scripts in `tests/circulation-solve/`, `tests/mhk-loads/`, `tests/biotsavart-direct/` before writing new ones.

**Budget.** About **180 requests / 20 USD** (API-equivalent). If you reach it, write the state into the card's "Resume" section and hand back.

**Hand back** (one final report, after your jobs have finished):
1. the kernel cut: what is ported, what stays Fortran and why;
2. a gate table (ID, PASS/FAIL, evidence path or job ID), the mutation count, the worst L0 difference per build;
3. the bitwise claims, split into A (equality with the Fortran: mode, precision, outputs) and B (reproducibility);
4. open issues, phrased as questions for the user or orchestrator;
5. changed files, job IDs, and build trees that are safe or unsafe to reuse.

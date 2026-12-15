# Brief: unit 4b wake-wind, phase 2 (system gates + record)

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §4–§5.

**Goal.** Close unit 4b. Phase 1 (port, L0, A1/A2/A5, mutations 6/6) is committed (`46ebb5d`). Run the system gates the card's "Resume" lists and record them: R6, R7, outputs/VTK bitwise on the r-tests and the glue, P2, and the wind/tower re-measurement. No new porting.

**Read first** (ranges, not whole files):
- `tests/wake-wind/unit.md`: all of it. "Resume" holds the commands and the expected results;
- `notes/process.md` §4–§6; `notes/criteria.md` (R6, R7, P2 definitions);
- `notes/olaf-unit4.md` §2.2 and §3.2 (the projections you re-measure);
- `tests/circulation-solve/unit.md` "Bitwise and reproducibility claims" (the template for the A/B claims) and its `*.sbatch` files (reuse them).

**Already decided.** Decisions #12, #14 (InflowWind is external: no H1), #15. Class B for this unit: every output byte-identical between the default and `OFK_WW=fortran` in one binary, in strict and in fast mode. Limits are not loosened; a failing case is kept as a fixed reproducible case and reported.

**Scope.**
- May change: `tests/wake-wind/` (scripts, card), notes corrections marked "(corrected 2026-12-11)". Source under `src/` only to fix a defect a gate exposes: then stop after the fix and L0 + mutation re-run, and say so in the hand-back.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `ov5-*` only (`ov5-omp` complete it; build `ov5-fomp`, `ov5-cuda-a100`). `u5-mut*` hold mutants: do not use. Do not touch any other tree. **At most `-j 6`** (another agent builds at the same time); chain builds with `|| exit 1`. First re-run L0 on the current source (`l0_ww.sh`, expect 11 PASS): the trees are four weeks old.
- Jobs: names `ofk-wake-wind-<what>`. CPU on `med` (8 cores); GPU correctness on `interactive_gpu` (A100 MIG). Do not queue on `a100`/`h100`. Use one background wait per job group, no polling loops.
- No commits, no ledger rows, never edit `deps/openfast`.

**Gates** (cheapest first, stop at the first failure):
1. L0 on `ov5-omp` (current source).
2. R6: `ctest -R 'aerodyn_utest|OLAF|5MW_MRSemi'` plus `MHK_RM1_Floating_MR`, default and `OFK_WW=fortran`, strict and fast. Identify the `NumCrctn ≥ 1` case and keep it in the set.
3. Outputs/VTK bitwise: every r-test `ad_*OLAF` case and the glue cases, default vs `OFK_WW=fortran`, `cmp` on every file.
4. R7: threads (1/8) and repeated processes give the same bytes.
5. P2 and the re-measurement: `bar-r8` and `bar-perf`, `ov5-fomp` (same node as the baseline) and `ov5-cuda-a100` host time, default vs `OFK_WW=fortran`. Report wind points and tower points per step against §2.2's projection, and the measured per-run gain without H1.

**Output discipline.** Scripts print one verdict line per gate; details go to `opt/build/u5-jobs/`. Read logs with `grep`.

**Budget.** About **80 requests / 8 USD** (API-equivalent). At the cap, write the state into the card's "Resume" and hand back.

**Hand back:**
1. the gate table (ID, PASS/FAIL, evidence path, job ID), written into the card with the status set;
2. the bitwise claims in two parts (A: equality with the Fortran path; B: reproducibility);
3. measured vs projected wind/tower cost, and what remains on the host (input for the AeroDyn per-step unit: `TwrInflArray`, the `AD_CalcOutput` wake slice);
4. open issues as questions; changed files; job IDs; trees safe or unsafe to reuse.

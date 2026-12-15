# Brief: unit 5 / S2 tower-influence, close the CUDA-build host performance gate

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §4–§5.

**Goal.** S2's shim is committed (`bf7909f`) and class B holds. One gate is open: on the `cuda-a100` build's host the default is 1.6–5.7% slower than `OFK_TWR=fortran` on 3 of 4 cases (job 2718615, on an overloaded node), where an earlier run (job 2718271) showed 24–31% gains on the OLAF cases. Find out what is real, fix what is, and close the gate. Also read the pending smoke job.

**Read first:** `tests/tower-influence/unit.md` ("Shim phase", Q6, timing tables, "Resume"); `src/modules/kokkos/src/tower-influence/tower_influence.cpp` (dispatch); `tests/tower-influence/gpu_sys.sbatch`, `cpu_sys.sbatch`, `sys_twr.sh`.

**Do.**
1. Read `opt/build/u8-jobs/ofk-tower-influence-smoke.2718797.log` (SYS and R7 lines after the dispatch change) and fill the card's R7 row. Find why the no-argument `sys_twr.sh` run printed no strike lines, and fix the script.
2. Measure properly on `interactive_gpu`: interleaved repetitions (at least 5), default vs `OFK_TWR=fortran`, the four cases, recording the node load and the allowed CPU list. Test the two hypotheses separately: (a) `OMP_NUM_THREADS` = physical cores (and `OMP_WAIT_POLICY=passive`) against hyperthread count; (b) per-call shim + kernel overhead on tiny calls (`AWT_YFix_WSt` sector averaging: 1 point per call), reproduced on `med` with a build whose Fortran has OpenMP off (`omp` config) at 1 thread.
3. Fix what is real, inside class B: a small-call path (for example no handle lookup, content check or Kokkos dispatch below a point count: straight serial code from the same body), or a dispatch rule that does not open host parallel regions when that loses. Do not change strict/fast arithmetic; do not make the default depend on the node.
4. Re-run: kernel L0 5/5 and its dispatch mutations; `sys_twr.sh` (13 cases + strike) default vs fortran; A2; `gpu_sys.sbatch` and `cpu_sys.sbatch perf`.

**Bar.** On `med` (`omp` config, 1 thread, and `fomp`, 8 threads): default not slower than `OFK_TWR=fortran` on any of the four cases (medians, with the spread stated). On `interactive_gpu`: the same if the node is quiet; if the node is loaded, report medians and spread and say whether the difference is inside the noise. Do not claim PASS on overlapping distributions; say "not distinguishable".

**Scope.** May change: `src/modules/kokkos/src/tower-influence/`, the tower-influence blocks in `src/modules/aerodyn/src/AeroDyn.f90` (you are the only agent editing that file; leave the `OFK_ADW` and `OFK_WW` blocks alone), `tests/tower-influence/`. Trees `ov8-*`, `u8-*` under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`, at most `-j 4`. Jobs `ofk-tower-influence-<what>`, `med` and `interactive_gpu`. Load `openblas/0.3.28`. No commits, no ledger rows, never edit `deps/openfast`.

**Budget.** About **70 requests / 7 USD** (API-equivalent). At the cap, write "Resume" and hand back.

**Hand back:** what was real and what was noise, with the evidence; the fix; the completed gate table; timing tables with medians and spread; changed files; job IDs.

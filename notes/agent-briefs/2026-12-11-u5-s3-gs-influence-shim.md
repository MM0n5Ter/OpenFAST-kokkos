# Brief: unit 5 / S3 gs-influence, shim + system gates

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §3 step 3, §4, §5; skill `ofk-port-unit`.

**Goal.** Wire the gs-influence kernel (kernel + L0 phase committed, `5e00add`) into the `AeroDyn.f90` overlay and run the system gates. S2 `tower-influence` did exactly this one phase ago: follow it.

**Read first** (ranges): `tests/gs-influence/unit.md` (all; "Shim design"); `tests/tower-influence/unit.md` ("Shim phase", "GPU-host gate": serial calls bypass Kokkos and the handle; GPU jobs run threads = physical cores; never edit a script a queued job reads) and its `sys_twr.sh`, `strike.sh`, `cpu_sys.sbatch`, `gpu_sys.sbatch`, `mutate_sys.py`, `hostperf.sbatch`, `hp_summary.py` (reuse); `tests/ad-wind/unit.md`; `notes/criteria.md`.

**Decided.** Shim as designed in the card; `OFK_GS=fortran` runs the pin's body in the same binary; host execution space, serial by default, and serial calls must not start Kokkos or take the handle path (apply S2's GPU-host fix to this kernel first, with L0 and dispatch mutations); device path off. Accepted (orchestrator's call, mirrors S2; record in the card): the clearance quirk reproduced, the verbose print at `:7122` not reproduced, the fatal error on a malformed member, fast mode kept. Do not factor shared helpers into `common/` in this phase.

**Scope.** May change: `src/modules/aerodyn/src/AeroDyn.f90` (only the GS blocks and the interface include; leave the `OFK_ADW`, `OFK_WW`, `OFK_TWR` blocks alone; you are the only agent editing this file), `src/modules/kokkos/src/gs-influence/`, `tests/gs-influence/`, the card, the skill's lessons. Trees `ov9-*`, `u9-*` under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`, at most `-j 12`. Mutations on a copy of `src/`. Jobs `ofk-gs-influence-<what>`, `med` and `interactive_gpu`. Load `openblas/0.3.28`. No commits, no ledger rows, never edit `deps/openfast`.

**Gates** (cheapest first, stop at the first failure):
1. Build; the unit's L0; `l0_ww.sh` (11), `l0_adw.sh` (19), tower L0 (5) and `sys_twr.sh` still pass.
2. Class B at system level: every output file byte-identical, default vs `OFK_GS=fortran` vs all pin paths, strict and fast, 1 and 8 threads (R7), on every r-test with a ground structure (`ad_5MW_GSPotent`, `ad_AWT_GSShadow`, any glue or MHK case with `GSAero`) plus the regression set without one. A constructed GS-strike case: same message, same abort step, identical outputs.
3. A1, A2, A5, A6, single-precision build.
4. R6: `ctest -R 'aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'`, default and fortran, strict and fast. Known failures of the pin itself: `5MW_Land_BD_Linear`, `MHK_RM1_Floating_MR_Linear`; the pass/fail set must be the same in every run.
5. Shim mutations caught (write-back, strike member, accumulate vs overwrite, member packing order).
6. P2/P4 with interleaved repetitions (5), medians and spread: the two GS cases and `5MW_Land_DLL_WTurb`, `omp` at 1 thread and `fomp` at 8 on `med`, and the `cuda-a100` host at threads = physical cores. Default not slower than `OFK_GS=fortran`; say "not distinguishable" for overlapping ranges.

**Budget.** About **120 requests / 13 USD** (API-equivalent). At the cap, write "Resume" into the card and hand back.

**Hand back:** gate table with evidence and job IDs; A/B bitwise claims; timing table; open issues as questions; changed files; trees safe/unsafe. One final report, after your background jobs have finished.

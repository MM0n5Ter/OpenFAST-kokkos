# Brief: unit 5 / S4 bemt-inputs, shim + system gates (K1 orientation, K2 sector averaging)

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §3 step 3, §4, §5; skill `ofk-port-unit`.

**Goal.** Wire the two finished bemt-inputs kernels (K1 mesh orientation, K2 sector averaging; kernel + L0 phase committed, `5e00add`) into the `AeroDyn.f90` overlay and run the system gates. S2 `tower-influence` and S3 `gs-influence` did exactly this (commits `bf7909f`, `14ee986`, `11a3aeb`): follow them.

**Read first** (ranges): `tests/bemt-inputs/unit.md` (all; "Shim design", "Open questions", "Mutation results" #2, "CUDA build / AMD host", "Resume"); `tests/gs-influence/unit.md` ("Shim phase") and its `sys_gs.sh`, `strike_gs.sh`, `cpu_sys.sbatch`, `perf.sbatch`, `mutate_sys.py` (reuse; the tower's `hp_summary.py`); `tests/tower-influence/unit.md` ("GPU-host gate"); `tests/ad-wind/unit.md` (S1's W1–W3 blocks sit in the same routines); `notes/criteria.md`.

**Decided** (orchestrator's calls; record them in the card as such, they still need the user's confirmation).
- Shim as designed in the card. `OFK_BI=fortran` runs the pin's body in the same binary. Host execution space; small calls serial; serial calls must not start Kokkos or take the handle path (S2/S3 rule: apply it to this kernel first if it is not already so, with L0 and dispatch mutations).
- First, before the shim: close **mutation #2** (matmul starting from the first product, sign of zero) with a fixed L0 case that catches it in every run, DP and SP.
- Q1: the AMD-host L0 run **is a gate** for fast mode (`interactive_gpu`, binary already built). If fast is not bitwise there, record the measured bound (declared class R1) and keep strict as the class-B path; do not change the kernel to chase it.
- Q2: SeaState/WaveField sector averaging stays on the pin's per-node path.
- Q3: measure a `parallel_for` for K1 only if the shim's P2 shows a loss or a clear opening; default serial.
- Q4: if a handle remains after the bypass rule, free it from `AD_End` (one overlay line); if none remains, say so.
- Q5: no shared helpers into `common/` in this phase.
- K3 `DiskAvgValues` and K4 `SetInputsForBEMT` are **not** in this phase. Leave them Fortran; keep "Resume" current.

**Scope.** May change: `src/modules/aerodyn/src/AeroDyn.f90` (only new `OFK_BI` blocks and the interface include; leave the `OFK_ADW`, `OFK_WW`, `OFK_TWR`, `OFK_GS` blocks alone; you are the only agent editing this file), `src/modules/kokkos/src/bemt-inputs/`, `tests/bemt-inputs/`, the card, the skill's lessons (short). Another agent works at the same time in `src/modules/kokkos/src/mhk-loads/`, `tests/mhk-loads/`, trees `u11-*`, and appends its own block to `src/modules/kokkos/ofk_kernels.cmake`: touch only your own block there. Trees `ov10-*`, `u10-*` under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`, at most `-j 12`. Mutations on a copy of `src/`. Jobs `ofk-bemt-inputs-<what>`, `med` and `interactive_gpu` (one job per user there: the other agent may hold the slot; queue behind it, do not cancel it). Load `gcc/12.3.0 cmake/3.31.12 openblas/0.3.28` in a login shell (`bash -lc`). Never edit a script a queued or running job reads. No commits, no ledger rows, never edit `deps/openfast`.

**Gates** (cheapest first, stop at the first failure):
1. Build; the unit's L0 (DP, SP) with mutation #2 caught; `l0_ww.sh` (11), `l0_adw.sh` (19), tower L0 (5), `sys_twr.sh` (14), gs L0 (5) and `sys_gs.sh` still pass.
2. Class B at system level in **strict**: every output file byte-identical, default vs `OFK_BI=fortran` vs all pin paths, 1 and 8 threads (R7). Cases: one per orientation routine and per `AeroProjMod`/`BEM_Mod` the r-tests reach, a sector-averaging case (`ad_AWT_*` with `SectAvg`), an MHK case (`ad_MHK_RM1_Fixed`), an OLAF case, a linearization case, and the regression set. Known volatile files: the two `.ModeShapeVTK.chkp`.
3. **Fast** vs strict at system level: state the class per case from measurement (byte-identical, or the worst relative difference per output channel); the r-test tolerance must hold with margin.
4. A1, A2, A5, A6 (a multi-rotor case), single-precision build.
5. R6: `ctest -R 'aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'`, default and fortran, strict and fast. Known failures of the pin itself: `5MW_Land_BD_Linear`, `MHK_RM1_Floating_MR_Linear`; the pass/fail set must be the same in every run.
6. Shim mutations caught at system level (write-back target, blade/node index order, which orientation routine is called, sector-average weights or count, accumulate vs overwrite); say which are only observable at L0.
7. P2/P4 with 5 interleaved repetitions, medians and spread: `ad_AWT_*` sector-averaging case, `5MW_Land_DLL_WTurb`, `ad_MHK_RM1_Fixed`, one OLAF case (`5MW_Land_QuadRotor_DLL_WSt_OLAF`); `omp` at 1 thread and `fomp` at 8 on `med`, and the `cuda-a100` host at threads = physical cores. Default not slower than `OFK_BI=fortran`; say "not distinguishable" for overlapping ranges.

**Budget.** About **130 requests / 14 USD** (API-equivalent). At the cap, write "Resume" into the card and hand back.

**Hand back:** gate table with evidence and job IDs; A/B bitwise claims and the fast-mode class as measured (including AMD); timing table; open issues as questions; changed files; trees safe/unsafe. One final report, after your background jobs have finished.

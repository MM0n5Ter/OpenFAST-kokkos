# Brief: unit 5 / S1 ad-wind, second item: dead wake-wind work in `AD_CalcOutput` and in `u(2)` (OLAF cases)

2026-12-12. Orchestrator → phase agent (Opus). Process: `notes/process.md` §3, §4, §5; skill `ofk-port-unit`.

**Goal.** With OLAF on, AeroDyn evaluates the ambient wind on every wake point in places where, by a reading of the pin that is **not yet proven**, most of those values are never read: (a) `AD_CalcWind(u)` in `AD_CalcOutput` (pin `AeroDyn.f90:2365`) and the copy + tower influence in `SetInputsForFVW(p,u,1,m)` (`:2378`, `:4220`, `:4229`), read only on live grid slices; (b) the near-wake/far-wake part of `u(2)`'s wake wind in `AD_UpdateStates` (`:1977`, `i = 2`), read only on lifting-line and panel slices. First prove or disprove each reading; then, for what is proven, skip the dead evaluations behind the existing `OFK_ADW` switch, class B.

**Read first** (ranges): `tests/ad-wind/unit.md` (all; "Second item" holds the reading with `file:line`, what was not checked, and the W1–W3 pattern to copy: dump of read slices, mutation that poisons the skipped values, `l0_adw.sh`); `tests/wake-wind/unit.md` (4b's slices H1–H3, its grid VTK cases, `OFK_WW`, and how it proved a slice unread); `notes/aerodyn-step-placement.md` §2 (wind share on OLAF cases) and §2.5; `notes/criteria.md`.

**Decided.**
- Pure Fortran, in the overlay, as S1's W1–W3: no C++ kernel. `OFK_ADW=fortran` restores the pin path in the same binary. Class B: every output byte-identical.
- Proof standard per skipped slice, both directions: (1) a **poison** run: fill the values that would be skipped with NaN (or 1e30) instead of skipping them, on every OLAF r-test and 4b's grid/VTK cases; outputs must stay byte-identical (non-volatile files); (2) a control: poisoning a slice that is read must change outputs. Only then implement the skip. Cover what the reading left unchecked: the first call at `t = 0`, `AD_CalcConstrStateResidual` with FVW, `FVW_FinalWrite`, VTK output with and without grids, checkpoint/restart (state the difference in unread misc bytes, as S1 did), linearization (state why unreachable, with `file:line`).
- A slice that any test shows read stays evaluated. If neither (a) nor (b) survives, record the disproof in the card and hand back without overlay changes: that is a valid result.
- Known behaviour difference to record, as in S1: skipped evaluations cannot raise their own errors or warnings.

**Scope.** May change: `src/modules/aerodyn/src/AeroDyn.f90` (only `OFK_ADW` blocks, new or extended; leave `OFK_WW`, `OFK_TWR`, `OFK_GS`, `OFK_BI`, `OFK_MHK`, `OFK_RO` blocks alone; you are the only agent running), `tests/ad-wind/`, the card, the skill's lessons (short). If the skip needs a change in another overlay file (`FVW*.f90`), stop and ask in the hand-back instead. Trees `ov13-*` under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`, at most `-j 12`. Mutations and poison builds on a copy of `src/`. Jobs `ofk-ad-wind-<what>`, `med` and `interactive_gpu`. Load `gcc/12.3.0 cmake/3.31.12 openblas/0.3.28` in a login shell (`bash -lc`). Never edit a script a queued or running job reads. No commits, no ledger rows, never edit `deps/openfast`.

**Gates** (cheapest first, stop at the first failure):
1. Poison and control runs (above) on the login node for one small OLAF case, then by job for all OLAF r-tests and 4b's cases.
2. Build; `l0_adw.sh` (19) extended with the new slices; sibling checks: `l0_ww.sh` (11), tower `sys_twr.sh` (14), `sys_gs.sh` (7), `sys_bi.sh`, `sys_mhk_ro.sh` (12).
3. Class B on the R6 output files, default vs `OFK_ADW=fortran` vs all pin paths, strict and fast, 1 and 8 threads; A1, A2, A5; R6 `ctest -R 'aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'`, same pass/fail set in every run (pin's own failures: `5MW_Land_BD_Linear`, `MHK_RM1_Floating_MR_Linear`).
4. Mutations: each new skip widened by one slice or one point must be caught.
5. P2, 5 interleaved repetitions, medians and spread, plus wind points evaluated per step before and after (count them): `5MW_Land_QuadRotor_DLL_WSt_OLAF`, the BAR OLAF cases 4b timed (`bar-r8-tree`, `bar-perf-tree`), `EllipticalWing_OLAF`, and `5MW_Land_DLL_WTurb` as the no-OLAF control; `fomp` at 8 threads on `med`, `cuda-a100` host at threads = physical cores.

**Budget.** About **140 requests / 16 USD** (API-equivalent), counted honestly, the count kept in the card. If the proof step is not closed by request 60, hand back with what is proven.

**Hand back:** per slice: proven dead / shown read / undecided, with evidence; gate table with job IDs; points per step and timing table; behaviour differences; open issues as questions; changed files; trees safe/unsafe. One final report after your background jobs have finished; if the harness forces an earlier stop, say which jobs are pending.

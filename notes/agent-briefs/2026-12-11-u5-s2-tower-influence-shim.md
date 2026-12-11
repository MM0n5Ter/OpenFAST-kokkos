# Brief: unit 5 / S2 tower-influence, shim + system gates

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §3 step 3, §4, §5; skill `ofk-port-unit`.

**Goal.** Wire the tower-influence kernel (kernel + L0 phase done and committed) into the `AeroDyn.f90` overlay, and run the system gates. Then close two gates left open by S1 `ad-wind`, which the same builds cover.

**Read first** (ranges):
- `tests/tower-influence/unit.md`: all of it, especially "Shim design" and "Resume";
- `tests/ad-wind/unit.md`: gate table, "Where the outputs are not equal", Resume (S1's blocks are in `AD_UpdateStates`; do not disturb them);
- `tests/wake-wind/unit.md`: H3 slices `TwrInflArray` in `SetInputsForFVW`; its `sys.sh`, `cmpdir.py`, `cpu.sbatch`, `gpu_mig.sbatch` and `tests/ad-wind/l0_adw.sh`, `cpu.sbatch` (reuse them);
- `notes/decisions.md` #16; `notes/criteria.md`.

**Decided.**
- Shim as designed in the card: `TwrInfl_ofk`/`TwrInflArray_ofk` copied from `tests/tower-influence/twr_shim_l0.f90`, a short block behind `#ifdef OPENFAST_KOKKOS` and `ofk_twr_enabled()` at the top of `TwrInfl` and `TwrInflArray`; `OFK_TWR=fortran` runs the pin's body in the same binary.
- Host execution space; the device path stays off by default.
- Accepted (orchestrator's call, to be confirmed by the user; record them in the card): the empty-tower-mesh fatal error, the verbose print at `:6498` not reproduced, fast mode kept, the clearance quirk (audit #24) reproduced.

**Scope.**
- May change: `src/modules/aerodyn/src/AeroDyn.f90` (only the tower-influence blocks and the interface include), `src/modules/kokkos/src/tower-influence/` and `tests/tower-influence/` for defects the system gates expose, the two cards, the skill's lessons. Do not change S1's or 4b's blocks.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `ov8-*` (and `u8-*`, yours from the last phase). At most `-j 12` (you are the only agent building). Mutations on a copy of `src/`.
- Jobs: `ofk-tower-influence-<what>` on `med`, GPU on `interactive_gpu`. Load `openblas/0.3.28` in every script. `pandas` is now installed in `opt/venv-rtest`, so the linearization r-tests can run.
- No commits, no ledger rows, never edit `deps/openfast`.

**Gates** (cheapest first, stop at the first failure):
1. Build; the unit's L0 again; 4b's `l0_ww.sh` (11) and S1's `l0_adw.sh` (19) still pass.
2. Class B at system level: every output file byte-identical, default vs `OFK_TWR=fortran`, strict and fast, on the r-tests with a tower (`ad_*` with `TwrPotent`/`TwrShadow`, `5MW_Land*`, `AWT_YFix*`, `UAE_Dnwind*`, MHK, the OLAF cases, sector averaging) at 1 and 8 threads (R7). Tower strike: one case that strikes gives the same message and the same abort step in both paths.
3. A1, A2, A5, A6 (`ad_QuadRotor_OLAF`), single-precision build.
4. R6: `ctest -R 'aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'`, default and fortran, strict and fast. The 7 linearization tests failed before only for missing `pandas`: they must now pass in every run, with `OFK_ADW` and `OFK_TWR` both default and both `fortran`.
5. Shim mutations (write-back order, strike node, accumulate vs overwrite, the slice in `SetInputsForFVW`) are caught.
6. P2/P4: `5MW_Land_DLL_WTurb`, `AWT` sector-averaging case, `bar-r8-tree`, `bar-perf-tree`: default vs `OFK_TWR=fortran`, `fomp` config at 8 threads and the `cuda-a100` host (where the pin's loop is serial). No r-test slower.
7. S1's open P4: 10 interleaved repetitions of `py_ad_MHK_RM1_Fixed`, `py_ad_5MW_OC4Semi_WSt_WavesWN`, `py_ad_B1n2_OLAF`, default vs `OFK_ADW=fortran`; report medians and spread; say PASS or FAIL. Also say in one paragraph why S1's measured MHK gain (4%) is below the analysis estimate (17–26%), from the call counts.

**Output discipline.** Verdict lines; details under `opt/build/u8-jobs/`; `grep` logs.

**Budget.** About **120 requests / 13 USD** (API-equivalent). At the cap, write "Resume" into the card and hand back.

**Hand back:** gate table with evidence and job IDs; A/B bitwise claims; timing table; the S1 P4 verdict and the MHK explanation; open issues as questions; changed files; trees safe/unsafe.

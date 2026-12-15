# Brief: unit 5 / S1 ad-wind, port + L0 phase

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §3–§5; skill `ofk-port-unit`.

**Goal.** Port sub-unit S1 `ad-wind`: remove the wind evaluations in `AD_UpdateStates` that no caller reads, and the per-step allocating copies. Pure Fortran in the `AeroDyn.f90` overlay under `#ifdef OPENFAST_KOKKOS`, class **B** (every output byte-identical to the pin's path), no Kokkos. Same pattern as unit 4b.

**Read first** (ranges):
- `tests/ad-wind/unit.md` (draft card: contract, changes W1–W4, audit list, gates): turn it into the real card;
- `notes/aerodyn-step-placement.md` §3 (D1–D3), §9 (audit), §11 (ownership);
- `tests/wake-wind/unit.md`: 4b's blocks in the same lines of `AD_UpdateStates`, its `OFK_WW` switch, dump hook, `l0_ww.sh`, `sys.sh`, `cmpdir.py`, `mutate.py` (reuse them), and "What remains on the host";
- `notes/decisions.md` #14, #16.

**Decided** (#16, user 2026-12-11):
- do W1, W2, W3. W2 **keeps the i = 1 pass** at `:1996`, so `m%Inflow(1)` stays valid for `AD_CalcConstrStateResidual` and `SetInputsForAA`;
- W4 (packed IfW call) only if you prove IfW is pointwise for every field type; otherwise drop it and say why;
- InflowWind/SeaState are library calls: do not edit or overlay them.

**Second item, only after W1–W3 pass their gates and within budget:** the `AD_CalcOutput` wake slice with OLAF (4b's "(later)" row): wind (`:2365`) and `TwrInflArray` (`:2378`) over all `r_wind` are read only on the grid slice. Also check the phase-2 agent's unverified reading that the NW/FW part of `u(2)`'s wake wind at `:1977` has no reader. Each needs the reader enumeration with `file:line`, a dump or L0 that covers it, and mutations. If either is not provably dead, leave it and report.

**Scope.**
- May change: `src/modules/aerodyn/src/AeroDyn.f90` (overlay; do not disturb 4b's blocks beyond what the merge needs; 4b's L0 must still pass), `FVW_Subs.f90`/`FVW.f90` overlays only for the second item and only by adding; `tests/ad-wind/`; notes corrections marked "(corrected 2026-12-11)". Do **not** touch `TwrInfl*`, `CalculateTowerInfluence`, `getLocalTowerProps`, `SetDisturbedInflow` (`:3358-3400`, `:5981-6556`), `src/modules/kokkos/` or `tests/tower-influence/`: another agent is working on them.
- Runtime A/B switch `OFK_ADW=fortran` restores the pin's path in the same binary (read like `OFK_WW`).
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `ov7-*` and `u7-*` only. At most `-j 6`; chain with `|| exit 1`. Mutations on a copy of `src/`, never in the repo.
- Jobs: `ofk-ad-wind-<what>`, `med`; GPU only `interactive_gpu`. One background wait per job group.
- No commits, no ledger rows, never edit `deps/openfast`.

**Gates.** L0 (every audit item a named case; BEM driver, BEM glue, MHK, multi-rotor, `CompAA`, OLAF; default vs `OFK_ADW=fortran`, all output files `cmp`); 4b's `l0_ww.sh` still 11/11; A1, A2, A5; mutations (every skip predicate flipped is caught); R6 with bitwise `.outb` (`ctest -R 'ad_|5MW_Land|MHK_RM1|AWT_YFix|OLAF'` and `aerodyn_utest`), strict and fast; R7; P2/P4: measured saving on `5MW_Land_DLL_WTurb`, `ad_5MW_GSPotent`, `ad_MHK_RM1_Fixed`, and no r-test slower.

**Output discipline.** Verdict lines; details under `opt/build/u7-jobs/`; `grep` logs; never read the whole of `AeroDyn.f90`.

**Budget.** About **120 requests / 12 USD** (API-equivalent); the second item has its own line of 40 requests / 4 USD inside that. At the cap, write "Resume" into the card and hand back.

**Hand back:** gate table with evidence paths and job IDs; the deadness argument per change (readers enumerated); A/B bitwise claims; measured savings; open issues as questions; changed files; trees safe/unsafe.

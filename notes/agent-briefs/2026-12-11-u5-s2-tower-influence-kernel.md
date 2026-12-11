# Brief: unit 5 / S2 tower-influence, kernel + L0 phase (no shim yet)

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §3 steps 1–2 and 4; skill `ofk-port-unit`.

**Goal.** The first Kokkos sub-unit of the AeroDyn step: tower influence on a set of points (`TwrInfl`, `TwrInflArray`, `CalculateTowerInfluence`, `getLocalTowerProps`, `TwrInfl_NearestLine2Element`, `TwrInfl_NearestPoint`, `CheckTwrInfl`; pin `AeroDyn.f90:5981-6556`). This phase builds the **L0 oracle, the kernel and the flat C interface**, proven against the pin at L0. The Fortran shim in the `AeroDyn.f90` overlay is the **next** phase: another agent is editing that file now, so you must not.

**Read first** (ranges):
- `tests/tower-influence/unit.md` (draft card: contract, classes, placement, audit list): turn it into the real card;
- `notes/aerodyn-step-placement.md` §5–§7, §9;
- `notes/architecture.md` (one body, strict/fast, handles); `.claude/skills/ofk-port-unit/SKILL.md`; `examples/fortran-kokkos/`;
- `src/modules/kokkos/src/circulation-solve/` and `tests/circulation-solve/` as the closest worked example (body/strict/fast files, oracle build, L0 driver, mutation script); `src/modules/kokkos/ofk_kernels.cmake`.

**Decided** (#16, user 2026-12-11):
- the kernel runs in the Kokkos **host** execution space by default, in every build (also CUDA builds, where the Fortran `!$OMP` loop is serial). A device path for wake-scale point sets is written from the same body, off by default behind `OFK_TWR_NMIN`;
- data access: flat pack per call; the tower parameter tables in a per-instance handle with a content check (unit 2's pattern); no module-level state;
- strict = the pin's order and no FMA; class B on host backends, ≤ 1e-12 on CUDA.

**Deliver.**
1. `src/modules/kokkos/src/tower-influence/` (`_body.hpp`, `_strict.cpp`, `_fast.cpp`, C interface header) and its entry in `ofk_kernels.cmake` (this lane owns that file; you are the only agent editing it now).
2. `tests/tower-influence/`: oracle built from the pin's routines renamed `*_ref` (extract them with their minimal types into a standalone Fortran module; do not copy registry types by hand beyond the fields used), an L0 driver through a Fortran `bind(C)` interface module that the later shim will reuse, one fixed case per audit item (names in the card), randomized cases with a logged seed, ref-vs-ref per case first.
3. The **shim design** written in the card: the exact blocks for `TwrInfl` and `TwrInflArray` (pin `:6015-6140`), what is packed, the error and tower-strike paths (fatal in `TwrInfl`, never in `TwrInflArray`, warning printed once), and the `OFK_TWR=fortran` switch. Text only.
4. Mutation check on a copy of `src/`: every guard, order and index mutation is caught by L0.
5. P1 at L0 size: kernel vs the pin's routine with and without `-fopenmp`, at blade-node size (≤ 300 points) and wake size (10⁴–10⁶ points), host threads 1/8; CUDA build compiled on the login node and run once on `interactive_gpu` for the ≤ 1e-12 check.

**Scope.**
- May change: `src/modules/kokkos/src/tower-influence/` (new), `src/modules/kokkos/ofk_kernels.cmake` (one entry), `tests/tower-influence/`, the `ofk-port-unit` skill's lessons (short). Do **not** edit anything under `src/modules/aerodyn/`, `tests/ad-wind/`, `tests/wake-wind/`.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `u8-*` only (standalone test trees; no full OpenFAST build is needed in this phase). At most `-j 6`.
- Jobs: `ofk-tower-influence-<what>`; `med` for timing, `interactive_gpu` for the CUDA check. No `a100`/`h100`.
- No commits, no ledger rows, never edit `deps/openfast`.

**Gates for this phase.** L0 claim 1 (strict = pin, bitwise, every case), fast vs strict within class, R7 at L0 (threads, processes), A6 at L0 (two handles interleaved), A7, P6 at L0 (no per-call allocation after the first call), single-precision build of the test tree, mutations, CUDA ≤ 1e-12.

**Output discipline.** Verdict lines; details under `opt/build/u8-jobs/`; `grep` logs; read `AeroDyn.f90` by range only.

**Budget.** About **140 requests / 15 USD** (API-equivalent). At the cap, write "Resume" into the card and hand back.

**Hand back:** gate table with evidence paths and job IDs; bitwise claims A/B; the timing table with the measured host/device crossover; the shim design; open issues as questions; changed files; trees safe/unsafe.

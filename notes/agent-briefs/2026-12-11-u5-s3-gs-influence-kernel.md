# Brief: unit 5 / S3 gs-influence, card + kernel + L0 phase (no shim yet)

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §1.3, §3 steps 1–2 and 4; skill `ofk-port-unit`.

**Goal.** Ground-structure (GS) influence on the inflow and the GS loads: `CheckGSInfl`, `GSInfl`, `CalculateGSInfluence`, `getLocalGSProps`, `GSInfl_NearestLine2Element`, `GSInfl_NearestPoint` (pin `AeroDyn.f90:6562-7192`) and `ADGS_CalcOutput` (`:5922-5978`), 663 lines. It is the sibling of S2 `tower-influence`, which is done: follow it. This phase writes the unit card, the L0 oracle, the kernel and the flat C interface, proven against the pin at L0, and the shim **design** as text. The shim in `AeroDyn.f90` is the next phase.

**Read first** (ranges): `notes/aerodyn-step-placement.md` §9, §10 (row S3); `tests/tower-influence/unit.md` (card, lessons, "Shim design", the dispatch rule: small calls serial on the host); `src/modules/kokkos/src/tower-influence/` and `tests/tower-influence/` (reuse `extract_oracle.py`, `CMakeLists.txt`, `l0_twr.f90`, `mutate.py` as templates; share code with the tower kernel only where the pin's expressions are identical, and say where they differ); `notes/decisions.md` #16; the skill.

**Decided** (#16): host execution space; flat pack per call; parameter tables in a per-instance handle with a content check; strict = the pin's order, no FMA; class B on host backends, ≤ 1e-12 on CUDA; fast mode kept even if identical; a device path from the same body, off by default.

**Scope.**
- May change: `src/modules/kokkos/src/gs-influence/` (new), your own block in `src/modules/kokkos/ofk_kernels.cmake` (append only; another agent appends its own block at the same time: touch nothing else in that file), `tests/gs-influence/` (new), the skill's lessons (short). Do **not** edit `src/modules/aerodyn/`, `src/modules/kokkos/src/tower-influence/`, `src/modules/kokkos/src/bemt-inputs/`, or other units' tests.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `u9-*` only (standalone test trees). At most `-j 4`. Mutations on a copy of `src/`.
- Jobs: `ofk-gs-influence-<what>`; `med` for timing, `interactive_gpu` for the CUDA check. Load `openblas/0.3.28`.
- No commits, no ledger rows, never edit `deps/openfast`.

**Gates for this phase.** Ref vs ref per case; L0 claim 1 (strict = pin bitwise: one fixed case per audit item, seeded random cases, error paths and messages included), double and single precision; fast vs strict; R7 at L0; A6 and A7 at L0; P6 at L0; A3/A8; mutations; CUDA ≤ 1e-12; timing vs the pin at r-test sizes (`ad_5MW_GSPotent`, `ad_AWT_GSShadow`) with the host dispatch rule measured.

**Budget.** About **110 requests / 11 USD** (API-equivalent). At the cap, write "Resume" into the card and hand back.

**Hand back:** gate table with evidence and job IDs; A/B bitwise claims; timing table; shim design; open issues as questions; changed files; trees safe/unsafe.

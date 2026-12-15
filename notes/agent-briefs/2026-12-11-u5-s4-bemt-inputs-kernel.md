# Brief: unit 5 / S4 bemt-inputs, card + kernel + L0 phase (no shim yet)

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §1.3, §3 steps 1–2 and 4; skill `ofk-port-unit`.

**Goal.** The code that turns AeroDyn's meshes and disturbed inflow into BEMT/FVW/AA inputs: `SetInputs` (pin `AeroDyn.f90:3323-3354`), `SetSectAvgInflow` (`:3404-3542`), `SetInputsForBEMT` (`:3548-3865`), `DiskAvgValues`, `StorePitchAndAzimuth`, `TwistToeCant_FromLocalPolar`, `Calculate_MeshOrientation_{Rel2Hub,NoSweepPitchTwist,LiftingLine}` (`:3867-4141`), `SetInputsForFVW` (`:4144-4247`), `SetInputsForAA` (`:4250-4282`); 892 lines. This phase writes the unit card, the L0 oracle, the kernels and their flat C interface, proven against the pin at L0, and the shim **design** as text. The shim in `AeroDyn.f90` is the next phase.

**Read first** (ranges): `notes/aerodyn-step-placement.md` §2 (orientation 1.4–5.6% of wall, sector averaging 8.3% on AWT), §6–§10 (row S4, audit items, fusion F-A5); `tests/tower-influence/unit.md` and its source and test directories (the worked example of this lane: oracle extraction, handle, dispatch rule, mutation script); `tests/wake-wind/unit.md` (H3 lives in `SetInputsForFVW`) and `tests/ad-wind/unit.md`; `notes/decisions.md` #16; the skill.

**Decided** (#16): host execution space; flat pack per call; per-instance handle with a content check where tables are large; strict = the pin's order, no FMA, class B on host backends. The 3×3 `LAPACK_gemm` products keep calling BLAS on the host in strict mode, so strict stays bitwise with the pin on the same BLAS; fast mode may use an inline fixed-order product (class R1: state the measured bound against strict). `SetInputsForFVW` and `SetInputsForAA` are copies into another module's inputs: port them only if a kernel gains something; otherwise leave them Fortran and say so in the card.

**What to cut the unit into.** Propose the kernels in the card before writing them (for example: mesh orientation per blade; the BEMT input assembly per blade node; the disk averages; the sector-average loop with its tower call batched, F-A5). Start with the two that the profile supports (orientation, sector averaging). If the budget does not cover all of them, finish those two completely rather than all of them partly, and list the rest in "Resume".

**Scope.**
- May change: `src/modules/kokkos/src/bemt-inputs/` (new), your own block in `src/modules/kokkos/ofk_kernels.cmake` (append only; another agent appends its own block at the same time: touch nothing else in that file), `tests/bemt-inputs/` (new), the skill's lessons (short). Do **not** edit `src/modules/aerodyn/`, the other units' kernel directories, or other units' tests.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `u10-*` only (standalone test trees). At most `-j 4`. Mutations on a copy of `src/`.
- Jobs: `ofk-bemt-inputs-<what>`; `med` for timing, `interactive_gpu` for a CUDA build check. Load `openblas/0.3.28`.
- No commits, no ledger rows, never edit `deps/openfast`.

**Gates for this phase.** Ref vs ref per case; L0 claim 1 (strict = pin bitwise: one fixed case per audit item including every `Skew_Mod`, `AeroProjMod`, `BEM_Mod`, sector-averaging and MHK branch the routines take, seeded random cases), double and single precision; fast vs strict within the stated class; R7 at L0; A6/A7/P6 at L0; A3/A8; mutations; timing vs the pin at r-test sizes, with the rule that small calls stay serial on the host.

**Budget.** About **150 requests / 16 USD** (API-equivalent). At the cap, write "Resume" into the card and hand back.

**Hand back:** the kernel cut with what was ported and what was left Fortran and why; gate table with evidence and job IDs; A/B bitwise claims; timing table; shim design; open issues as questions; changed files; trees safe/unsafe.

# Brief: unit 5 / S5 rotor-outputs, card + kernel + L0 phase (no shim yet)

2026-12-12. Orchestrator → phase agent (Opus). Process: `notes/process.md` §1.3, §3 steps 1–2 and 4; skill `ofk-port-unit`.

**Goal.** The output side of the AeroDyn step: `RotCalcOutput` (pin `AeroDyn.f90:2409-2522`), `RotCavtCrit` (`:2617-2669`), `SetOutputsFromBEMT` (`:4285-4360`), `SetOutputsFromFVW` (`:4365-4509`), `TFin_CalcOutput` (`:5749-5855`), `ADTwr_CalcOutput` (`:5859-5919`), `RotCalcNacelleDrag` (`:8401-8476`), and the part of `AD_CalcOutput` (`:2329-2407`) that is this unit's; 711 lines. This phase writes the unit card, the L0 oracle, the kernels and their flat C interface, proven against the pin at L0, and the shim **design** as text. The shim in `AeroDyn.f90` is a later phase.

**Read first** (ranges): `notes/aerodyn-step-placement.md` §2 (< 0.5% of wall everywhere: this port is for residency, not speed), §6–§10 (row S5; audit #7 mixed-kind `matmul`, #9 accumulate vs overwrite and the order overwrite → buoyancy → drag → added mass → tail fin, #10 branches); `tests/mhk-loads/unit.md` and its source and test directories (the latest worked example: oracle extraction, explicit ADD/SET `op` in the interface, the libgfortran `matmul` FMA probe (audit M1): **check every `matmul` in your routines for the same CPU dependence**, NaN-bits rule, mutation script); `tests/gs-influence/unit.md` (serial calls bypass Kokkos and the handle); `tests/wake-wind/unit.md` and `tests/ad-wind/unit.md` (what units 4b and S1 already changed in `AD_CalcOutput`); `notes/decisions.md` #14, #16; the skill.

**Decided** (#14, #16).
- Host execution space; flat pack per call; strict = the pin's order, class B on host backends, double and single precision.
- Library calls of other modules stay Fortran in the shim: BEMT/FVW/AA `CalcOutput`, AFI and UA calls per node (inside `SetOutputsFromFVW` and `TFin_CalcOutput`), ModMesh, `AD_CavtCrit` inputs from BEMT, the output-channel writer. Cut kernels at those calls. `SetOutputsFromFVW` and `TFin_CalcOutput` are per-node library calls with little arithmetic between them: port only the elementwise parts that are worth an entry, and say in the card what stays Fortran and why. `RotCalcOutput` and `AD_CalcOutput` are call sequencing: they stay Fortran; the card records the order contract (audit #9).
- Expected kernels (propose the final cut in the card before writing code): `SetOutputsFromBEMT` (both `BEM_Mod` branches), `ADTwr_CalcOutput`, `RotCalcNacelleDrag`, `RotCavtCrit`, the load assembly loop of `SetOutputsFromFVW`.
- Accumulate vs overwrite is explicit in the interface, as in S6.
- Small calls serial on the host; serial calls do not start Kokkos or use a handle. A `parallel_for`/device variant only as a correctness-checked path (CUDA L0, finite inputs), off by default.

**Scope.**
- May change: `src/modules/kokkos/src/rotor-outputs/` (new), your own block appended to `src/modules/kokkos/ofk_kernels.cmake` (another agent may touch its own block at the same time), `tests/rotor-outputs/` (new), the skill's lessons (short). Do **not** edit `src/modules/aerodyn/` (another agent is editing `AeroDyn.f90` now), other units' kernel directories or tests.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `u12-*` only (standalone test trees). At most `-j 4`. Mutations on a copy of `src/`.
- Jobs: `ofk-rotor-outputs-<what>`; `med` for timing, `interactive_gpu` for the CUDA L0 run (one job per user; another agent also uses it: queue, do not cancel its jobs; use the portable OpenBLAS build there as `tests/mhk-loads/gpu_mig.sbatch` does). Load `gcc/12.3.0 cmake/3.31.12 openblas/0.3.28` in a login shell (`bash -lc`). Never edit a script a queued or running job reads.
- No commits, no ledger rows, never edit `deps/openfast`.

**Gates for this phase.** Ref vs ref per case; L0 claim 1 (strict = pin bitwise: one fixed case per audit item and per branch: `BEM_Mod` 2D and other, `Wake_Mod` 0/1/3 in `RotCavtCrit`, `TwrAero` and tower shadow/potential states in `ADTwr_CalcOutput`, nacelle drag on/off and `MHK` states, mixed kinds in SP, plus seeded random cases at the 5MW, AWT and RM1 sizes), double and single precision; on an Intel node and on the AMD GPU host; fast vs strict within the stated class; R7 at L0; A3/A8; CUDA L0 with the measured bound; mutations (every one that can change a tested output caught on DP and SP, the rest argued equivalent one by one); timing vs the pin at r-test sizes.

**Budget.** About **130 requests / 14 USD** (API-equivalent). At the cap, write "Resume" into the card and hand back.

**Hand back:** the kernel cut with what was ported and what stays Fortran and why; gate table with evidence and job IDs; bitwise claims; timing table; shim design; open issues as questions; changed files; trees safe/unsafe. One final report, after your background jobs have finished.

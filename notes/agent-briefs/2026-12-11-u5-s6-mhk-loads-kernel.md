# Brief: unit 5 / S6 mhk-loads, card + kernel + L0 phase (no shim yet)

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §1.3, §3 steps 1–2 and 4; skill `ofk-port-unit`.

**Goal.** The MHK load routines of AeroDyn: `RotCalcBuoyantLoads` (pin `AeroDyn.f90:2672-3083`) and `RotCalcAddedMassInertiaLoads` (`:3086-3198`); 525 lines. This phase writes the unit card, the L0 oracle, the kernels and their flat C interface, proven against the pin at L0, and the shim **design** as text. The shim in `AeroDyn.f90` is a later phase.

**Read first** (ranges): `notes/aerodyn-step-placement.md` §2 (6.1% of wall on MHK, of which 5.7 points are the ModMesh mapping), §6–§10 (rows S6, audit items #7 mixed-kind `matmul`, #9 accumulate vs overwrite on `y%BladeLoad` and the nacelle load); `tests/gs-influence/unit.md` and its source and test directories (the latest worked example of this lane: oracle extraction with `*_ref` renames, flat pack, serial calls that bypass Kokkos and the handle, mutation script, fixed cases added for guard mutations); `tests/bemt-inputs/unit.md` (the NWTC helper re-implementations and how mixed kinds were handled); `notes/decisions.md` #14, #16; the skill.

**Decided** (#14, #16).
- Host execution space; flat pack per call; strict = the pin's order, no FMA, class B on host backends, double and single precision (audit #7: reproduce the R8 promotion and the store to ReKi exactly).
- The ModMesh calls inside `RotCalcBuoyantLoads` (`Transfer_Point_to_Line2` / `Transfer_Line2_to_Point` and the mesh copies) are another module's library calls: they stay Fortran in the shim. Cut the kernels at those calls: the node loops before and after them (blade, tower, hub, nacelle buoyancy; added mass and inertia per blade node and tower node) are the kernels. State the cut in the card before writing code.
- Accumulate vs overwrite is part of the contract (audit #9): the kernel interface must make it impossible to get wrong silently, and one fixed L0 case per target proves it.
- Small calls serial on the host, and serial calls do not start Kokkos or use a handle. A `parallel_for`/device variant is wanted only as a correctness-checked path (CUDA L0), off by default.

**Scope.**
- May change: `src/modules/kokkos/src/mhk-loads/` (new), your own block in `src/modules/kokkos/ofk_kernels.cmake` (append only; another agent may touch its own block at the same time), `tests/mhk-loads/` (new), the skill's lessons (short). Do **not** edit `src/modules/aerodyn/` (another agent is editing `AeroDyn.f90` now), other units' kernel directories or tests.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: prefix `u11-*` only (standalone test trees). At most `-j 4`. Mutations on a copy of `src/`.
- Jobs: `ofk-mhk-loads-<what>`; `med` for timing, `interactive_gpu` for the CUDA L0 run (one job per user there; another agent also uses it: queue, do not cancel its jobs). Load `gcc/12.3.0 cmake/3.31.12 openblas/0.3.28` in a login shell (`bash -lc`). Never edit a script a queued or running job reads.
- No commits, no ledger rows, never edit `deps/openfast`.

**Gates for this phase.** Ref vs ref per case; L0 claim 1 (strict = pin bitwise: one fixed case per audit item and per branch the routines take: `MHK` 1 and 2, buoyancy on/off per body, blade tip and root end caps, tower top and base, hub and nacelle, added-mass coefficient branches, zero and negative depths, plus seeded random cases at the `MHK_RM1_Fixed` and `MHK_RM1_Floating` sizes), double and single precision; fast vs strict within the stated class (say if fast is arithmetic-identical); R7 at L0; A3/A8; CUDA L0 with the measured bound; mutations (every one that can change a tested output caught, the rest argued equivalent one by one); timing vs the pin at r-test sizes.

**Budget.** About **130 requests / 14 USD** (API-equivalent). At the cap, write "Resume" into the card and hand back.

**Hand back:** the kernel cut with what was ported and what stays Fortran and why; gate table with evidence and job IDs; bitwise claims; timing table; shim design; open issues as questions; changed files; trees safe/unsafe. One final report, after your background jobs have finished.

# Brief: unit 5 aerodyn-step, analysis phase

2026-12-11. Orchestrator → phase agent (Opus). Process: `notes/process.md` §1; skill `ofk-analyze-unit`.

**Goal.** Placement and fusion analysis of AeroDyn's per-step physics in `modules/aerodyn/src/AeroDyn.f90` (pin `12fa3fc`, about 3.9k lines), and a split of it into portable sub-units. Target of the later ports: C++/Kokkos that can run on the GPU, behind the unchanged Fortran interfaces. This phase writes no kernel.

The job as assigned by the user:
- `AD_UpdateStates`, `AD_CalcOutput`, `AD_CalcWind*`;
- `SetInputs*`, `SetSectAvgInflow`, `DiskAvgValues`;
- `TwrInfl*`, `CalculateTowerInfluence`, `GSInfl*`;
- `SetOutputsFromBEMT`/`SetOutputsFromFVW`, `RotCalcOutput`, buoyancy, added mass, tail fin, nacelle drag, mesh orientation.

Not in this job (other owners): `AD_Init` and input-file handling, linearization/Jacobians, output-channel writing (`AeroDyn_IO`), and the callee modules BEMT, UA, DBEMT, AirfoilInfo, FVW, InflowWind, ModMesh (decision #14: library calls; record how the per-step code calls them, do not analyze their insides).

**Read first** (ranges, not whole files; cite `file:line` on the pin):
- `.claude/skills/ofk-analyze-unit/SKILL.md`; `notes/olaf-placement.md` and `notes/olaf-unit4.md` §1 (worked examples of the method and of the profile);
- `notes/architecture.md` (modes, equivalence chain, per-instance handles), `notes/criteria.md` (L*, F*, classes B/R1/R2), `notes/decisions.md` #3, #4, #12, #14;
- `notes/openfast-structure.md`; `tests/wake-wind/unit.md` (what unit 4b already changed in the `AeroDyn.f90` overlay, and the tower loop W5);
- `src/modules/aerodyn/src/AeroDyn.f90` is the overlay copy; analyze the **pin's** file, and list where the overlay's `#ifdef OPENFAST_KOKKOS` blocks sit.

**Deliver.**
1. `notes/aerodyn-step-placement.md`:
   - the routine inventory: every routine in the job with pin line range, lines, callers, calls per step (and per correction, `NumCrctn`), and which registry types/meshes it reads and writes;
   - a **measured** profile (gprof or `scripts/wsamp/`, as in olaf-unit4 §1.1) of the per-step code on at least: one BEM glue case (`5MW_Land_DLL_WSt`), one BEM `ad_*` driver case, one OLAF case (`bar-r8`), and a case that exercises buoyancy/added mass (MHK). Report each routine's share of wall time. Say plainly where a routine is below 1%: the port order follows the measurement;
   - placement per routine (L1–L4) and fusion candidates with legality (F1–F5);
   - the data problem: these routines work on registry derived types and meshes, not flat arrays. Propose how a kernel sees its data (flat pack per call, a persistent handle with content validation as in unit 2, or waiting for the registry retarget), with the cost of each on the measured cases, and one recommendation;
   - the audit list: every trap (order-dependent sums, `!$OMP` regions, optional arguments, aliasing between `u`/`m`/`y`, branches on `Wake_Mod`/`TwrPotent`/`TwrShadow`/`Buoyancy`/MHK, rotor loops, single precision) with an L0 case name each.
2. A **split into sub-units** of about 1k lines or less, each with its frozen contract (signatures from the pin), equivalence class per output, dependencies, and a proposed order by measured gain and risk. Mark the sub-units that can be ported in parallel without touching the same lines.
3. Unit-card drafts `tests/<sub-unit>/unit.md` for the first two sub-units in the order (contract, classes, audit list, gates in scope). Template: `notes/harness.md`.
4. An **ownership section** in the note: this lane owns `AeroDyn.f90` (overlay) and the Kokkos CMake list (`src/modules/kokkos/CMakeLists.txt`, `ofk_kernels.cmake`). Propose the merge protocol for other lanes' changes to them (who edits, in what form changes arrive, what is re-run on merge: A2, A5, L0 of the units touching the file).
5. Decision points for the user, each with a recommendation.

**Scope.**
- May change: `notes/aerodyn-step-placement.md` (new), `tests/<sub-unit>/unit.md` drafts (new), `scripts/` (profiling scripts, so the numbers can be regenerated), `notes/README.md` (one index line). Nothing under `src/`, nothing in `deps/openfast`.
- Build trees under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/`: new trees with prefix `ov6-*` only (e.g. a gprof build of the pin + overlay, as olaf-unit4 §1.1 did). Reuse `openfast-pin*` read-only for baselines. Do not touch `ov5-*` (another agent is using them) or any other tree. **At most `-j 6`**; chain builds with `|| exit 1`.
- Jobs: names `ofk-aerodyn-step-<what>`, `med` only, no GPU jobs.
- No commits, no ledger rows.

**Output discipline.** Scripts print compact tables; read logs with `grep`; never read the whole of `AeroDyn.f90` (7.8k lines): `grep -n` the routine headers, then read ranges.

**Budget.** About **110 requests / 12 USD** (API-equivalent). At the cap, write a "Resume" section into the note and hand back.

**Hand back:**
1. the profile table (routine, calls per step, share of wall per case);
2. the sub-unit split with order, classes and parallelism;
3. the data-access recommendation;
4. decision points as explicit questions with recommendations;
5. changed files, job IDs, build trees and whether they are safe to reuse.

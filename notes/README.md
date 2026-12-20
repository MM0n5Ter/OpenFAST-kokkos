# Notes

These are working notes. Numbers were measured on `deps/openfast` at `12fa3fc` with the scripts in `../scripts/`, unless a line is marked *(v5.0.0)* or *(verify)*.

- [progress.md](progress.md): **progress tracker**: state of every part of the AeroDyn module on its way to C++, who has it, what is being merged now
- [process.md](process.md): **the porting process end to end**: roles (user, orchestrator, phase agents), plan, brief, translate, verify (gate order), record, cost control
- [runs.md](runs.md): **run statistics**: per-unit outcomes, cost in USD (API-equivalent) and time, where the cost goes, compute and queues
- [agent-briefs/](agent-briefs/): every brief given to a phase agent, verbatim, and the template for new ones
- [decisions.md](decisions.md): the story, design decisions and open TODOs
- [landscape.md](landscape.md): related work, including GPU work on OpenFAST/OLAF, and where we fit
- [openfast-structure.md](openfast-structure.md): module sizes, dependency graph, the framework API, inside AeroDyn, and OLAF's entry points down to the hot kernels
- [downstream.md](downstream.md): projects built on OpenFAST, how each one couples to it, and the API surface each one freezes
- [testing.md](testing.md): OpenFAST's existing tests, our test levels L0–L3, and why the tests are not ported first
- [roadmap.md](roadmap.md): the one-month plan (4 people × 4 weeks) and the long-term phases to a Fortran-free repo
- [build-kokkos-fortran.md](build-kokkos-fortran.md): **how to build Kokkos and link it with OpenFAST's Fortran**, and the rules at the Fortran/C++ boundary
- [criteria.md](criteria.md): **the gates as numbered checks**: API (A1–A8), Regression with equivalence classes B/R1/R2/S (R1–R7), Performance (P1–P6), Placement (L1–L4), Fusion legality (F1–F5), effort metrics (E1–E4)
- [architecture.md](architecture.md): **the shape of every ported unit**: code layout (overlay in `src/`, `ofk_kernels`), one source with strict and fast modes, the equivalence chain, per-instance device handles, and the three units that establish it
- [olaf-placement.md](olaf-placement.md): **OLAF, CPU vs GPU per routine**: the step anatomy with calls per step, the host↔device boundary, kernel shapes, the fusion plan (F1–F8) and the porting audit list
- [unsteadyaero-placement.md](unsteadyaero-placement.md): **UnsteadyAero**: model kernel placement, public interfaces, state ownership and independent time-series oracle; execution evidence in `tests/unsteadyaero/unit.md`
- [olaf-unit4.md](olaf-unit4.md): **the host-time profile after units 1–3 and the choice of unit 4**: the circulation solve (F10-B) and the wind-point host work come first; residency is deferred
- [olaf-convection-placement.md](olaf-convection-placement.md): **OLAF wake convection (unit `wake-convection`, package F)**: placement (Kokkos host space now, device only with a later residency unit), fusions F3/F4/C1–C3 (all class B), the 27-item audit list, and the branches no r-test reaches (RK4, frozen wake)
- [aerodyn-step-placement.md](aerodyn-step-placement.md): **unit 5, AeroDyn per-step physics (`AeroDyn.f90`)**: measured profile on BEM glue/driver, MHK and OLAF cases, placement (host space except tower influence on the OLAF wind points), the data-access choice, the audit list, the split into six sub-units with order, and the ownership/merge protocol for `AeroDyn.f90` and the Kokkos CMake list
- [types-views.md](types-views.md): **C++ access to the registry types**: Fortran owns the data, generated views give typed C++ access to the same memory; generator, usage in a shim, rules, test
- [benchmarks.md](benchmarks.md): **the three benchmark applications** for the final presentation (elliptical wing, flow past a cylinder, NREL Phase VI + BAR), what each delivers, metrics, and work packages with resources.
- [harness.md](harness.md): **how to build the test harness for each translated file or library**: L0 oracle tests, regression, API checks and performance runs
- [bemt-dbemt-placement.md](bemt-dbemt-placement.md): initial BEMT/DBEMT call graph, placement and differential-test audit
- [aerodyn-setoutparam-placement.md](aerodyn-setoutparam-placement.md) records the Job 4 channel-selection contract and proposed L0 cases.
- [aerodyn-calc-write-output-placement.md](aerodyn-calc-write-output-placement.md) records the Job 4 ordinary-output interface, state ownership and proposed L0 cases.
- [aerodyn-calc-write-all-bld-nd-output-placement.md](aerodyn-calc-write-all-bld-nd-output-placement.md) records the Job 4 all-blade-node interface and L0 plan.

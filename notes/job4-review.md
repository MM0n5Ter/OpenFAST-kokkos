# Job 4 CPU review · 2026-12-19

The worktree at 7334d62 includes three previously integrated units and twenty additional units under review. The tests use OpenFAST 12fa3fc. The table describes results at each stage. A [separate clean Windows build](../tests/aerodyn-nodal-frame/unit.md#clean-windows-release-integration--2026-12-19) passed the selected local CPU gates with all 23 units together.

[Clean R6](../tests/aerodyn-nodal-frame/clean-r6.csv) passed 17/17 per mode with no reuse. All 25 payloads per mode matched the incremental build. Against the pin, strict matched 25/25 and fast matched 19/25. R7 reproduced all six incremental hash records.

## Earlier regression suites

Each row reports a separate historical comparison. A shared failure means the pin and overlay both failed the same test after verification. The unit cards describe subsequent fixes and retries.

| Unit | Procedure | Both passed | Shared failures | New failures |
|---:|---|---:|---:|---:|
| 1 | [setoutparam](../tests/aerodyn-setoutparam/unit.md) | [199/209](../tests/aerodyn-setoutparam/phase3-results.csv) | 10 | 0 |
| 2 | [calc-write-output](../tests/aerodyn-calc-write-output/unit.md) | [199/209](../tests/aerodyn-calc-write-output/phase3-results.csv) | 10 | 0 |
| 3 | [calc-write-all-bld-nd-output](../tests/aerodyn-calc-write-all-bld-nd-output/unit.md) | [199/209](../tests/aerodyn-calc-write-all-bld-nd-output/phase3-results.csv) | 10 | 0 |

## Local CPU stages

R6 lists cases per mode and includes verified reuse. The strict and fast columns count matching saved output files against the pin. R7 checks repeated outputs within each mode across one, one and four threads. The final column gives the largest paired median of overlay time divided by pin time across the recorded decks. The P4 limit is 1.10. Individual pairs can exceed it.

| Unit | Unit card | R6 per mode | Reused | Strict | Fast | R7 | Largest median |
|---:|---|---:|---:|---:|---:|---|---:|
| 4 | [set-vtk-default-blade-params](../tests/aerodyn-set-vtk-default-blade-params/unit.md) | [17/17](../tests/aerodyn-set-vtk-default-blade-params/cpu-r6.csv) | 0 | 25/25 | 19/25 | [VTK](../tests/aerodyn-set-vtk-default-blade-params/unit.md#r7-with-a-real-default-blade) | [1.0163](../tests/aerodyn-set-vtk-default-blade-params/driver-pairs.csv) |
| 5 | [bld-nd-outs-set-out-param](../tests/aerodyn-bld-nd-outs-set-out-param/unit.md) | [17/17](../tests/aerodyn-bld-nd-outs-set-out-param/cpu-r6.csv) | 0 | 25/25 | 19/25 | [stable](../tests/aerodyn-bld-nd-outs-set-out-param/cpu-r7.csv) | [1.0263](../tests/aerodyn-bld-nd-outs-set-out-param/driver-pairs.csv) |
| 6 | [all-bld-nd-outs-init-out](../tests/aerodyn-all-bld-nd-outs-init-out/unit.md) | [17/17](../tests/aerodyn-all-bld-nd-outs-init-out/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-all-bld-nd-outs-init-out/cpu-r7.csv) | [0.9653](../tests/aerodyn-all-bld-nd-outs-init-out/driver-pairs.csv) |
| 7 | [all-bld-nd-outs-set-parameters](../tests/aerodyn-all-bld-nd-outs-set-parameters/unit.md) | [17/17](../tests/aerodyn-all-bld-nd-outs-set-parameters/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-all-bld-nd-outs-set-parameters/cpu-r7.csv) | [1.0451](../tests/aerodyn-all-bld-nd-outs-set-parameters/driver-pairs.csv) |
| 8 | [set-cant-angle](../tests/aerodyn-set-cant-angle/unit.md) | [17/17](../tests/aerodyn-set-cant-angle/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-set-cant-angle/cpu-r7.csv) | [0.9784](../tests/aerodyn-set-cant-angle/driver-pairs.csv) |
| 9 | [set-vtk-surface](../tests/aerodyn-set-vtk-surface/unit.md) | [17/17](../tests/aerodyn-set-vtk-surface/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-set-vtk-surface/cpu-r7.csv) | [0.9995](../tests/aerodyn-set-vtk-surface/driver-pairs.csv) |
| 10 | [read-blade-inputs](../tests/aerodyn-read-blade-inputs/unit.md) | [17/17](../tests/aerodyn-read-blade-inputs/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-read-blade-inputs/cpu-r7.csv) | [0.9975](../tests/aerodyn-read-blade-inputs/driver-pairs.csv) |
| 11 | [calc-max-radius](../tests/aerodyn-calc-max-radius/unit.md) | [17/17](../tests/aerodyn-calc-max-radius/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-calc-max-radius/cpu-r7.csv) | [1.0045](../tests/aerodyn-calc-max-radius/driver-pairs.csv) |
| 12 | [rotor-scalars](../tests/aerodyn-rotor-scalars/unit.md) | [17/17](../tests/aerodyn-rotor-scalars/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-rotor-scalars/cpu-r7.csv) | [0.9967](../tests/aerodyn-rotor-scalars/driver-pairs.csv) |
| 13 | [bemt-output-radius](../tests/aerodyn-bemt-output-radius/unit.md) | [17/17](../tests/aerodyn-bemt-output-radius/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-bemt-output-radius/cpu-r7.csv) | [1.0162](../tests/aerodyn-bemt-output-radius/driver-pairs.csv) |
| 14 | [rotor-loads](../tests/aerodyn-rotor-loads/unit.md) | [17/17](../tests/aerodyn-rotor-loads/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-rotor-loads/cpu-r7.csv) | [0.9995](../tests/aerodyn-rotor-loads/driver-pairs.csv) |
| 15 | [hub-wind-power](../tests/aerodyn-hub-wind-power/unit.md) | [17/17](../tests/aerodyn-hub-wind-power/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-hub-wind-power/cpu-r7.csv) | [1.0364](../tests/aerodyn-hub-wind-power/driver-pairs.csv) |
| 16 | [buoyancy-loads](../tests/aerodyn-buoyancy-loads/unit.md) | [17/17](../tests/aerodyn-buoyancy-loads/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-buoyancy-loads/cpu-r7.csv) | [1.0145](../tests/aerodyn-buoyancy-loads/driver-pairs.csv) |
| 17 | [node-velocities](../tests/aerodyn-node-velocities/unit.md) | [17/17](../tests/aerodyn-node-velocities/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-node-velocities/cpu-r7.csv) | [1.0048](../tests/aerodyn-node-velocities/driver-pairs.csv) |
| 18 | [induced-velocity](../tests/aerodyn-induced-velocity/unit.md) | [17/17](../tests/aerodyn-induced-velocity/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-induced-velocity/cpu-r7.csv) | [0.9909](../tests/aerodyn-induced-velocity/driver-pairs.csv) |
| 19 | [section-kinematics](../tests/aerodyn-section-kinematics/unit.md) | [17/17](../tests/aerodyn-section-kinematics/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-section-kinematics/cpu-r7.csv) | [1.0155](../tests/aerodyn-section-kinematics/driver-pairs.csv) |
| 20 | [rotor-summary](../tests/aerodyn-rotor-summary/unit.md) | [17/17](../tests/aerodyn-rotor-summary/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-rotor-summary/cpu-r7.csv) | [1.0397](../tests/aerodyn-rotor-summary/helix-pairs.csv) |
| 21 | [output-angles](../tests/aerodyn-output-angles/unit.md) | [17/17](../tests/aerodyn-output-angles/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-output-angles/cpu-r7.csv) | [0.9988](../tests/aerodyn-output-angles/driver-pairs.csv) |
| 22 | [node-clearance](../tests/aerodyn-node-clearance/unit.md) | [17/17](../tests/aerodyn-node-clearance/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-node-clearance/cpu-r7.csv) | [1.0204](../tests/aerodyn-node-clearance/helix-pairs.csv) |
| 23 | [nodal-frame](../tests/aerodyn-nodal-frame/unit.md) | [17/17](../tests/aerodyn-nodal-frame/cpu-r6.csv) | 1 | 25/25 | 19/25 | [stable](../tests/aerodyn-nodal-frame/cpu-r7.csv) | [0.9988](../tests/aerodyn-nodal-frame/driver-pairs.csv) |

## Interpretation and open checks

- R6 pass status and byte equality measure different things. Fast retains six differences from the pin in the selected files at each stage. The [final unit](../tests/aerodyn-nodal-frame/unit.md) matched the preceding stage in both modes. Benchmark 2 uses its own cases and [numeric comparisons](https://github.com/MM0n5Ter/OpenFAST-kokkos/blob/7492c2a63d525ed96ddec38870de9710cd54cde7/benchmarks/cylinder/report/README.md).
- [GNU debug arithmetic](../tests/aerodyn-rotor-loads/unit.md#gnu-debug-arithmetic-check--2026-12-19) matched the Release stream on 408 load cases with -O0 -g -ffrontend-optimize. Plain -O0 still differs when GNU dispatches MATMUL to the runtime.
- [Third-blade output](../tests/aerodyn-nodal-frame/blade3.csv) matched all 612 strict values on Windows. The [trigonometry reference](../tests/aerodyn-nodal-frame/trig-rounding.csv) locates a one-ULP sine difference between the original Windows and Linux builds at the sampled azimuth. Cross-host equality remains open.
- Review the scope of R2 coverage on each card. [Unit 23](../tests/aerodyn-nodal-frame/unit.md#dispatch-guard-and-isolated-p1-2026-12-20) covers the remaining dispatch edge synthetically. Its isolated three-blade median port/pin time ratio is 1.0553. Solver P2, scaled validation, merged-tree verification and CUDA remain open. The [OpenMP tower check](https://github.com/MM0n5Ter/OpenFAST-kokkos/blob/7492c2a63d525ed96ddec38870de9710cd54cde7/benchmarks/cylinder/staged/README.md) ran on CPU.
- Before integration, keep the two new kernel sources with the CMake changes and Fortran interfaces. Review the BEMT threshold correction separately from the output work. Keep the Benchmark 2 decks, solver archives and analysis scripts together. Exclude ignored build trees and preserve the frozen dependency.

Regenerate with `python scripts/job4-review.py`. The table below preserves each timing group and the number of individual pairs above 1.10.

| Unit | Timing file | Case | Pairs | Median | Above 1.10 |
|---:|---|---|---:|---:|---:|
| 4 | [driver-pairs.csv](../tests/aerodyn-set-vtk-default-blade-params/driver-pairs.csv) | elliptic | 20 | 0.9142 | 3 |
| 4 | [driver-pairs.csv](../tests/aerodyn-set-vtk-default-blade-params/driver-pairs.csv) | helix | 20 | 0.9860 | 3 |
| 4 | [driver-pairs.csv](../tests/aerodyn-set-vtk-default-blade-params/driver-pairs.csv) | mhk | 20 | 1.0163 | 4 |
| 5 | [driver-pairs.csv](../tests/aerodyn-bld-nd-outs-set-out-param/driver-pairs.csv) | ad_B1n2_OLAF | 20 | 0.9222 | 0 |
| 5 | [driver-pairs.csv](../tests/aerodyn-bld-nd-outs-set-out-param/driver-pairs.csv) | ad_MultipleHAWT | 20 | 1.0263 | 1 |
| 6 | [driver-pairs.csv](../tests/aerodyn-all-bld-nd-outs-init-out/driver-pairs.csv) | ad_B1n2_OLAF | 20 | 0.9314 | 2 |
| 6 | [driver-pairs.csv](../tests/aerodyn-all-bld-nd-outs-init-out/driver-pairs.csv) | ad_MultipleHAWT | 20 | 0.9653 | 3 |
| 7 | [driver-pairs.csv](../tests/aerodyn-all-bld-nd-outs-set-parameters/driver-pairs.csv) | ad_B1n2_OLAF | 20 | 1.0451 | 6 |
| 7 | [driver-pairs.csv](../tests/aerodyn-all-bld-nd-outs-set-parameters/driver-pairs.csv) | ad_MultipleHAWT | 20 | 0.9855 | 4 |
| 8 | [driver-pairs.csv](../tests/aerodyn-set-cant-angle/driver-pairs.csv) | helix | 20 | 0.9751 | 3 |
| 8 | [driver-pairs.csv](../tests/aerodyn-set-cant-angle/driver-pairs.csv) | multiple | 20 | 0.9784 | 0 |
| 9 | [driver-pairs.csv](../tests/aerodyn-set-vtk-surface/driver-pairs.csv) | mhk | 20 | 0.9995 | 2 |
| 10 | [driver-pairs.csv](../tests/aerodyn-read-blade-inputs/driver-pairs.csv) | helix | 20 | 0.9725 | 1 |
| 10 | [driver-pairs.csv](../tests/aerodyn-read-blade-inputs/driver-pairs.csv) | multiple | 20 | 0.9975 | 0 |
| 11 | [driver-pairs.csv](../tests/aerodyn-calc-max-radius/driver-pairs.csv) | helix | 20 | 0.9819 | 4 |
| 11 | [driver-pairs.csv](../tests/aerodyn-calc-max-radius/driver-pairs.csv) | multiple | 20 | 1.0045 | 6 |
| 12 | [driver-pairs.csv](../tests/aerodyn-rotor-scalars/driver-pairs.csv) | helix | 20 | 0.9967 | 1 |
| 12 | [driver-pairs.csv](../tests/aerodyn-rotor-scalars/driver-pairs.csv) | multiple | 20 | 0.9919 | 0 |
| 13 | [driver-pairs.csv](../tests/aerodyn-bemt-output-radius/driver-pairs.csv) | mhk | 20 | 1.0162 | 1 |
| 14 | [driver-pairs.csv](../tests/aerodyn-rotor-loads/driver-pairs.csv) | helix | 20 | 0.9843 | 0 |
| 14 | [driver-pairs.csv](../tests/aerodyn-rotor-loads/driver-pairs.csv) | multiple | 20 | 0.9995 | 1 |
| 15 | [driver-pairs.csv](../tests/aerodyn-hub-wind-power/driver-pairs.csv) | helix | 20 | 0.9593 | 2 |
| 15 | [driver-pairs.csv](../tests/aerodyn-hub-wind-power/driver-pairs.csv) | multiple | 20 | 1.0364 | 8 |
| 16 | [driver-pairs.csv](../tests/aerodyn-buoyancy-loads/driver-pairs.csv) | mhk | 20 | 1.0145 | 3 |
| 17 | [driver-pairs.csv](../tests/aerodyn-node-velocities/driver-pairs.csv) | mhk | 20 | 1.0048 | 0 |
| 18 | [driver-pairs.csv](../tests/aerodyn-induced-velocity/driver-pairs.csv) | mhk | 20 | 0.9909 | 2 |
| 19 | [driver-pairs.csv](../tests/aerodyn-section-kinematics/driver-pairs.csv) | mhk | 20 | 1.0155 | 2 |
| 19 | [helix-pairs.csv](../tests/aerodyn-section-kinematics/helix-pairs.csv) | helix | 20 | 0.9562 | 3 |
| 20 | [driver-pairs.csv](../tests/aerodyn-rotor-summary/driver-pairs.csv) | mhk | 20 | 0.9826 | 1 |
| 20 | [helix-pairs.csv](../tests/aerodyn-rotor-summary/helix-pairs.csv) | helix | 20 | 1.0397 | 6 |
| 21 | [driver-pairs.csv](../tests/aerodyn-output-angles/driver-pairs.csv) | mhk | 20 | 0.9988 | 2 |
| 21 | [helix-pairs.csv](../tests/aerodyn-output-angles/helix-pairs.csv) | helix | 20 | 0.9966 | 3 |
| 22 | [driver-pairs.csv](../tests/aerodyn-node-clearance/driver-pairs.csv) | mhk | 20 | 1.0135 | 1 |
| 22 | [helix-pairs.csv](../tests/aerodyn-node-clearance/helix-pairs.csv) | helix | 20 | 1.0204 | 5 |
| 23 | [driver-pairs.csv](../tests/aerodyn-nodal-frame/driver-pairs.csv) | mhk | 20 | 0.9988 | 4 |
| 23 | [helix-pairs.csv](../tests/aerodyn-nodal-frame/helix-pairs.csv) | helix | 20 | 0.9406 | 5 |

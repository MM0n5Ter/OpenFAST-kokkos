# Selected blade section velocities and angles • Job 4 unit 19

[Placement](../../notes/aerodyn-section-kinematics-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90 lines 467–475 and 554–562.
The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
retains the [Calc_WriteOutput API](../aerodyn-calc-write-output/unit.md),
blade and node selection, BEMT sample, FVW wing lookup, induction
factor reporting and scatter. The [C++ function](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
returns BNVIndx, BNVIndy, BNAlpha, BNTheta and BNPhi in that order.
Global induced velocity remains separate.

BEMT applies positive modulo to phi minus theta before subtracting
one turn when the result exceeds pi. Exact multiples give positive
zero. FVW consumes its own alpha without wrapping. Both paths use
the active NWTC constants and ReKi arithmetic. Class B for finite
physical inputs in the tested GNU Release configurations.

## Direct CPU checks, 2026-12-18

The [generator](run_kinematics.py) uses the [full fixture](../aerodyn-calc-write-output/l0_calc_write_output.f90)
and [comparison harness](../aerodyn-rotor-loads/run_loads.py).
All 406 cases (408 paired calls) compare AllOuts, Vind_i, diagnostics,
meshes, maps and input guards. The [nine streams](results.csv) save
the five channels for nine slots on blade one, including inactive
sentinels. ON and OFF matched the pin bitwise within serial R4,
serial R8 and OpenMP R8. The six ON/OFF objects retained unit 18's
19 module symbols and .mod bytes. OFF preprocessing preserved unit
18's statements and both selected regions matched the pin.

| Probe | Contract |
|---|---|
| K01 | Check both signs of pi and their immediate neighbors, both full turns and negative zero. A private R8 build using >= pi failed on the first call at comparison element 682 with -180 instead of +180. |
| K02 | Zero blades and no selected nodes. |
| K03 | Five blades with three calls and remap changes. |
| K04 | Second BEMT sample in 3D with zero selected blade stations. |
| K05 | Second rotor, reverse FVW wing mapping and independent alpha beyond a half turn. |
| K06 | Vary samples, wake mode, slot count, signed local speeds and induction. |

[Coverage](coverage.csv) uses R8 Fortran -O3 and separately -O0
-ffrontend-optimize with C++ -O0 and gcov. Both matched the Release
stream. Each run used the new function for 2813 non-FVW and 1375 FVW
sections. In the two selected regions ON covered 10/10 Fortran lines
and 16/16 edges, and 14/14 C++ lines and 8/8 edges. The pin reached
14/14 lines with no reported edges in these regions. This excludes
the separately compiled NWTC library. Plain -O0 equivalence remains
open following [unit 14](../aerodyn-rotor-loads/unit.md).

## MHK and HelicalWake capture

The [driver probe](capture_kinematics.py) records the path, blade,
station, local inputs, NWTC constants and five reported channels.
Each configuration has three evaluations per deck with nine stations
on two MHK blades and three HelicalWake blades. The [audit](audit.py)
checks exact station order, archived HelicalWake output rows, MHK
binary payload and 17 VTK files per MHK launch, using the instrumented
pin, instrumented ON and production ON.

All [405 records](r5.csv) matched bitwise. [Linux replay](replay.cpp)
reproduced all 2025 components under ASan and UBSan with leak checks
disabled and intact output guards. Incremental links retained the
22 OpenFAST and 12 ADI exports and ordinals.

## Reproduction

PRIMARY is the original checkout. Use new ROOT and OUT directories.
Save unit 18's AeroDyn_IO.f90 as ROOT/before.f90. Keep build-vtk-port
and build-vtk-r5 under PRIMARY and the previous build-blade-inputs,
build-tower, build-cant and build-induced-velocity checkpoints in this worktree.
The local Windows launcher was build-section-kinematics/gates.py.
From this test directory use Windows GNU tools and one OpenBLAS
thread. For CONFIG r4, r8 and omp use one, one and four OpenMP
threads respectively.

```sh
python -B run_kinematics.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_kinematics.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_kinematics.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_kinematics.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run control, inlinecov and releasecov for r8 only. Then run these
once, with timing separate from regression.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --kinematics
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --kinematics
python -B time_kinematics.py "$PRIMARY" "$ROOT"
python -B time_helix.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --kinematics
```

Use Linux GNU tools to check the saved evidence.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --kinematics
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

## Performance

[P4](driver-pairs.csv) used strict OpenMP R8 with affinity 0xf,
four OpenMP threads and one BLAS thread. All 42 MHK launches matched
the archived pin payload and 17 VTK files. After one warm-up pair,
20 alternating pairs gave median ON/pin 1.0155. Two pairs exceeded
1.10. P4 passed by paired median. Separate medians were 4033.64 ms
for pin and 4133.07 ms for ON. These measurements cover MHK driver
startup, computation and file I/O. Copy timing-helix/pairs.csv to OUT/helix-pairs.csv after checking the recorded ratios.

[HelicalWake P4](helix-pairs.csv) used the same settings and
alternating order in a separate [run](time_helix.py) after regression.
All 42 launches matched the saved output rows. Median ON/pin was
0.9562 with three pairs above 1.10. Separate medians were 152.75 ms
for pin and 144.42 ms for ON. Both decks passed by paired median.

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 fresh cases per mode and reused the
unchanged aerodyn_utest after checking for the output routine and
R8 binding. All 25 payloads per mode matched unit 18. Against
12fa3fc strict matched 25/25 and fast retained six prior differences.

[R7](cpu-r7.csv) reproduced the 146880-byte stream in six processes
(one, one and four threads per mode). B1n2 binary and high precision
text were stable within each mode. Across modes the text had 352
numeric differences, peak absolute delta 2.274e-13. Clean CMake,
isolated P1, solver P2, scaled validation and CUDA remain open.

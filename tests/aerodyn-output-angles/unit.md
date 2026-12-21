# Rotor and blade output angles • Job 4 unit 21

[Placement](../../notes/aerodyn-output-angles-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90 lines 273, 416, 455, 512 and 592.
The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
retains the [Calc_WriteOutput API](../aerodyn-calc-write-output/unit.md),
the selected sample, FVW skew calculation, blade cap, node order and
channel scatter. It gathers up to three BEMT azimuths, one skew,
optional tail angle and up to 27 selected curvature angles. The
[C++ function](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
converts the active prefix in place once per evaluation. Only the
leading azimuths use positive modulo after conversion in ReKi.
FVW leaves BAzimuth untouched. Empty BEMT rotors retain zero skew.
Class B for finite physical inputs in the tested GNU Release builds.

## Direct CPU checks, 2026-12-18

The [generator](run_angles.py) uses the [full fixture](../aerodyn-calc-write-output/l0_calc_write_output.f90)
and [comparison harness](../aerodyn-rotor-loads/run_loads.py).
The 406 cases give 408 paired calls per build. Comparisons include
AllOuts, Vind_i, diagnostics, meshes, maps and input guards. The
[nine streams](results.csv) save all 32 angle slots per call, including
inactive sentinels. ON and OFF matched the pin bitwise within serial
R4, serial R8 and OpenMP R8. The six ON/OFF builds retained unit 20's
19 module symbols and .mod bytes. OFF preprocessing preserved unit
20's statements and the five selected assignments matched the pin.

| Probe | Contract |
|---|---|
| A01 | All 32 slots active. Quarter and half turns give 270, 90 and 180 degrees. Reversing the negative correction in a private R8 build produced -450 at AllOuts comparison element 164 on call 1. |
| A02–05 | Empty rotor, five blades over three calls, second BEMT sample without selected nodes and second FVW rotor. |
| A06–08 | Negative zero, both signs of a full turn and their nearest neighbors. Exact multiples give positive zero. |
| A09 | Multiple turns and a small negative input. Adding 360 to the negative remainder rounds to exactly 360 for minus ReKi epsilon on blade three. Preserve that pin behavior. |
| A10–406 | Empty FVW rotor, optional tail, signed skew, non-monotonic station selection, both samples and all wake paths. |

[Coverage](coverage.csv) uses R8 Fortran -O3 and separately -O0
-ffrontend-optimize with C++ -O0 and gcov. Both matched the Release
stream. The five pin assignments were reached. ON hit all 24 or 25
reported Fortran lines, depending on optimization, and 18/18 edges
in the gather and selected writes. C++ hit 8/8 lines and 8/8 edges.
The 408 calls included 4132 curvature values and 204 tail angles.
Plain -O0 equivalence remains open following
[unit 14](../aerodyn-rotor-loads/unit.md).

## MHK and HelicalWake capture

The [driver probe](capture_angles.py) saves active inputs, counts,
R2D and reported angles. All [18 records](r5.csv) matched the pin
bitwise for three evaluations per configuration and deck. MHK used
two azimuths, one skew and 18 curvature values. HelicalWake used one
skew and 27 curvature values. Neither deck enabled tail aerodynamics.
The [audit](audit.py) compares the archived HelicalWake rows, MHK
binary payloads and 17 VTK files per MHK launch across instrumented
pin, instrumented ON and production ON.

[Linux replay](replay.cpp) matched 441 values under ASan and UBSan
with leak checks disabled. All guards and inactive slots remained
intact. A synthetic full batch checks positive zero and ensures
unwrapped values retain their sign and magnitude. Incremental links
retained all 22 OpenFAST and 12 ADI exports and ordinals.

## Reproduction

PRIMARY is the original checkout. Use new ROOT and OUT directories.
Save unit 20's AeroDyn_IO.f90 as ROOT/before.f90. Keep build-vtk-port
and build-vtk-r5 under PRIMARY and the previous build-blade-inputs,
build-tower, build-cant and build-rotor-summary checkpoints in this worktree.
The local Windows launcher was build-output-angles/gates.py.
From this test directory use Windows GNU tools and one OpenBLAS
thread. For CONFIG r4, r8 and omp use one, one and four OpenMP
threads respectively.

```sh
python -B run_angles.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_angles.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_angles.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_angles.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run control, inlinecov and releasecov for r8 only. Then run these
once, with timing separate from regression.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --angles
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --angles
python -B ../aerodyn-rotor-summary/time_summary.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --angles
```

Use Linux GNU tools to check the saved evidence.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --angles
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

## Performance

The [runner](../aerodyn-rotor-summary/time_summary.py) used strict
OpenMP R8, affinity 0xf, four OpenMP threads and one BLAS thread.
Each deck used a warm-up pair and 20 alternating pairs. All 84
launches matched the archived driver payloads, including 17 VTK
files per MHK launch.

| Deck | Pin median ms | ON median ms | Median ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| [MHK](driver-pairs.csv) | 4426.18 | 4468.66 | 0.9988 | 2 |
| [HelicalWake](helix-pairs.csv) | 130.68 | 130.48 | 0.9966 | 3 |

Both decks passed P4 by paired median. Timing includes process
startup and file I/O.

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 fresh cases per mode and reused the
unchanged aerodyn_utest after checking for the output procedure
and R8 binding. All 25 payloads per mode matched unit 20. Against
12fa3fc strict matched 25/25 and fast retained six prior differences.

[R7](cpu-r7.csv) reproduced the 104448-byte stream in six processes
(one, one and four threads per mode). B1n2 binary and high precision
text were stable within each mode. Across modes the text had 352
numeric differences, peak absolute delta 2.274e-13. Clean CMake,
isolated P1, solver P2, scaled validation and CUDA remain open.

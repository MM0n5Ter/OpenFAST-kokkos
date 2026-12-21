# Rotor speed, area, power and FVW tip speed ratio • Job 4 unit 20

[Placement](../../notes/aerodyn-rotor-summary-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90 lines 327–328, 377 and 594–598.
The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
retains the [Calc_WriteOutput API](../aerodyn-calc-write-output/unit.md),
the two speed and radius sources and the zero-blade defaults.
The [host function](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
runs once after the hub torque is available. ON now writes speed
and area alongside power, before the rotor coefficient calculation.
No intervening operation reads either slot. Area squares radius
before multiplying by pi. Power uses the rounded RtAeroMxh.

The FVW guard still evaluates EqualRealNos in SiKi. Only an active
FVW division computes speed × radius / axial. FVW scatters that
fourth result after skew. BEMT ignores it and keeps its own sample
or zero for an empty rotor. Class B for finite physical inputs in
the tested GNU Release configurations.

## Direct CPU checks, 2026-12-18

The [generator](run_summary.py) uses the [full fixture](../aerodyn-calc-write-output/l0_calc_write_output.f90)
and [comparison harness](../aerodyn-rotor-loads/run_loads.py).
All 406 cases (408 paired calls) check AllOuts, Vind_i, diagnostics,
meshes, maps and input guards. The [nine streams](results.csv) save
speed, area, hub torque, power, tip speed ratio and the three rotor
coefficients. ON and OFF matched the pin bitwise within serial R4,
serial R8 and OpenMP R8. The six ON/OFF builds retained unit 19's
19 module symbols and .mod bytes. Preprocessed OFF statements match
unit 19 and the three selected regions match the pin.

| Probe | Contract |
|---|---|
| S01 | Negative speed. A private R8 build reversing the RPM sign failed at AllOuts comparison element 1464 on call 1. |
| S02–05 | Zero blades, five blades with three calls, second BEMT sample with no blade outputs and second FVW rotor. |
| S06–17 | Both signs of zero, the SiKi neighbor below the tolerance, tolerance itself, the ReKi and SiKi neighbors above, and 0.04. |
| S18 | Empty FVW rotor with negative axial speed. |
| S19–406 | Vary hub rotation, BEMT speed, radius, sample, blade count, axial velocity and load scale. |

The tolerance near zero is 50 times SiKi epsilon. One ReKi step
above tolerance gives nonzero TSR in R4. In R8 the conversion to
SiKi rounds back to tolerance and the result remains zero. One SiKi
step above tolerance gives nonzero TSR in both configurations.

[Coverage](coverage.csv) uses R8 Fortran -O3 and separately -O0
-ffrontend-optimize with C++ -O0 and gcov. Both matched the Release
stream. In the selected regions the pin covered 6/6 lines and 2/2
edges. ON covered 8/8 Fortran lines and 4/4 edges plus 7/7 C++
lines and 2/2 edges. These counts exclude the separately compiled
NWTC library. Plain -O0 equivalence remains open following
[unit 14](../aerodyn-rotor-loads/unit.md).

## MHK and HelicalWake capture

The [driver probe](capture_summary.py) saves the wake and divide
flags, speed, radius, hub torque, axial speed, conversion constants
and four reported channels after wake dispatch. All [18 records](r5.csv)
matched the pin bitwise, including the independently supplied BEMT
TSR. The [audit](audit.py) checks archived HelicalWake rows, MHK
binary payloads and 17 VTK files per MHK launch for instrumented
pin, instrumented ON and production ON.

[Linux replay](replay.cpp) matched 63 computed values with intact
guards under ASan, UBSan and float-divide-by-zero instrumentation,
with leak checks disabled. A separate negative-zero check required
positive zero without invalid or divide-by-zero exceptions. A signed
ratio case verified the active division. Incremental links retained
the 22 OpenFAST and 12 ADI exports and ordinals.

## Reproduction

PRIMARY is the original checkout. Use new ROOT and OUT directories.
Save unit 19's AeroDyn_IO.f90 as ROOT/before.f90. Keep build-vtk-port
and build-vtk-r5 under PRIMARY and the previous build-blade-inputs,
build-tower, build-cant and build-section-kinematics checkpoints in this worktree.
The local Windows launcher was build-rotor-summary/gates.py.
From this test directory use Windows GNU tools and one OpenBLAS
thread. For CONFIG r4, r8 and omp use one, one and four OpenMP
threads respectively.

```sh
python -B run_summary.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_summary.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_summary.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_summary.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run control, inlinecov and releasecov for r8 only. Then run these
once, with timing separate from regression.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --summary
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --summary
python -B time_summary.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --summary
```

Use Linux GNU tools to check the saved evidence.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --summary
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined,float-divide-by-zero -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

## Performance

The [timing runner](time_summary.py) used strict OpenMP R8, affinity
0xf, four OpenMP threads and one BLAS thread. Each deck used one
warm-up pair and 20 alternating pairs. All 84 launches matched the
saved driver payloads, including 17 VTK files per MHK launch.

| Deck | Pin median ms | ON median ms | Median ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| [MHK](driver-pairs.csv) | 3883.32 | 3836.46 | 0.9826 | 1 |
| [HelicalWake](helix-pairs.csv) | 139.18 | 137.06 | 1.0397 | 6 |

Both decks passed P4 by median paired ratio. Separate medians can
give a different ordering, especially on the shorter HelicalWake
deck. Whole-process timing includes startup and file I/O.

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 fresh cases per mode and reused the
unchanged aerodyn_utest after checking for the output procedure
and R8 binding. All 25 payloads per mode matched unit 19. Against
12fa3fc strict matched 25/25 and fast retained six prior differences.

[R7](cpu-r7.csv) reproduced the 26112-byte stream in six processes
(one, one and four threads per mode). B1n2 binary and high precision
text were stable within each mode. Across modes the text had 352
numeric differences, peak absolute delta 2.274e-13. Clean CMake,
isolated P1, solver P2, scaled validation and CUDA remain open.

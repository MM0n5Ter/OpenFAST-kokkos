# Tower and blade node velocities • Job 4 unit 17

[Placement](../../notes/aerodyn-node-velocities-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90 lines 163–170 and 254–271.
The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
retains the [Calc_WriteOutput API](../aerodyn-calc-write-output/unit.md),
station selection, blade cap and channel scatter. The four new
[host bindings](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
accept a column-major double matrix and ReKi vectors. Tower wind
and motion use TowerMotion orientation. Blade wind, disturbed wind
and motion use orientationAnnulus. Each dot product accumulates in
double and rounds once to ReKi. The output columns follow input order.
The reverse BEMT induction transform is unchanged. Class B for finite
physical inputs on the tested GNU Release configurations.

## Direct CPU checks, 2026-12-18

The [generator](run_velocity.py) and [comparison harness](../aerodyn-rotor-loads/run_loads.py)
compare all of AllOuts, diagnostics, transferred meshes, maps and
input guards. The 406 cases include 408 calls per build. Each of
the [nine streams](results.csv) retains 15 representative channels
per call, including inactive sentinels. ON and OFF matched the pin
bitwise for serial R4, serial R8 and OpenMP R8. All six candidate
objects preserved unit 16's 19 module symbols and raw .mod bytes.
The preprocessed OFF statements match unit 16 and both selected
regions match the pin.

| Probe | Contract |
|---|---|
| V01 | Three tower stations and nine stations per blade on two blades. Swapping blade wind and disturbed wind in a private R8 build failed at AllOuts comparison element 222. |
| V02 | Zero blades and no selected nodes. |
| V03 | Five blades and three calls with remap changes exercise the reporting cap. |
| V04 | Vary node counts, wake model, sample and oblique rotations. Use separate annulus and blade motion frames. Retain the independent rotated tower wind check at the first selected station. |

[Coverage](coverage.csv) uses R8 Fortran -O3 and separately -O0
-ffrontend-optimize, each with C++ -O0 and gcov. Both matched
the Release stream. ON reached 14/14 lines and 22/22 edges in
the selected Fortran regions, plus 16/16 lines and 8/8 edges in
the two R8 wrappers and shared transform helpers. The wrappers
handled 615 tower and 4179 blade calls per run.

Pin R2 remains partial at 23/23 lines and 45/60 edges. Each
MATMUL at 166, 169, 258, 263 and 268 has three unhit edges.
Plain -O0 equivalence remains open following the finding in
[unit 14](../aerodyn-rotor-loads/unit.md).

## MHK capture and replay

The [probe](capture_velocity.py) records the selected blade (zero
for tower), station, orientation, input vectors and actual channels
in private builds. Each of three evaluations selects six tower
stations and nine stations per blade for two blades. The [audit](audit.py)
checks their order. All [216 records](r5.csv) matched byte for byte.
For each configuration the instrumented pin, instrumented candidate
and production candidate matched the archived short MHK_RM1 driver
payload and all 17 VTK files.

[Linux replay](replay.cpp) matched all 1782 components under ASan
and UBSan with leak checks disabled. Input bytes and output guards
remained intact. Narrowing the orientation and accumulation to R4
changed 71 of the 594 R4 components. The incremental links kept all
22 OpenFAST and 12 ADI exports and ordinals.
## Reproduction

PRIMARY is the original checkout. Use new ROOT and OUT directories.
Save unit 16's AeroDyn_IO.f90 as ROOT/before.f90. Keep build-vtk-port
and build-vtk-r5 under PRIMARY and the previous build-blade-inputs,
build-tower and build-buoyancy-loads checkpoints in this worktree.
The local Windows launcher was build-node-velocities/gates.py.
From this test directory use Windows GNU tools and one OpenBLAS
thread. For CONFIG r4, r8 and omp use one, one and four OpenMP
threads respectively.

```sh
python -B run_velocity.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_velocity.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_velocity.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_velocity.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run control, inlinecov and releasecov for r8 only. Then run these
once, with timing separate from regression.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --velocity
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --velocity
python -B time_velocity.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --velocity
```

Use Linux GNU tools to check the saved evidence.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --velocity
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

## Performance

The [P4 driver timings](driver-pairs.csv) used strict OpenMP R8,
affinity 0xf, four OpenMP threads and one BLAS thread. Each of
42 short MHK launches matched the pin payload and 17 VTK files.
After a warm-up pair the 20 alternating pairs had median ON/pin
1.0048. All ratios were below 1.10. Separate medians were 3841.48 ms
for pin and 3898.78 ms for ON. P4 passed by paired median. These
are whole driver processes including startup and file I/O.

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 new cases per mode. The unchanged
aerodyn_utest result was reused after checking the executable for
the output routine and both R8 bindings. All 25 payloads per mode
matched unit 16. Against 12fa3fc strict matched 25/25 and fast
matched 19/25. The six existing differences are unchanged.

[R7](cpu-r7.csv) reproduced the 48960-byte reference stream in
six processes (one, one and four threads per mode). B1n2 binary
and high precision text were stable within each mode. Across
modes the text had 352 numeric differences, peak absolute delta
2.274e-13. Clean CMake, isolated P1, solver P2, scaled validation
and CUDA remain open.

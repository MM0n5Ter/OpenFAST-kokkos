# Global induced velocity • Job 4 unit 18

[Placement](../../notes/aerodyn-induced-velocity-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90 lines 440–449.
The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
keeps the [Calc_WriteOutput API](../aerodyn-calc-write-output/unit.md),
wake dispatch, BEMT input sample and three-blade cap. Each nonempty
blade passes its own NNodes and contiguous slices to the
[C++ host function](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp).
It computes (-Vx*a, Vy*a', 0) in ReKi, then multiplies that row
vector by orientationAnnulus in double, with contraction disabled.
The three global components round to ReKi on write to Vind_i. The
local output channels, FVW wing gather and DBEMT remain unchanged.
Class B for finite physical inputs in the tested GNU Release builds.

## Direct CPU checks, 2026-12-18

The [generator](run_induced.py) uses the [full fixture](../aerodyn-calc-write-output/l0_calc_write_output.f90)
and [comparison harness](../aerodyn-rotor-loads/run_loads.py).
It varies the annulus frame, sample, velocities and induction factors
by station and blade. Each build has 406 cases and 408 paired calls.
Comparisons include all Vind_i and AllOuts values, diagnostics, mesh
and map outputs and input guards. The [nine streams](results.csv)
contain 3 × 9 × 3 values per call with sentinel padding for absent
blades. ON and OFF matched the pin bitwise for serial R4, serial R8
and OpenMP R8. The six ON/OFF builds retained unit 17's 19 module
symbols and .mod bytes. OFF preprocessing preserved the previous
overlay statements and the selected loop matched the pin.

| Probe | Contract |
|---|---|
| I01 | Two blades, oblique station frames. A private R8 build using the opposite matrix direction failed at Vind_i element 1 on call 1. |
| I02 | Zero blades skips the loop. |
| I03 | Five blades, three calls. Blades four and five retain sentinel values. |
| I04 | No selected blade channels, second sample, 3D BEMT. All nodes on three blades still update. |
| I05 | Both BEMT models, both samples, FVW and disabled wake, signed velocities and induction factors. |

[Coverage](coverage.csv) uses R8 Fortran -O3 and separately -O0
-ffrontend-optimize with C++ -O0 and gcov. Both matched the Release
stream. Each run called the new binding 616 times. C++ reached 11/11
lines and 6/6 edges. Fortran reached 4/4 lines and 3/4 edges. The
empty blade guard was never false for a populated mesh. Pin reached
4/4 lines and 17/24 edges with frontend optimization, 16/22 at -O3.
All missed pin edges are on MATMUL at line 447. R2 remains partial.
Plain -O0 equivalence remains open following [unit 14](../aerodyn-rotor-loads/unit.md).

## MHK capture and replay

The [driver probe](capture_induced.py) captures both blades at all
three evaluations of the short MHK_RM1 deck. Each [record](r5.csv)
includes the blade number, 32 nodes, 32 annulus matrices, four input
vectors and all 96 global components. The pin and ON traces match
byte for byte. The [audit](audit.py) verified the instrumented pin,
instrumented ON and production ON binary payloads and 17 VTK files
per launch against the archived pin for each configuration.

[Linux replay](replay.cpp) matched 1728 components under ASan and
UBSan with leak checks disabled. Inputs and output guards were intact.
An independent single-node quarter turn verified the rotation sign.
Both C bindings accepted a zero length with null pointers. This only
checks the C++ boundary. Widening both local products to double
changed 56 of 576 R4 components. Incremental links retained all
22 OpenFAST and 12 ADI exports and ordinals.

## Reproduction

PRIMARY is the original checkout. Use new ROOT and OUT directories.
Save unit 17's AeroDyn_IO.f90 as ROOT/before.f90. Keep build-vtk-port
and build-vtk-r5 under PRIMARY and the previous build-blade-inputs,
build-tower and build-node-velocities checkpoints in this worktree.
The local Windows launcher was build-induced-velocity/gates.py.
From this test directory use Windows GNU tools and one OpenBLAS
thread. For CONFIG r4, r8 and omp use one, one and four OpenMP
threads respectively.

```sh
python -B run_induced.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_induced.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_induced.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_induced.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run control, inlinecov and releasecov for r8 only. Then run these
once, with timing separate from regression.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --induced
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --induced
python -B time_induced.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --induced
```

Use Linux GNU tools to check the saved evidence.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --induced
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

## Performance

[P4](driver-pairs.csv) used strict OpenMP R8 with affinity 0xf,
four OpenMP threads and one BLAS thread. The 42 short MHK driver
processes matched the pin binary payload and 17 VTK files per launch.
After one warm-up pair the 20 alternating pairs had median ON/pin
0.9909. Two ratios exceeded 1.10. P4 passed by paired median.
Separate medians were 4149.77 ms for pin and 4123.24 ms for ON.
Whole-process timing includes startup and file I/O.

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 fresh cases per mode and reused the
unchanged aerodyn_utest after checking its symbols for the output
routine and R8 binding. All 25 payloads per mode matched unit 17.
Strict matched 25/25 pin files. Fast matched 19/25 and retained
the same six differences.

[R7](cpu-r7.csv) reproduced the 264384-byte reference stream in
six processes (one, one and four threads per mode). B1n2 binary
and high precision text were stable within each mode. Across modes
the text had 352 numeric differences, peak absolute delta 2.274e-13.
Clean CMake, isolated P1, solver P2, scaled validation and CUDA
remain open.

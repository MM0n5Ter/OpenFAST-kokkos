# Buoyancy and nacelle drag outputs • Job 4 unit 16

[Placement](../../notes/aerodyn-buoyancy-loads-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:180–251 and 281–298.
The [Calc_WriteOutput API](../aerodyn-calc-write-output/unit.md)
is unchanged. The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
uses unit 14's [existing host transform](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
for tower, hub, nacelle and blade buoyancy and for nacelle drag.
No new C++ entry, persistent storage or device movement.
Class B for finite physical inputs in the tested GNU Release builds.

The original MHK and drag guards, node selection and channel writes
remain in Fortran. Hub buoyancy results seed later integrated loads.
The non-MHK branch still initializes both vectors to zero. Global
nacelle totals retain their independent source fields.

## Direct CPU checks, 2026-12-18

The [generator](run_buoyancy.py) reuses the full output fixture and
[comparison harness](../aerodyn-rotor-loads/run_loads.py) with a new
case list. The 406 cases give 408 paired calls after the repeated
five-blade case. The caller checks the entire AllOuts array,
diagnostics, transferred meshes, maps and input guards in memory.
All [nine streams](results.csv) of 13 representative channels per
call matched the pin within serial R4, serial R8 and Fortran OpenMP
R8. The inactive channel values include the original sentinels.

| Probe | Contract |
|---|---|
| B01 | MHK and drag, three selected tower nodes and nine blade stations. A private R8 build transposing the rotation failed the first case at TwN1Fbx (index 109, comparison element 110). |
| B02 | Zero blades with MHK. Hub buoyancy is still processed. |
| B03 | Five blades, three calls with displacements and remap changes. The output guard limits reported blades. |
| B04 | All combinations of MHK and drag, including unallocated inactive hub and nacelle vectors. Check the global nacelle force and moment separately from rotated channels. |
| B05 | Vary oblique station frames, node order, counts including zero, load scale, time sample and wake model. |

[Coverage](coverage.csv) uses R8 Fortran -O3 and separately
-O0 -ffrontend-optimize with C++ -O0 and gcov. Both produced
the Release reference stream. Each reached 60/60 lines and 24/24
edges in the ON regions and 10/10 lines and 4/4 edges in the
existing R8 C++ function. The five new call sites processed 315
tower, 206 hub, 206 nacelle buoyancy, 205 drag and 2151 blade
pairs, 3083 in total. The shared function also handles the
previous hub and root transformations.

The pin reached 61/61 lines and 94/124 edges in the corresponding
regions. Three edges per original MATMUL at lines 184, 189, 198,
203, 214, 219, 228, 233, 286 and 291 were unhit. Pin R2 remains
partial. Plain -O0 equivalence is still open as documented in
[unit 14](../aerodyn-rotor-loads/unit.md).

All six ON/OFF objects retained the 19 public module symbols and
raw module bytes of unit 15. OFF preprocessing matched the previous
overlay and the selected regions matched the original.

## MHK inputs and replay

The [driver probe](capture_buoyancy.py) uses the saved short
MHK_RM1 deck and a private variant enabling NacelleDrag. The
variant sets NacArea to (4, 3, 2), NacCd to (0.8, 0.7, 0.6)
and NacDragAC to (0.25, 0.15, 0.1). All other input fields
are unchanged. The original deck has drag disabled.

The [records](r5.csv) capture the frame type, station, blade,
orientation, original vectors and six reported components. Each
configuration has three evaluations per deck. Each evaluation
visits six tower outputs, the hub, the nacelle and nine selected
stations on each of two blades, plus the optional drag pair.
The [audit](audit.py) checks exact node and blade order, nonzero
drag forces and moments, binary driver payloads and 17 VTK files
per launch against the corresponding pin. The unchanged deck also
matches the archived pin. All 477 pairs matched byte for byte.

[Linux replay](replay.cpp) reproduced all 2862 components bitwise
under ASan and UBSan with leak checks disabled. Matrix and vector
bytes and output guards remained intact. A control narrowing the
orientation and arithmetic to R4 changed 117 components on each
R4 deck. Incremental DLL links preserved 22 OpenFAST and 12 ADI
exports with unchanged ordinals.

## Reproduction

PRIMARY is the original checkout. Use new ROOT and OUT directories.
Save unit 15's AeroDyn_IO.f90 as ROOT/before.f90. Keep build-vtk-port
and build-vtk-r5 under PRIMARY and the previous build-blade-inputs,
build-tower and build-hub-wind-power checkpoints in this worktree.
The local Windows launcher was build-buoyancy-loads/gates.py.
From this test directory use Windows GNU tools and one OpenBLAS
thread. For CONFIG r4, r8 and omp use one, one and four OpenMP
threads respectively.

```sh
python -B run_buoyancy.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_buoyancy.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_buoyancy.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_buoyancy.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run control, inlinecov and releasecov for r8 only. Then run these
once, with timing separate from regression.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --buoyancy
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --buoyancy
python -B time_buoyancy.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --buoyancy
```

Use Linux GNU tools to check the saved evidence.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --buoyancy
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

## Performance

[P4 timings](driver-pairs.csv) used the original MHK deck with
drag off, strict OpenMP R8, affinity 0xf, four OpenMP threads
and one BLAS thread. All 42 launches matched the reference binary
payload and 17 VTK files per launch. After a warm-up pair the
20 alternating pairs gave a median ON/pin ratio of 1.0145.
Three pairs exceeded 1.10. Separate medians were 4098.96 ms for
the pin and 4129.49 ms for ON. P4 passed by paired median. This
does not measure the cost of enabling drag or solver step time.

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 fresh cases and reused one unchanged
aerodyn_utest per mode after checking the absence of the output
procedure and load binding. All 25 payloads matched unit 15
within each mode. Strict matched 25/25 pin files and fast
matched 19/25 with the same six existing differences.

[R7](cpu-r7.csv) reproduced the 42432-byte R8 stream in six
processes, using one, one and four threads per mode. B1n2
binary output and high precision text matched within each mode.
Cross-mode text had 352 numeric differences, maximum absolute
delta 2.274e-13. A clean CMake build, isolated P1 and solver P2
timing, scaled validation and CUDA remain open.

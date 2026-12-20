# Non-FVW output radius • Job 4 unit 13

[Placement](../../notes/aerodyn-bemt-output-radius-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:125–141 inside Calc_WriteOutput.
The [existing API](../aerodyn-calc-write-output/unit.md) is unchanged.
Scope is the maximum over the selected input's local radii for
non-FVW wake modes. Class B for finite physical radii.

The [shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90) preserves
the zero-blade and FVW cases, time index, speed lookup and OFF
body. Empty node bounds leave the initialized maximum at zero
without querying an unallocated array. The [host loop](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
receives the address of element (1,1) and the physical column
stride in elements as size_t. This supports extra allocated
rows, columns and lower bounds below one. Only positive counts
reach the C ABI. No packing, per-instance storage, dynamic inflow
changes or additional build source.

The four-accumulator implementation is current. The initial
measurements are preserved below. See [final checks](#final-checks)
for the revised binary.

## Direct CPU checks, 2026-12-17

The [generator](fixture.py) reuses the full Calc_WriteOutput
fixture setup, paired calls and comparison utilities. It replaces
the case list with 406 new cases. Each matched the renamed pin
for status, diagnostic, full AllOuts, induced velocity and mesh
comparisons. The [nine streams](results.csv) contain RtArea,
RtSpeed and RtAeroCq for pin, ON and OFF within each of serial
R4, serial R8 and Fortran OpenMP R8. All matched byte for byte.

| Case | Probe |
|---|---|
| 1 | Zero blades, selected radii unallocated. |
| 2 | Zero active nodes, selected radii unallocated and axial coefficient guard active. |
| 3 | Second time sample, maximum 100 at station 4 on the first blade. |
| 4 | WakeMod_none, maximum 101 at last station of last blade. |
| 5 | All negative radii to test the initial zero floor. Axial guard avoids division by zero. |
| 6 | FVW, selected BEMT radii unallocated. |
| 7–406 | Vary active stations 1–9, blades 1–4, wake mode, index and station values. |

For populated non-FVW cases the allocated bounds are -1:N+2
and 0:B+1. Padding is 90000 and the inactive sample holds 80000.
The caller verifies that both inputs remain intact. Replacing
the leading dimension with the active node count in a private
R8 object failed case 3 at AllOuts element 1477 as intended.

[Initial coverage](coverage.csv) uses serial R8 gcov at -O0. The audited
dispatch and radius block reached 8/8 pin and 6/6 ON branches,
and the C++ loop reached 4/4. Of 406 calls, 403 reached the new
binding. These counts apply to this block only. Other branches
of the parent routine are outside this coverage measurement.

All six ON/OFF objects retained 19 module symbols and identical
module bytes relative to unit 12. OFF preprocessing matched the
previous overlay and the original dispatch block. The two DLLs
retained 22 OpenFAST and 12 ADI exports with unchanged ordinals.

## MHK input replay

The [capture](capture_bemt.py) uses the saved short MHK_RM1
BEMT driver input. At the selected sample's omega assignment
it records the dimensions, time index, active column-major
radii and the result. All [nine records](r5.csv) matched the
pin byte for byte. The traced and ordinary ON driver binary
payloads also matched their configuration's saved pin. Each
call used sample 1, two blades of 32 stations and a 10 m maximum.
Sample 2 and interior maxima are covered by the synthetic cases.

The [Linux ABI replay](replay.cpp) reproduced all nine maxima
and verified the input bytes with ASan and UBSan, leak detection
disabled. For each binding invocation of the synthetic sweep,
1–128 active rows and four padded columns exercised all-negative
values and a unique maximum at every possible station.

## Reproduction

Use fresh ROOT and OUT directories. PRIMARY is the original checkout.
Keep the previous overlay as ROOT/before.f90 and retain the existing
build-vtk-port and build-vtk-r5 fixtures under PRIMARY plus build-tower,
build-blade-inputs and build-rotor-scalars in this worktree. From this
test directory use Windows GNU tools and one OpenBLAS thread.
For each CONFIG r4, r8 and omp set one, one and four OpenMP threads
respectively. Use fresh destinations for every mode.

```sh
python -B run_bemt.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_bemt.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_bemt.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_bemt.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run the following once. Keep timing separate from regression.

```sh
python -B run_bemt.py "$PRIMARY" "$ROOT" r8 control
python -B run_bemt.py "$PRIMARY" "$ROOT" r8 coverage
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --bemt-radius
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --bemt-radius
python -B time_bemt.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --bemt-radius
python -B time_kernel.py "$PRIMARY" "$ROOT"
```

Use Linux GNU tools on the stored results.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --bemt-radius
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system kernel
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

## Initial P4

[Paired MHK process times](driver-pairs.csv) used the original
Fortran OpenMP R8 driver and incremental ON driver, strict mode,
affinity 0xf, four OpenMP threads and one OpenBLAS thread. Each
of the 42 launches, including a warm-up pair, matched the saved
binary payload and 17 VTK files. Twenty alternating pairs had
a median ON/pin ratio of 1.0162, within the 1.10 threshold.
One pair exceeded 1.10. Separate medians were 3960.62 ms for
the pin and 4010.90 ms for ON.

## Initial incremental integration

The [first R6 run](cpu-r6.csv) passed 16 fresh cases and reused
one unchanged aerodyn_utest in each mode. All 25 output payloads
matched unit 12 per mode. Strict matched 25/25 original files,
fast 19/25 with six existing differences. [R7](cpu-r7.csv) was
exact within mode at one, one and four threads. B1n2 text had 352
cross-mode numeric differences, maximum absolute delta 2.274e-13.

## Isolated loop timing and revision

The initial single-accumulator version passed the driver threshold
but regressed in the [isolated sweep](kernel.csv). Disassembly of
the GNU R8 objects showed packed maxima in the original and scalar
maxima in a single dependency chain in the C++ loop.

The revised implementation keeps four independent maxima, uses a
scalar tail for each blade and merges the four values once per
rotor. For finite radii, the maximum selects an existing value
without rounding. All accumulators start at positive zero and
retain that zero on ties. This preserves the finite result even
when comparison order changes. The revised Windows object uses
independent scalar instructions. No fast-math flags were added.

[Timing harness](time_kernel.py) extracts the exact nested loops
from the pin, replacing the derived-type accesses with dummy
arguments. Separate translation units prevent inlining. The
[caller](time_kernel.f90) changes the final station between calls
and checks sums outside the timed region. Both runs use GNU -O3,
OpenMP R8, affinity 0xf, four OpenMP threads and one BLAS thread.
The scan itself is serial. The target is parity at the real MHK
size and above. One warm-up and 12 alternating pairs per size
give the median paired ratios below. The two sweeps have their
own paired baselines. The measurement includes call and loop
overhead and does not establish P2 step performance.

| Stations | Blades | First ON/pin | [Four accumulators](serial/kernel.csv) ON/pin |
|---:|---:|---:|---:|
| 3 | 3 | 1.1140 | 1.1969 |
| 17 | 3 | 1.4800 | 0.9239 |
| 32 | 2 | 1.8100 | 1.0018 |
| 51 | 3 | 1.4319 | 0.8093 |
| 101 | 3 | 2.3180 | 0.6998 |
| 1001 | 3 | 1.9954 | 0.5209 |

The three-station case still costs about 0.63 ns more per call
by separate medians (3.83 ns versus 3.20 ns). At the real MHK
size the paired change is +0.18%.

## Final checks

The four-accumulator source is identical to the timed candidate.
The updated ON binaries reuse the three pin streams, OFF results
and original MHK traces. Fresh [ON comparisons](simd/results.csv)
matched the original results. The incorrect-stride control again
failed at case 3. [Coverage](simd/coverage.csv) reached 13/13
executable lines and 10/10 branches in the new R8 loop, including
the scalar tail. The [MHK records](simd/r5.csv) still matched.
The updated Linux ABI test passed both replay and the padded sweeps
with ASan and UBSan. Both DLL export tables were unchanged.

[Final driver timings](simd/driver-pairs.csv) used the same MHK
protocol. All 42 launches matched the binary payload and 17 VTK
files per run. Pin and ON medians were 4036.15 and 4076.10 ms.
The median of paired ratios was 0.9917, with 3/20 above 1.10.
P4 passed. The spread does not establish a driver speedup.

[Final R6](simd/cpu-r6.csv) passed 16 fresh cases per mode
and reused the unchanged aerodyn_utest after verifying that it
did not link Calc_WriteOutput or the new binding. All 25 payloads
per mode matched unit 12. Strict matched 25/25 pin payloads,
fast 19/25 with the same six existing differences. [Final R7](simd/cpu-r7.csv)
matched the initial run's hashes, including the 9744-byte R8
stream in all six processes and B1n2 output within each mode.

These results cover incremental Windows CPU links. Clean CMake,
solver step timing, scaled validation and CUDA remain open.

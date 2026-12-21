# Hub wind and individual blade power • Job 4 unit 15

[Placement](../../notes/aerodyn-hub-wind-power-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:330–333, 340–358.
The public [Calc_WriteOutput API](../aerodyn-calc-write-output/unit.md)
is unchanged. Class B for finite physical inputs in the tested GNU
Release configurations. The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
keeps the mesh transfers, blade count guard, accumulation and channel
assignments. The [host functions](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
use an ordered, uncontracted double dot product for each row.
Wind needs all three rows. Individual power needs only the first
row of the current blade moment in the hub frame. The dot product
is narrowed to ReKi before multiplying by omega. There is no
additional storage across calls, device work or new CMake source.

## Direct CPU checks, 2026-12-17

The [case generator](run_power.py) shares the output comparison
utilities and [build harness](../aerodyn-rotor-loads/run_loads.py)
with prior units. It uses a new set of 406 cases with 408 paired
calls. Full AllOuts, input guards, status, diagnostics, mesh
and map comparisons run in memory. [Saved streams](results.csv)
include three hub-frame wind channels and all four power slots
on every call. Pin, ON and OFF streams matched byte for byte
within serial R4, serial R8 and Fortran OpenMP R8.

| Probe | Contract |
|---|---|
| W01 | Oblique hub orientation, non-axis-aligned wind and variable moment. A private R8 control using the second row for power failed the first case at comparison element 176. |
| W02 | Zero blades still update wind. The selected wind includes positive, negative and zero components. |
| W03 | Five blades and three calls with changed displacements and remap flags. Transfer all five, publish four power slots. |
| W04 | Distinct speed signs, stopped rotor, zero wind, two BEMT samples, no-wake and FVW modes. Verify input wind remains intact. |
| W05 | A [single-precision control](rounding.cpp) uses a first row of (0.6, 0.8, 0), moment (1, 2, 0) and speed 3. Observed and expected power are 0x1.a66668p+2. Delaying conversion produces 0x1.a66666p+2, one ULP lower. |

All six ON/OFF comparisons retained unit 14's 19 module symbols
and raw module bytes. OFF preprocessing matched the previous
overlay and the original wind and power block. Incremental links
preserved 22 OpenFAST and 12 ADI exports and ordinals.

[Coverage](coverage.csv) uses R8 with Fortran -O3 and separately
-O0 -ffrontend-optimize, both with C++ -O0 and gcov. Both reached
the pin Release result stream. The changed block reached 19/19
lines and 8/8 branches in ON. The C++ component, wind binding and
power binding reached every executable line and all four reported
edges. Each run counted 408 wind calls and 1023 power calls.
The fifth blade bypassed the slot guard three times. Original
coverage was 20/20 lines and 21/26 edges. Five missing edges are
at the two original MATMUL statements on lines 330 and 347.
Pin R2 is partial. The plain -O0 discrepancy documented in
[unit 14](../aerodyn-rotor-loads/unit.md) remains open. No plain
-O0 equivalence claim is made here.

## Driver inputs and replay

The [probe](capture_power.py) records the hub orientation, global
and local wind, and each reported blade's index, transferred moment,
speed and power. It uses a private copy of the short HelicalWake
OLAF deck from unit 8 with the blade angle column removed.
All [nine records](r5.csv) matched the pin byte for byte. The traced
and ordinary ON driver text matched the saved pin from the Time header.

The [ABI replay](replay.cpp) reproduced 27 wind components and
27 powers bitwise. It checked input bytes, output guards, a known
quarter turn, reversed rotation and signed zero power. Delayed
rounding did not change the sampled R4 powers, hence W05.
Both Linux C++ checks used ASan and UBSan, leak checks disabled.

## Performance

[Isolated R8 expressions](kernel.csv) used the OpenMP capture and
production output object, alongside [Fortran MATMUL expressions](reference.f90)
adapted from the pin. Separate translation units prevent inlining.
The [caller](time_pair.f90) compares sums outside the timer. The
target is parity for these scalar operations. One warm-up precedes
16 alternating pairs with 400000 wind and 1200000 power calls
per side per pair. Times include loop and call overhead.

| Operation | Fortran median ns | ON median ns | Median paired ON/Fortran |
|---|---:|---:|---:|
| Hub wind | 2.391 | 2.365 | 0.9880 |
| One blade power | 1.147 | 1.019 | 0.8897 |

[Driver timings](driver-pairs.csv) used strict OpenMP R8, affinity
0xf, four OpenMP threads and one BLAS thread. All 84 launches
including warm-ups matched the pin text. P4 passed by paired
median ratio. MultipleHAWT had substantial pair-to-pair variation.
The measurements do not establish solver step performance.

| Deck | Pin median ms | ON median ms | Median paired ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| HelicalWake | 156.16 | 150.01 | 0.9593 | 2/20 |
| MultipleHAWT | 472.89 | 489.59 | 1.0364 | 8/20 |

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 fresh cases and reused the unchanged
aerodyn_utest per mode after verifying the absence of Calc_WriteOutput
and the two bindings in that executable. All 25 payloads matched
unit 14 within each mode. Strict matched 25/25 pin payloads.
Fast matched 19/25 with the same six existing differences.

[R7](cpu-r7.csv) reproduced the 22848-byte R8 stream in six
processes (one, one and four threads per mode). B1n2 binary
output and high precision text matched within each mode. Across
modes, 352 numbers differed in the text, maximum absolute
difference 2.274e-13.

Clean CMake integration, P2 solver step timing, scaled validation
and CUDA remain open.

## Reproduction

Use fresh ROOT and OUT directories and the original checkout as
PRIMARY. Keep unit 14's overlay AeroDyn_IO.f90 at ROOT/before.f90,
the saved build-vtk-port under PRIMARY, and build-cant,
build-tower, build-blade-inputs and build-rotor-loads in this
worktree. The local launcher used build-hub-wind-power/gates.py.
From this test directory use Windows GNU tools with one OpenBLAS
thread. For CONFIG r4, r8 and omp use one, one and four OpenMP
threads respectively.

```sh
python -B run_power.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_power.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_power.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_power.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run control, inlinecov and releasecov for r8 only. Then run the
following once, keeping timing separate from the regression.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --wind-power
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --wind-power
python -B time_power.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --wind-power
```

Use Linux GNU tools for offline checks.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --wind-power
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture kernels timing system
for name in replay rounding; do
  g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "$name.cpp" ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/$name"
done
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/rounding"
```

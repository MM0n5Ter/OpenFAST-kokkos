# Calc_Omega and Calc_Chi0 • Job 4 unit 12

[Placement and call graph](../../notes/aerodyn-rotor-scalars-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:62–82. Class B for finite physical
inputs with finite intermediates. The two [Fortran functions](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
return ReKi. Calc_Omega remains PURE with RotInputType IN.
Calc_Chi0 takes ReKi V_diskAvg(3) and V_dot_x IN. The
[host bindings](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
share the existing output translation unit, with contraction
off and no shared mutable state. Both OFF bodies remain intact.

## Direct checks and controls, 2026-12-17

| Probe | Contract and result |
|---|---|
| S01 | Two seeds of 10000 cases. Angular velocity and a rotated hub with a column-major R8Ki orientation. The first row must be read at offsets 0, 3 and 6. |
| S02 | R4 control narrowing the direction cosines before the dot product changed 7920 results. An isolated R8 build using the first column changed all 20000 speeds. |
| S03 | Exact zero, one representable value below the NWTC tolerance, equality and one value above. Above the threshold a zero axial component produces a nonzero angle. |
| S04 | Wind (3,4,0) and axial components -10, -5, 0, 5, 10 cover both clamp limits, both overshoots and an interior point. The other cases vary wind and axial speed independently. |
| S05 | [Direct C ABI](axes.cpp) tests a vertical axis and reverse rotation in both precisions under ASan and UBSan. |

The [public caller](l0_scalars.f90) compares both results bitwise
with the saved renamed original. All [nine streams](results.csv)
matched within configuration. Pin, ON and OFF each produced 40000
scalar results in serial R4, serial R8 and Fortran OpenMP R8.
The [serial R8 coverage build](coverage.csv) reached every reported
executable line and edge of both original bodies, both wrappers,
both R8 ABI entries and the two R8 C++ functions. The clamp
conditions are exercised by S04 independently of library coverage.

Initial ON jobs reported a GNU module metadata difference after
all numeric checks passed. The [module checker](../aerodyn-set-cant-angle/run_cant.py)
accepts ARRAY_OUTER_DEPENDENCY only at specified procedure
declarations with the expected attributes. Offline comparison to
unit 11 showed both new flags, identical remaining normalized
metadata, 19 unchanged module symbols and byte-identical OFF
module files. OFF preprocessing matched the previous overlay and
the two functions matched the pin. Incremental links preserved
22 OpenFAST and 12 ADI exports and their ordinals.

## R5 and boundary checks

[Aligned HelicalWake](r5.csv) uses unit 8's short modified OLAF
deck with the blade angle column removed. All skew values were
zero. [Yawed HelicalWake](yaw.csv) changes only NacYaw to 23
degrees in copies of the same input. The [instrumentation](run_scalars.py)
records the orientation, rotation velocity and omega at the speed
call. At the skew assignment it records wind, axial speed, a
second evaluation in radians and the original output in degrees.

All 18 records matched the pin byte for byte. Traced and ordinary
ON driver text matched from the Time header on each deck. The
[yaw check](yaw.py) additionally requires 23 degrees within 0.001.
[Linux replay](replay.cpp) reproduced all 36 speed and angle
results bitwise using the production C++ bindings under ASan and
UBSan with leak detection disabled.

## Isolated feasibility measurement

Before editing the overlay, an [experiment](run_probe.py) linked
a [Fortran wrapper](candidate.f90) and [candidate C++](candidate.cpp)
with the pin. The [caller](probe.f90) used one warm-up and sixteen
alternating pairs of 500000 calls per helper. It varied an input
each iteration and checked sums after timing. The [paired ratios](probe.csv)
measure external calls and include loop overhead. An original
same-module call can be inlined. These results cannot establish
production P1 or solver P2 speed.

| Configuration | Speed probe/pin | Skew probe/pin |
|---|---:|---:|
| Serial R4 | 0.7432 | 0.7492 |
| Serial R8 | 0.2892 | 0.7283 |
| Fortran OpenMP R8 | 0.3229 | 0.7437 |

## Incremental CPU integration

[R6](cpu-r6.csv) passed 16 new cases per mode. The unchanged
aerodyn_utest was reused after checking the absence of both
helpers and bindings. All 25 payloads matched unit 11 in each
mode. Strict matched 25/25 pin files, fast matched 19/25 with
the same six differences. Channel names and units were preserved.

[R7](cpu-r7.csv) reproduced the 320000-byte R8 stream across
three processes per mode (1, 1 and 4 threads). Within each mode
B1n2 binary output and high precision text matched exactly.
Cross-mode text had 352 numeric differences, maximum absolute
delta 2.274e-13.

[P4](driver-pairs.csv) passed by paired wall time medians.
The first timing launcher failed importing a module before starting
any drivers. After fixing the import, strict OpenMP R8 ran with
affinity 0xf, four OpenMP threads and one OpenBLAS thread. Both
decks matched saved driver text on every launch, including one
warm-up pair per deck. Each deck then used 20 alternating pairs.

| Deck | Pin median ms | ON median ms | Median paired ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| HelicalWake | 114.90 | 115.49 | 0.9967 | 1/20 |
| MultipleHAWT | 420.12 | 416.32 | 0.9919 | 0/20 |

Clean CMake integration, production P1, P2 solver step timing,
scaled R8 and CUDA validation remain open.

## Reproduction

Use fresh ROOT and OUT directories. PRIMARY is the original
checkout. Keep unit 11's overlay as ROOT/before.f90 and retain
the earlier build-vtk-port, build-cant, build-tower, build-blade-inputs
and build-radius checkpoint directories. The Windows GNU launcher
used build-rotor-scalars/jobs.py and gates.py. Use one OpenBLAS
thread and run the following from this directory. For each CONFIG
r4, r8 and omp use one, one and four OpenMP threads respectively.

```sh
python -B run_probe.py "$PRIMARY" "$ROOT" r4 r8 omp
# For each CONFIG
python -B run_scalars.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_scalars.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_scalars.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_scalars.py "$PRIMARY" "$ROOT" "$CONFIG" capture
python -B yaw.py "$ROOT" "$CONFIG"
# Once
python -B run_scalars.py "$PRIMARY" "$ROOT" r8 control
python -B run_scalars.py "$PRIMARY" "$ROOT" r8 coverage
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --scalars
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --scalars
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --scalars
python -B time_scalars.py "$PRIMARY" "$ROOT"
```

Use Linux GNU tools on the saved outputs.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --scalars
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct probe coverage capture yaw timing system
for name in replay axes; do
  g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "$name.cpp" ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/$name"
done
export ASAN_OPTIONS=detect_leaks=0
"$ROOT/axes"
"$ROOT/replay" "$ROOT" capture
"$ROOT/replay" "$ROOT" yaw
```

# Selected blade node clearance • Job 4 unit 22

[Placement](../../notes/aerodyn-node-clearance-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90 lines 299–325. The
[Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
preserves the [Calc_WriteOutput API](../aerodyn-calc-write-output/unit.md)
and checks model allocation and selection counts. Per active blade,
the [host function](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
gathers one-based BlOutNd entries and writes only their BNClrnc
offsets in zero-based AllOuts. Either model alone supplies a single
column. The optional second column is absent in that case and its
C pointer is null. When both are active, choose the smaller value.
The GNU Release pin takes the support sign on equal signed zeros.
Passing support first to std::min reproduces that tie rule. Upstream
distance calculations are unchanged. Class B on finite physical
inputs in the tested GNU Release configurations.

## Direct CPU checks, 2026-12-18

The [generator](run_clearance.py) uses the [full fixture](../aerodyn-calc-write-output/l0_calc_write_output.f90)
and [comparison harness](../aerodyn-rotor-loads/run_loads.py).
There are 406 cases and 408 paired calls per build. Comparisons
include AllOuts, Vind_i, diagnostics, meshes, maps and input guards.
The [nine streams](results.csv) save all 27 clearance slots per call,
including inactive sentinels. ON and OFF matched the pin bitwise
within serial R4, serial R8 and OpenMP R8. Six ON/OFF builds retained
unit 21's 19 module symbols and .mod bytes. Preprocessed OFF statements
match unit 21 and the selected block matches the pin.

| Probe | Contract |
|---|---|
| C01 | Both models, all 27 slots. Opposite zero signs in both orders. A private R8 build taking the maximum reported 9 instead of 1 at comparison element 1167 on call 1. |
| C02–03 | Empty rotor and five blades with three calls. Keep the three-blade reporting cap. |
| C04–07 | Neither, tower only, support only and both. The first two selected stations have opposite winners. |
| C08–406 | No selected nodes, partially active slots, signed distances, equal distances and non-monotonic node order. |

[Coverage](coverage.csv) uses R8 Fortran -O3 and separately -O0
-ffrontend-optimize with C++ -O0 and gcov. Both matched the Release
stream. The pin reached 15/15 lines and 18/18 edges. ON reached 8/8
Fortran lines and 10/10 edges plus 7/7 C++ lines and 4/4 edges.
There were 233 tower-only, 233 support-only and 243 combined calls
in the frontend coverage run. Plain -O0 equivalence remains open
following [unit 14](../aerodyn-rotor-loads/unit.md).

## MHK and HelicalWake capture

The [driver probe](capture_clearance.py) records the active models,
blade and node counts, selected stations, active clearance columns
and reported channels. The [45 records](r5.csv) matched the pin
bitwise. MHK had tower only, with nine outputs on each of two
32-node blades. HelicalWake had both models disabled and retained
243 inactive slots across configurations. The [audit](audit.py)
checks selection order, archived HelicalWake rows, MHK payloads
and 17 VTK files per MHK launch for instrumented pin, instrumented
ON and production ON.

[Linux replay](replay.cpp) matched 162 MHK values under ASan and
UBSan with leak checks disabled. Input columns, unused slots and
output guards remained intact. Synthetic cases cover zero count,
repeated stations, signed ties and minima from both inputs. Additional
support checks are detailed below. Incremental
links retained 22 OpenFAST and 12 ADI exports and ordinals.

## Active support validation

The [R8 check](check_support.py) uses two private variants of
ad_5MW_GSPotent with TMax 0.025 s and selected nodes 1, 9 and 19.
One retains support only. The other also enables TwrPotent and
requests B1N1Clrnc through B1N3Clrnc. The pin masks those requests
when tower influence is disabled (AeroDyn_IO.f90 lines 2351–2357),
so the support-only check reads internal AllOuts directly.

Both [traces](support.csv) matched byte for byte. All 27 support-only
channels matched the selected distances. For the combined case
support was closer 12 times and the two distances were equal 15
times. Tower wins are covered by the direct fixture. Both variants
matched the corresponding pin driver payload with and without
instrumentation. The frozen r-test files were read only.

## Reproduction

PRIMARY is the original checkout. Use new ROOT and OUT directories.
Save unit 21's AeroDyn_IO.f90 as ROOT/before.f90. Keep build-vtk-port
and build-vtk-r5 under PRIMARY and the previous build-blade-inputs,
build-tower, build-cant and build-output-angles checkpoints in this worktree.
The local Windows launcher was build-node-clearance/gates.py.
From this test directory use Windows GNU tools and one OpenBLAS
thread. For CONFIG r4, r8 and omp use one, one and four OpenMP
threads respectively.

```sh
python -B run_clearance.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_clearance.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_clearance.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_clearance.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run control, inlinecov and releasecov for r8 only. Then run these
once, with timing separate from regression.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --clearance
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --clearance
python -B ../aerodyn-rotor-summary/time_summary.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --clearance
python -B check_support.py "$PRIMARY" "$ROOT"
```

Use Linux GNU tools to check the saved evidence.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --clearance
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

Copy ROOT/support/support.csv to OUT/support.csv after the R8 check.

## Performance

The [runner](../aerodyn-rotor-summary/time_summary.py) used strict
OpenMP R8, affinity 0xf, four OpenMP threads and one BLAS thread.
Each deck used a warm-up pair and 20 alternating pairs. All 84
launches matched the archived driver payloads, including 17 VTK
files per MHK launch.

| Deck | Pin median ms | ON median ms | Median ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| [MHK](driver-pairs.csv) | 3790.10 | 3770.85 | 1.0135 | 1 |
| [HelicalWake](helix-pairs.csv) | 129.96 | 131.62 | 1.0204 | 5 |

Both decks passed P4 by paired median. Whole-process timings include
startup and file I/O. No separate support model timings were taken.

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 fresh cases per mode and reused the
unchanged aerodyn_utest after checking for the output procedure
and R8 binding. All 25 payloads per mode matched unit 21. Against
12fa3fc strict matched 25/25 and fast retained six prior differences.

[R7](cpu-r7.csv) reproduced the 88128-byte stream in six processes
(one, one and four threads per mode). B1n2 binary and high precision
text were stable within each mode. Across modes the text had 352
numeric differences, peak absolute delta 2.274e-13. Clean CMake,
isolated P1, solver P2, scaled validation and CUDA remain open.

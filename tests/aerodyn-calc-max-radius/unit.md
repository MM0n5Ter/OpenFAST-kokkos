# Calc_MaxRadius · Job 4 unit 11

[Placement and inventory](../../notes/aerodyn-calc-max-radius-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:43–59.
`pure real(ReKi) function Calc_MaxRadius(p,u) result(rmax)` takes
RotParameterType and RotInputType IN. Class B for the scalar result.
No mesh ownership changes. Positions are XYZ columns, hub orientation
axes are rows, and the reduction starts at positive zero.

| Probe | Contract |
|---|---|
| M01 | Zero blades or zero nodes with unassociated positions. |
| M02 | Purely axial displacement contributes zero. |
| M03 | Translated hub, 3-4-5 interior maximum on the first blade. |
| M04 | Rotated disk, final station wins on the last blade. |
| M05 | Strided sections with sentinel gaps, overallocated storage and repeated calls. |
| M06 | Two seeds of 200 cases with non-axis-aligned R8 axes and varying blade and station counts. |
| M07 | Interleaved hub coordinates, gaps intact and analytical radius 13. |

## CPU checkpoint, 2026-12-17

The [Fortran entry](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
keeps the PURE contract, original mesh ownership and loop over
blades. It narrows the two R8Ki axes once to ReKi. Empty inputs
skip the binding. For each populated blade the [C++ code](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
uses the incoming maximum and visits stations in order. It computes
both projections in XYZ order, then sqrt and the comparison, with
contraction disabled. The scope is finite physical inputs and finite
intermediates. The same translation unit provides the R4 and R8
bindings. No new build source, persistent state or device transfers.

### Interface and direct tests

* [L0](l0_radius.f90) compared the public pure function against
  a renamed oracle from 12fa3fc. Each [stream](results.csv) has
  406 results. Pin, ON and OFF matched byte for byte within serial
  R4, serial R8 and Fortran OpenMP R8. M03 caught the isolated
  negative control that discarded the previous blade's maximum
  (pair 4, expected 5, observed 0). M05 checks the mesh and its
  gaps after a call. No default-kind real constant was added.
* [R2](coverage.csv) combines serial R8 GNU gcov at -O0 across
  M01–M06 and [M07](stride.f90) using identical line and branch
  maps. M07 exercised the remaining hub packing branch. The pin
  reached 14/14 edges, the shim 12/12 and the C++ loop 4/4.
* The initial ON jobs returned an error after the numerical tests
  because GNU added ARRAY_OUTER_DEPENDENCY to Calc_MaxRadius.
  The [checker](../aerodyn-set-cant-angle/run_cant.py) now recognizes
  this annotation at the specific pure procedure declaration.
  Offline comparison against unit 10 preserved all 19 module symbols,
  PURE and the other normalized module metadata in six builds.
  OFF module files matched byte for byte. The preprocessed OFF
  executable statements matched both unit 10 and the original.
  The updated incremental libraries retained 22 OpenFAST and 12 ADI
  exports with the same ordinals. Standalone fixtures can rebuild
  the output object alongside the new shim.

### R5

The [probe](run_radius.py) recorded the dimensions, hub orientation,
hub coordinates, blade positions and result just after the call
in Calc_WriteOutput. It used unit 8's short HelicalWake OLAF deck
with the blade angle column removed. All [nine calls](r5.csv)
matched the pin byte for byte across three configurations. Traced
and ordinary ON text matched the saved pin from the Time header.
The [Linux replay](replay_radius.cpp) checked 1377 station projections
and nine exact maxima with ASan and UBSan, leak checks disabled.

### P1 and P4

[Public call timings](setup-times.csv) include the Fortran wrapper
and three blades. The [caller](time_radius.f90) moves the hub and
compares accumulated sums outside the timer. The local target is
near parity with the pin. One warm-up precedes ten alternating pairs
per size. The largest paired slowdown was 6.68% at 101 stations
by median. These measurements do not establish P2 solver step time.

| Nodes per blade | Pin median ns | ON median ns | Median paired ON/pin |
|---|---:|---:|---:|
| 3 | 27.29 | 22.91 | 0.8948 |
| 17 | 82.00 | 82.09 | 1.0186 |
| 51 | 225.99 | 231.56 | 1.0203 |
| 101 | 437.14 | 458.60 | 1.0668 |
| 1001 | 4487.80 | 4499.38 | 1.0012 |

[Driver timings](driver-pairs.csv) used strict OpenMP R8, affinity
0xf, four OpenMP threads and one OpenBLAS thread. Both decks passed
P4 by the median of paired wall time ratios. All 84 launches,
including one warm-up pair per deck, matched saved text payloads.
Individual pairs were noisy.

| Deck | Pin median ms | ON median ms | Median paired ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| HelicalWake | 123.90 | 133.31 | 0.9819 | 4/20 |
| MultipleHAWT | 454.28 | 482.26 | 1.0045 | 6/20 |

### Reproduction

Use fresh ROOT and OUT directories. PRIMARY is the original checkout.
Keep build-vtk-port under PRIMARY and the previous build-cant,
build-tower and build-blade-inputs checkpoints in this worktree.
Use Windows GNU tools with one OpenBLAS thread. For each CONFIG
(r4, r8, omp), use one, one and four OpenMP threads respectively.
From this test directory run the following modes in order.

```sh
python -B run_radius.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_radius.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_radius.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_radius.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Use control, coverage and stride for r8 only. The local Windows
launcher was build-radius/jobs.py. Save unit 10's AeroDyn_IO.f90
as ROOT/before.f90 for the offline audit. The last four commands
use Linux GNU tools.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --radius
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --radius
python -B time_radius.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --radius
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --radius
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay_radius.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

### R6 and R7

[System inventory](cpu-r6.csv). Each mode passed 16 fresh cases.
The unchanged aerodyn_utest was reused after checking that the
executable did not contain the radius routine or binding. All 25
payloads in each mode matched unit 10, including the six existing
fast differences from the pin. Strict matched 25/25 pin files and
fast matched 19/25. Channel names and units were preserved.

[Independent processes](cpu-r7.csv). With one, one and four threads
the linked R8 build reproduced the 3248-byte pin stream in both modes.
Within each mode B1n2 binary and high precision text matched between
processes. Across modes 352 values differed in text, with a maximum
absolute difference of 2.274e-13.

These are incremental Windows CPU links. Clean CMake integration,
P2 solver step timing, scaled R8 validation and CUDA remain open.

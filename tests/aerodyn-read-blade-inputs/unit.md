# ReadBladeInputs · Job 4 unit 10

[Placement](../../notes/aerodyn-read-blade-inputs-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:1509–1698.
`ReadBladeInputs(ADBlFile, BladeKInputFileData, AeroProjMod, UnEc, calcCrvAngle, ErrStat, ErrMsg)`
takes character(*) IN, AD_BladePropsType INOUT, two integer(IntKi)
IN, logical INOUT, integer(IntKi) OUT and character(*) OUT.
Class B for angles, curvature, metadata, status and padded diagnostics.
Scope is the angle conversion and all-zero predicate after parsing.

| Probe | Contract |
|---|---|
| B01 | Supplied angles and a single nonzero last offset. |
| B02 | Positive and negative zero offsets reset angles to positive zero. |
| B03 | Polar model warns, requests later recalculation and retains supplied radians for curved geometry. |
| B04 | Missing angle column requests recalculation without an override warning. |
| B05 | Tiny nonzero first offset must not be treated as zero. |
| B06 | Nonstandard D2R tests runtime factor propagation. |
| B07 | Malformed final row returns before converting earlier valid rows. |
| B08 | Long reordered table with optional fields. |
| B09 | Two seeds, 200 cases each, varying length, layout, projection and curvature. |

## CPU checkpoint, 2026-12-17

The [Fortran entry](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
still performs file I/O, allocation, column indexing, formatted
reads, warning generation, reset and cleanup. The new [host binding](../../src/modules/kokkos/src/aerodyn-set-cant-angle/cant_angle.cpp)
converts both arrays and returns an integer for the exact zero test.
The shim skips the call for an empty table. This preserves ALL over
zero elements. The implementation uses the existing blade geometry
translation unit. No new CMake source or shared state is needed.

### Interface and direct tests

* [Results](results.csv). Each of three original comparisons and six
  ON/OFF suites passed 408 pairs. Serial R4, Serial R8 and Fortran
  OpenMP R8 each compared 9596 valid rows per suite. The stream
  includes padded messages, flags and status, then twist, curve angle
  and offset for successful reads. All streams matched their pin
  exactly. The [caller](l0_blade.f90) also checks selected untouched
  fields and the valid prefix on row failure. B06 changes D2R only
  inside the standalone process and restores it immediately.
* B01 detected the Serial R8 negative control that ignores the last
  offset. B07 verified earlier rows remained in degrees. The original
  parser accepts signed zeros. B05 uses a nonzero offset of 1e-25.
* [Additional probes](edges.f90) passed in Serial R8. The first six
  cover a missing file, invalid node count, truncated header,
  preallocated BlCam, missing BlChord and premature EOF in the data.
  The last two cover a zero-row table and a polar warning with a
  17-character message. The caller checks file closure, matching
  status, flags and diagnostics. The preallocated array stays intact.
* [Coverage](coverage.csv). Serial R8 gcov at -O0 reached all
  executable lines, including 96/96 original and 97/97 ON. The
  [audit](audit.py) combines only identical line and branch maps
  from the main and edge suites. The new R8 C++ body reached all
  seven lines and 8/8 branches. R2 remains partial for Fortran.
  The original reached 54/58 edges, with gaps at 1542, 1651, 1674
  and 1685. ON reached 48/52, with gaps at 1662, 1771, 1802 and 1817.
* All 19 exported module symbols and raw module bytes matched the
  unit 9 checkpoint for each corresponding ON/OFF configuration.
  OFF preprocessing matched the previous overlay and the procedure
  matched the pin. The incremental links retained 22 OpenFAST and
  12 ADI exports with the same ordinals. The existing standalone
  tower tests now rebuild the current angle object when building
  the new overlay. The integration helper can also replace that
  object in the existing archives.

### R5 and direct boundaries

The [HelicalWake trace](r5.csv) uses the private unit 8 deck with
the supplied angle column removed. This is a modified OLAF input.
The [probe](run_blade.py) records the complete angle and offset
arrays before conversion with D2R, model and column index, then
the two resulting angle arrays, flag and status. All nine calls
matched the original trace across three configurations. Traced
and ordinary ON driver payloads matched the saved high-precision
pin text from the Time header onward. Each call reads the same
51-station geometry with zero offsets and requests recalculation.
Curved blades and the polar model are covered by synthetic cases.

The [Linux ABI test](replay_blade.cpp) replayed 459 stations and
checked output guards and offset bytes under GCC ASan and UBSan
with leak checks disabled. Each precision also exercised zero
length and sizes 1 through 128 with all offsets zero or one tiny
nonzero offset at every possible position, using an alternate factor.

### P1 and P4

[Public reader measurements](setup-times.csv) used the 51-row
HelicalWake blade without a supplied angle column. The
[caller](time_blade.f90) uses the lifting-line model, one warm-up
pair and ten alternating pairs of 100 reads. Times include file
access, parsing, allocation and release. The pin median was 3.908 ms
and ON was 3.879 ms. The median paired ratio was 0.9948. This
does not isolate the numerical loop.

[Process timings](driver-pairs.csv) used the original OpenMP R8 driver
and incremental ON driver in strict mode with affinity 0xf, four
OpenMP threads and one OpenBLAS thread. Both decks passed P4 by
median paired ratio. All 84 runs matched the saved text payloads,
including a warm-up pair per deck.

| Deck | Pin median ms | ON median ms | Median paired ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| HelicalWake | 115.93 | 113.49 | 0.9725 | 1/20 |
| MultipleHAWT | 401.29 | 399.62 | 0.9975 | 0/20 |

### Reproduction

Use Windows GNU tools and fresh directories. PRIMARY is the
original OpenFAST-kokkos checkout. ROOT is beside build-tower and
build-cant. Keep the previous AeroDyn_IO.f90 as ROOT/before.f90
for the OFF comparison. For CONFIG r4, r8 and omp use one, one and
four OpenMP threads and one OpenBLAS thread. From the test directory
run the following for each configuration.

```sh
python -B run_blade.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_blade.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_blade.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_blade.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Run modes control, coverage and edges for r8 only. The initial
objects and decks remain under build-vtk-port, build-cant and
build-tower. The Windows launcher used build-blade-inputs/jobs.py.
Use Linux GNU tools for the last four commands and a fresh OUT.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --blade
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --blade
python -B time_blade.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --blade
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --blade
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay_blade.cpp ../../src/modules/kokkos/src/aerodyn-set-cant-angle/cant_angle.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

### R6 and R7 results and remaining scope

[System inventory](cpu-r6.csv). Each mode passed 16 new cases and
reused the byte-identical aerodyn_utest after checking that the
reader was absent from that executable. All 25 payloads per mode
matched unit 9. Strict matched 25/25 pin files, fast 19/25 with
the same six differences. Headers and units were preserved.

[Independent processes](cpu-r7.csv). The updated linked archives
reproduced the original 3,579,168-byte R8 stream in strict and fast
mode with one, one and four threads. Within each mode the B1n2
driver also reproduced its binary payload and high precision text.
Cross-mode text had 352 numeric differences, maximum absolute
delta 2.274e-13.

This checkpoint uses incremental links. A clean CMake build,
P2 per-step speed, R8 scaled validation and CUDA remain open.
No device state or GPU hours were added.

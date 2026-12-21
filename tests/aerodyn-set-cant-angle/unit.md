# setCantAngle · Job 4 unit 8

[Placement](../../notes/aerodyn-set-cant-angle-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:2874–2919.
`subroutine setCantAngle(BladeKInputFileData)` takes one
`type(AD_BladePropsType), intent(inout)`. For N = NumBlNds >= 3
and strictly increasing BlSpn, overwrite all N BlCrvAng entries
in radians. Preserve BlChord, BlTwist, BlSpn, BlCrvAC and the count.
Class B for all output bits including signed zeros.

| L0 | Audit |
|---|---|
| C01 | Minimum three nodes, quadratic with exact derivatives at 0, 1 and 3. |
| C02 | Four nodes, zero chord offset and constant zero curve. |
| C03 | Long blade, uneven spans and alternating twist. |
| C04 | 200 blades per seed (1 and 7), irregular spacing, either bend direction, nonzero chord and twist, prefilled outputs. |

## CPU checkpoint, 2026-12-17

The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
calls [host C++](../../src/modules/kokkos/src/aerodyn-set-cant-angle/cant_angle.cpp)
once per eligible blade. The CMake source list and the standalone
link lists for SetOutParam, Calc_WriteOutput and VTK include the new
object. The earlier standalone lists for the first two also needed
the existing VTK object. No caller or frozen source changed.

| Gate | Evidence and limits |
|---|---|
| A1–A2 | All 19 global AeroDyn_IO module symbols agree with the pre-cant VTK checkpoint for each ON/OFF object. No public signature edits. |
| A3–A6 | Direct GNU R4 and R8 links, OFF comparison and focused driver output checked. Full DLL and clean CMake integration pending. |
| A7, L1–L4, F1–F5 | Synchronous host setup, no device state. See placement. |
| A8, R1 | [Six CPU suites](results.csv) each passed 403 pairs and 25,531 angle comparisons, maximum bit difference zero. Serial R4, Serial R8 and Fortran OpenMP R8 with four threads. CUDA deferred. |
| R2 | Partial. Serial R8 gcov reached 15/15 executable lines in the original routine and 12/12 in the shim. The original derivative ran 25,531 times. The R8 C++ loop took all six edges. Fortran took 12/16 and 10/14 edges respectively. Untaken edges are on the allocatable array angle assignment. R4 was tested without gcov. |
| R3–R4 | No new default-real constants. [Direct guards](check_cant.cpp) verified both precisions at 3, 4, 17 and 1001 nodes under Linux ASan/UBSan with leak detection disabled. C01 rejected a mutation evaluating every derivative at the middle node. |
| R5 | [Modified helical OLAF deck](replay.csv), three calls per configuration. All 459 angles matched the captured bits. |
| R6–R8, P | Pending system regression, repeated processes, scaled case and timing. No speed claim or device work. |

### Interface investigation

The first trial lost GNU IMPLICIT_PURE. Declaring the C binding
pure restored it. GNU still adds ARRAY_OUTER_DEPENDENCY to
setCantAngle for ON. The raw module comparison flagged this in all
three configurations after numerical comparisons succeeded. The
[API check](run_cant.py) verifies exported names and accepts only
that single added attribute on this procedure after whitespace
normalization. The saved objects passed offline. OFF modules matched
byte for byte. OFF preprocessing matched the previous full module
and the pin from setCantAngle to the module end. Earlier VTK local
declarations differ in layout from the pin.

### Reproduction

Use the Windows GNU toolchain and a fresh destination for each job.
BUILD is an original openfast-pin-r4, openfast-pin-r8 or openfast-pin-omp
Release directory. SAVED is the corresponding build-vtk-port/CONFIG-on
directory containing the renamed pin object and the three previous
host objects. Use one OpenBLAS thread. Run from this test directory.

```sh
python -B run_cant.py "$BUILD" "$SAVED" "$ROOT/pin-$CONFIG" pin
python -B run_cant.py "$BUILD" "$SAVED" "$ROOT/pure-on-$CONFIG" on
python -B run_cant.py "$BUILD" "$SAVED" "$ROOT/pure-off-$CONFIG" off
python -B capture.py "$BUILD" "$SAVED" "$ROOT/pure-on-$CONFIG" "$ROOT/replay-$CONFIG" > "$ROOT/resume-$CONFIG.log"
```

For Serial R8 also use modes control and coverage in pure-control-r8
and pure-coverage-r8. The [caller](l0_cant.f90) compares a renamed
original against each candidate. The [probe](capture.py) removes the
BlCrvAng column from a private copy of ad_HelicalWakeInf_OLAF,
sets TMax to 0.2 s and selects ES26.17E3 text. The pin, instrumented
pin and ON payloads from the Time header onward matched at 0 and
0.1 s. The [replay](replay.f90) uses the captured inputs and expected
angles. This is a modified deck. The stock blade supplies its angles.

The first driver check expected an extra frame. The saved pin outputs
were reused after checking the exact time grid. The original resume
logs record pass on successful comparison and replay. Run
`python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT"` with GNU nm and cpp
on Linux to generate CSVs in a fresh OUT. The audit does not run
simulations. Cost includes Windows approvals and failed attempts.

## Incremental CPU follow-up, 2026-12-17

This section supersedes the initial R2 and integration status above.
The [array caller](array_cant.f90) exercises five additional allocation
states per configuration, without repeating C01–C04. C05 starts
unallocated, C06 has zero extent, C07 is short, C08 is oversized
and C09 has the right extent with lower bound -2. Both procedures
produce bounds 1 through 5 in C05–C08 and retain -2 through 2 in C09.
The quadratic check and the byte comparisons passed for all 15 pairs.

R2 passes for these routines on GNU CPU. In each of Serial R4,
Serial R8 and Fortran OpenMP R8, [gcov](array-coverage.csv) showed
16/16 edges for the pin, 14/14 for the wrapper and 6/6 for the active
C++ loop specialization. The pin derivative, active C ABI entry and
C++ derivative reached every block. Instrumentation used separate
-O0 objects. The previous gap at AeroDyn_IO.f90:2917 was the
allocation logic for the whole-array assignment.

### Link and interface checks

[Incremental links](system_cant.py) used copies of the seventh unit's
archives. Only AeroDyn_IO.f90.obj was replaced and cant_angle.cpp.obj
was added. Both the new R8 binding and the prior node selector were
verified with nm in the AeroDyn drivers, OpenFAST and the DLLs.
The Windows objdump format was incompatible with the saved parser.
The OpenFAST driver and DLL links were retained and the ADI DLL
was linked separately from the same inputs. GNU objdump on Linux
verified all 22 OpenFAST and 12 ADI export ordinals and names against
the previous DLLs. A clean CMake build remains outside this evidence.

### Reproduction of additional checks

Use fresh output paths, retaining the initial fixtures. Run the
following for each CONFIG with the same BUILD and SAVED definitions
as above, one thread for Serial and four for omp.

```sh
python -B run_cant.py "$BUILD" "$SAVED" "$ROOT/array-$CONFIG" array
```

For integration use the previous build-nodes, build-nd5 and
build-vtk/fomp directories beside ROOT. The commands below use the
Windows GNU environment except for exports and check_cpu.py, which
use Linux. Set OMP_NUM_THREADS and OPENBLAS_NUM_THREADS to one for
orchestration. The timing launcher used CPU affinity 0xf. The
[offline audit](check_cpu.py) writes fresh CSVs under OUT.

```sh
python -B system_cant.py "$PRIMARY" "$ROOT" "$ROOT/system" link
python -B system_cant.py "$PRIMARY" "$ROOT" "$ROOT/system" omp
python3 -B system_cant.py "$PRIMARY" "$ROOT" "$ROOT/system" exports
python -B system_cant.py "$PRIMARY" "$ROOT" "$ROOT/system" det
python -B system_cant.py "$PRIMARY" "$ROOT" "$ROOT/system" reg
python -B time_cant.py "$PRIMARY" "$ROOT" "$ROOT/system"
python3 -B check_cpu.py "$PRIMARY" "$ROOT" "$OUT" coverage system timings
```

### R6 and R7 results

[System inventory](cpu-r6.csv). Strict and fast each passed 16 new
cases. The registered aerodyn_utest binary contains neither setCantAngle
nor the new binding. Its bytes and saved passing status were checked
before reuse. All 25 channel payloads per mode matched the previous
nodal build. Strict matched 25/25 pin payloads and fast matched 19/25.
The six existing differences were the two 5MW cases and the native
and Python EllipticalWing and HelicalWake cases. Names and units
matched throughout.

[Process hashes](cpu-r7.csv). Each mode ran in fresh processes with
one, one and four threads. The paired caller generated its inputs
internally and reproduced the saved 204,248-byte R8 angle stream
each time. The shared R7 harness skips copying cases.bin only when
the caller generates its own fixtures. The B1n2 driver reproduced
binary payloads and high precision text within each mode. Across
modes 352 numeric values differed, peak absolute delta 2.274e-13.
B1n2 checks whole-driver reproducibility. It has only two nodes,
so direct angle evidence comes from the paired caller.

### P1 setup calls and P4 whole processes

The [time harness](time_cant.f90) compares the full public procedure
in one GNU R8 OpenMP process. Each size has a warm-up pair and ten
alternating measured pairs with output verification outside the timer.
The 51-node blade comes from the HelicalWake capture. Other sizes use
a smooth synthetic blade. [Raw setup measurements](setup-times.csv)
include the trigonometric functions and array handling.

| Nodes | Pin median ns | ON median ns | Median paired ON/pin |
|---:|---:|---:|---:|
| 3 | 131.28 | 128.67 | 0.9801 |
| 17 | 254.45 | 259.11 | 1.0147 |
| 51 | 481.48 | 536.37 | 1.1113 |
| 101 | 807.88 | 897.27 | 1.1194 |
| 1001 | 7036.60 | 8286.80 | 1.1689 |

The larger initialization calls slowed down. GNU objdump -d on
pure-on-omp/cant_angle.o shows scalar divsd only in ofk_cant_slopes_r8.
The renamed original omp-on/oracle.o contains packed divpd as well as
scalar divsd in setCantAngle. This suggests testing a contiguous
interior loop with separate endpoints. The measurements do not
isolate a single cause. Production code was unchanged in this follow-up.

[Process pairs](driver-pairs.csv) include launch, simulation and output
on four threads, affinity 0xf and one OpenBLAS thread. Both strict
R8 OpenMP drivers reproduced the saved text from the Time header
onward for all 84 runs. Each case used one warm-up pair and 20
alternating measured pairs. P4 passes the 1.10 paired median limit.

| Deck | Pin median ms | ON median ms | Median paired ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| HelicalWake, automatic angles | 122.35 | 119.04 | 0.9751 | 3/20 |
| MultipleHAWT | 412.56 | 408.28 | 0.9784 | 0/20 |

The setup sweep does not establish P2 per-step speed. R8 scaled
validation and CUDA remain open. No GPU time or Slurm jobs.

## SIMD follow-up, 2026-12-17

The [C++ implementation](../../src/modules/kokkos/src/aerodyn-set-cant-angle/cant_angle.cpp)
now evaluates root and tip separately. Interior node i uses the three
stations beginning at i-1, with the same expression and evaluation
point as before. At N=3 the sole interior iteration uses the same
three stations as both endpoints. No alignment, aliasing, floating
point or compiler flag assumptions were added. The Fortran shim is
unchanged. The earlier timing and six-edge loop records above apply
to the first implementation.

### Numerical and interface evidence

* [New ON streams and reused fixtures](simd/results.csv). All 403
  pairs per configuration matched the original saved streams, including
  25,531 angles each. The Fortran candidate objects matched the earlier
  ones byte for byte. The new C++ objects passed the captured three-blade
  replay for each configuration, 459 angles in total. Original and OFF
  suites were reused. C01 caught the updated root-only control at node 1.
* [Allocation checks](simd/array-coverage.csv). Five additional cases
  per configuration exercised 16/16 pin edges, 14/14 Fortran wrapper
  edges and both remaining C++ loop edges. Both endpoints ran on every
  call. The active derivative and entry point reached all gcov blocks.
* GNU objdump -d on the Windows Release object showed packed divps
  and divpd. Linux GCC reported 16-byte vectorization for both types
  with a runtime alias check. ASan and UBSan passed the direct guards
  with leak checks disabled. An additional Linux comparison against
  the saved pre-change source tested N=3 through 259 and offsets 0–7,
  including alternating signed zeros. All 269,336 slopes per precision
  matched bitwise. The local comparison program and baseline snapshot
  are build-cant-simd/compare.cpp and before.cpp.
* The incremental links preserved 22 OpenFAST and 12 ADI exports.
  No new clean CMake build or GPU execution is claimed.

### Timing after splitting the endpoints

[Public procedure](simd/setup-times.csv). Ten alternating pairs per
size after warm-up, same GNU OpenMP configuration as above. Each
ratio uses its own paired pin measurement. The two campaigns ran at
different times. Absolute wall times vary between campaigns.

| Nodes | Earlier ON/pin | New ON/pin | New pin median ns | New ON median ns |
|---:|---:|---:|---:|---:|
| 3 | 0.9801 | 1.0142 | 122.06 | 120.96 |
| 17 | 1.0147 | 0.9941 | 230.57 | 228.14 |
| 51 | 1.1113 | 0.9814 | 464.58 | 457.08 |
| 101 | 1.1194 | 0.9906 | 779.67 | 773.99 |
| 1001 | 1.1689 | 1.0133 | 6780.85 | 6864.75 |

The five paired medians are within 2% of the pin. The large-size
slowdown from the previous campaign was not reproduced with this
loop. This measures initialization only. P2 per-step speed and the
scaled R8 case remain open.

[Whole-process pairs](simd/driver-pairs.csv). Both decks passed P4
with the same thread settings and warm-up protocol. Every timed run
matched the saved text payload. No measured pair exceeded 1.10.

| Deck | Pin median ms | ON median ms | Median paired ON/pin |
|---|---:|---:|---:|
| HelicalWake, automatic angles | 119.23 | 114.13 | 0.9693 |
| MultipleHAWT | 409.75 | 408.28 | 1.0001 |

For a fresh campaign use a separate ROOT beside build-cant.
Reuse pin-r8/angles.bin, replay-omp/input, replay-omp/pin and
replay-CONFIG/trace/cant.bin from build-cant. Run the ON and array
commands above for all three configurations and control for R8.
Link replay.f90 with the same ON objects, module paths and libraries
as the direct caller and run from each copied trace folder. Use the
incremental link, omp, exports, det, timing and reg commands above,
keeping timing separate from regression. The offline checks write
to a new directory. The local Windows launcher is
build-cant-simd/verify.py.

### System results with vectorized objects

[R6](simd/cpu-r6.csv) passed 16 newly linked cases per mode with
the unchanged aerodyn_utest result reused after byte comparison.
All 25 payloads per mode matched the seventh-unit reference already
matched by the pre-SIMD build. Strict matched 25/25 pin payloads,
fast 19/25 with the same six differences as before. The
[R7 hash table](simd/cpu-r7.csv) matched the pre-SIMD table byte
for byte, including all six angle streams and driver payloads.

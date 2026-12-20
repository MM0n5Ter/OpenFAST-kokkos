# AllBldNdOuts_SetParameters · Job 4 unit 7

[Placement](../../notes/aerodyn-all-bld-nd-outs-set-parameters-placement.md).
Pin 12fa3fc, AeroDyn_AllBldNdOuts_IO.f90 1307–1422. Preserve
AllBldNdOuts_SetParameters(InputFileData, p, p_AD, ErrStat, ErrMsg)
with AD_InputFile IN, RotParameterType and AD_ParameterType INOUT,
integer(IntKi) status and caller-length character message OUT.
Class B applies to defined outputs including used IDs in order,
counts, allocation state, selected channel fields and message padding.

| Probe | Required behavior |
|---|---|
| S01 | Mixed-case ALL, zero-length and 1001-node arrays. IDs start at one. |
| S02 | TIP selects the physical end. ROOT selects the first node. |
| S03 | Full, extra, quoted and repeated numeric entries preserve order and duplicates. |
| S04 | Short malformed suffix, null field, explicit sentinel, slash and complete sentinel lists follow the GNU pin's IOSTAT behavior. |
| S05 | Reject zero, negative and oversized IDs. Preserve the active count on failure. |
| S06 | Skip parsing for nonpositive blade requests. Clamping warns unless the downstream helper resets status. |
| S07 | Combine clamp and range diagnostics at message lengths 0, 1, 45, 256 and 8196. |
| S08 | Blank, invalid and preallocated input paths preserve the two seeded later counts. |
| S09 | Seeds 1 and 7, 200 cases each, vary dimensions, spelling, ID bounds and sentinel placement. |

The [caller](l0_nodes.f90) uses fresh rotor state for each side. Only
the defined prefix is compared. The [generator](run_nodes.py) predicts
counts, IDs, channel metadata and padded diagnostics independently.
Pin-only runs reuse both prior original objects from build-selection.

## Implementation and API

The [shim](../../src/modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90)
keeps the original Fortran API, formatted reads, uppercase conversion,
allocation, warning and fatal messages, total-count logic and channel
selection. TIP and ROOT remain scalar assignments. The two [host C++
functions](../../src/modules/kokkos/src/aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp)
share the existing nodal translation unit. ALL fills 1 through N.
Numeric validation scans the array once. It must continue past an
invalid ID to determine the count when a later sentinel ends the list.
The shim passes the exact integer representation of WrongNo and a flag
derived from the final READ's IOSTAT. Zero-sized inputs skip C calls.

The pin assumes at least one physical node for TIP and ROOT. No zero
node test was attempted for those two paths. The zero-sized ALL test
is defined. Partial and malformed reads characterize this GNU runtime.
The Fortran reader remains authoritative on other toolchains.

| Gates | CPU evidence |
|---|---|
| A1–A3 | Four nodal module symbols and byte-identical .mod files versus the previous unit for each of six builds. Incremental DLL links matched 12 ADI and 22 OpenFAST exports. Changes are scoped to the public routine's implementation, its C++ translation unit, tests and records. Older edits remain in the tree. |
| A4–A6 | Full-precision focused driver headers and units were preserved. OFF normalized preprocessed code matched all 1,314 nonblank non-comment lines of the original module. R4 linked. Two turbines executed in MultipleHAWT. |
| A7, L1–L4 | No device-owned state. Host setup only. |
| A8, R1 | CPU checks passed. CUDA deferred. |
| R2 | Partial. All executable lines of the pin and ON routine were reached. Compiler branches remain open as detailed below. |
| R3, R4 | Sentinel and one-based bounds checked in R4 and R8. No floating-point kernel. Guarded buffers and retained allocations checked. |
| F1–F5 | Local scan combination only. The unmodified original procedure remains available with OPENFAST_KOKKOS disabled. |

## A. Agreement with the frozen implementation

[Direct results](results.csv) include three original self-comparisons
and six new ON/OFF comparisons. Each used 31 fixed and 400 generated
inputs. Every 162,006-byte stream matched the independent predictions.
The serial R8 negative controls changed only isolated pin copies.
All reached the intended comparison failure.

| Mutation | First failing fixture | Field |
|---|---|---|
| Start ALL at zero | S01_all | nodes |
| Scan for a sentinel after a successful read | S04_full_sentinel | diagnostic |
| Count the sentinel in the selected prefix | S03_quoted | diagnostic |
| Accept zero | S05_low | diagnostic |
| Reject the last node | S03_full | diagnostic |

S04 distinguishes the identical text `1 -9999 3` with capacity six
and three. At six the incomplete read selects only ID 1. At three
the complete read preserves the full count and fails the range check.
The slash test terminates the READ successfully. Sentinel-filled
remaining entries then fail the range check. The new caller seeds
the downstream counts with 77 and 88 to detect premature changes.

### Coverage and memory

[Instrumented checks](review_nodes.py) used -O0 and gcov on Serial R8
with bounds checks enabled in the Fortran overlay. The dump matched
Release. The pin reached 53/53 executable lines and 54/64 compiler
edges. The bounds-instrumented wrapper reached 48/48 lines and 58/76
edges. The pin's remaining edges occur at 1329, 1336, 1344, 1383,
1397, 1399 and 1418. Comparing the identical renamed source and edge
map saved in build-selection/review/coverage shows that the prior
selector campaign also took the downstream error return at 1418.
This gives 55/64 across both pin campaigns. The earlier case does
not add coverage to the new implementation.

Both C++ functions reached every block and all 14 branch edges.
There were two positive ALL calls and 422 numeric calls. The separate
[Linux ABI test](check_nodes.cpp) passed 100,001 one-based entries
and 1,024 ordered triples and read-status combinations, including
INT_MIN, INT_MAX and an invalid ID before a sentinel. GCC ASan and
UBSan were enabled, with leak checking disabled. No allocation occurs
in either function.

### R5 and timing

The original stock B1n2 OLAF setup capture in build-selection/olaf-r8
was reused. The Serial R8 ON call reproduced all 8,942 result bytes
for 12 channels, two selected nodes and 24 outputs. The capture uses
ALL. Numeric-list evidence comes from the differential suite.

[Setup timing](setup-times.csv) uses the same captured input in a
GNU OpenMP R8 harness with four threads configured. One warm-up pair
precedes ten alternating pairs of 50,000 public calls. The median
was 4,652 ns for the pin and 4,465 ns for ON. This includes parsing,
allocation, channel selection, result checks and deallocation. It
does not isolate the loop cost or establish a per-step gain.

### Focused driver integration

The earlier mixed-spelling decks were used with fresh OpenMP R8
incremental driver links. Both modes reproduced the previous
header-build results in all four files, excluding timestamp preambles.
The strict driver matched the pin on B1n2, both MultipleHAWT files
and fixed MHK. Fast B1n2 still differed from the pin. Headers and
units matched in both modes.

### B. Reproducibility

[The R7 streams](cpu-r7.csv) were generated by separate processes
using 1, 1 and 4 threads per mode. The paired caller was linked to
the updated archives for this check. Each fresh L0 stream matched
the original. The B1n2 driver also reproduced both binary and
ES26.17E3 text output within each mode. No scaled R8 claim follows.

### R6 and P4

[System results](cpu-r6.csv) cover incremental Serial R8 links from
build-nd5. No fresh full CMake build was performed. Each mode passed
16 newly executed cases and reused the unchanged aerodyn_utest.
All 25 payloads per mode matched the corresponding build-headers
results. Strict matched 25/25 pin payloads and fast matched 19/25.
Names and units matched throughout. The separate R7 B1n2 text
comparison across modes found 352 different values with maximum
absolute difference 2.274e-13.

[Strict driver timings](driver-pairs.csv) include process launch,
simulation and file output. Four OpenMP threads and one OpenBLAS
thread ran after system checks. All 84 runs matched saved pin output.
Each deck had one warm-up pair and 20 alternating measured pairs.

| Deck | Pin median ms | ON median ms | Median paired ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| B1n2 OLAF | 227.26 | 253.91 | 1.0451 | 6/20 |
| MultipleHAWT | 492.25 | 485.34 | 0.9855 | 4/20 |

Both paired medians pass P4. Dividing the separate medians for B1n2
would exceed 1.10. Variability limits speed conclusions. P2 lacks
a per-step size sweep. Device checks P3, P5 and P6 do not apply
to this host work. No Slurm jobs or GPU hours were used.

### Reproduction from saved inputs

Run in the Windows GNU environment with the pinned toolchain and
the fifth unit's build directories. Use a fresh ROOT beside
build-selection (SEL). BUILDS is the parent of openfast-pin-r4,
openfast-pin-r8 and openfast-pin-omp. PRIMARY is the original
OpenFAST-kokkos checkout. FULL is build-nd5, VTK is build-vtk.
HEADERS and SELECTOR are the sixth and fifth unit test directories.
Use absolute paths. The commands below use shell variable notation.

For each CONFIG in r4, r8 and omp, use one thread for Serial and
four for omp. Keep OPENBLAS_NUM_THREADS=1 and OFK_MODE=strict.
Set BUILD to the corresponding openfast-pin directory. Add
`--controls` to the pin command only for r8.

```sh
python run_nodes.py "$BUILD" "$SEL/$CONFIG" "$ROOT/pin-$CONFIG"
python run_nodes.py "$BUILD" "$SEL/$CONFIG" "$ROOT/on-$CONFIG" --overlay on
python run_nodes.py "$BUILD" "$SEL/$CONFIG" "$ROOT/off-$CONFIG" --overlay off
```

Restore OMP_NUM_THREADS=1 for the orchestration commands.
PRIOR is build-headers. Use a fresh output directory OUT for CSVs.
The timing step inherits CPU affinity mask 0xf on Windows.

```sh
python review_nodes.py coverage "$BUILDS" "$ROOT"
python review_nodes.py replay "$BUILDS" "$ROOT"
python review_nodes.py time "$BUILDS" "$ROOT"
python "$HEADERS/check_drivers.py" "$ROOT" "$SEL/review" "$VTK/fomp" "$FULL" "$ROOT/drivers"
mkdir "$ROOT/r8"
cp "$ROOT/pin-r8/cases.bin" "$ROOT/pin-r8/nodes.bin" "$ROOT/r8/"
python "$HEADERS/system_headers.py" "$PRIMARY" "$FULL" "$SEL" "$ROOT" "$ROOT/system" --nodes
python "$SELECTOR/time_decks.py" "$SEL/review" "$PRIMARY/build-nodal-gpin" "$ROOT/timing" --driver-build "$ROOT/drivers/fomp"
python check_nodes.py "$ROOT" "$PRIOR" "$PRIMARY/build-bemt-full-resume" "$OUT/results.csv"
python "$SELECTOR/check_system.py" "$PRIMARY/build-bemt-full-resume" "$PRIOR/system" "$ROOT/system" "$OUT/cpu-r6.csv" --dump nodes.bin
```

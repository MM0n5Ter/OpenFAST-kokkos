# AeroDyn SetOutParam

Analysis at overlay `6f3e066` against pin `12fa3fc`
(`AeroDyn_IO.f90:2318–2603`). Host initialization with class B exact
field and diagnostic comparisons. The [contract and case matrix](../../notes/aerodyn-setoutparam-placement.md)
define the L0 and integration gates.

## Original versus renamed original on 2026-12-11

The pinned implementation was linked from each original build archive.
The oracle was compiled from a module-renamed copy of the frozen file.
The first run used Serial R8 with bounds checking and independent
expected-value assertions. All cases passed before the Release runs.
There is no production port of this routine at this checkpoint.

| L0 group | Serial R4 | Serial R8 | OpenMP R8 |
| --- | --- | --- | --- |
| empty_time_slot | PASS | PASS | PASS |
| ordered_aliases_duplicates | PASS | PASS | PASS |
| case_sign_and_width | PASS | PASS | PASS |
| tower_influence_mask | PASS | PASS | PASS |
| dbemt_mask | PASS | PASS | PASS |
| mhk_drag_matrix | PASS | PASS | PASS |
| tower_node_bounds | PASS | PASS | PASS |
| blade_and_node_bounds | PASS | PASS | PASS |
| disabled_vs_unknown | PASS | PASS | PASS |
| prefix_only_count | PASS | PASS | PASS |
| allocation_and_isolation | PASS | PASS | PASS |
| generated_table_sweep | PASS | PASS | PASS |
| seeded_mixed_lists, seeds 1 and 7 | PASS | PASS | PASS |

Each configuration evaluated 447 paired fixtures, including six
1,606-entry table sweeps and 200 mixed fixtures per seed. The exact
checks cover the formatted diagnostic, output bounds and all four
fields of each slot. Tests also check the input list, the nine rotor
configuration inputs, and initialized sentinels in p_AD. The latter
covers the populated parent scalars, rotor entries and pointer and
allocation status. It does not serialize unrelated nested components.
The OpenMP build ran with four threads configured. SetOutParam is called
serially.

### Coverage and gaps

The Debug R8 renamed oracle with bounds checking executed **195/195**
instrumented source lines in SetOutParam. Observed application paths
include both outcomes of the feature masks, zero and nonzero loop
counts, known/enabled, known/disabled and unknown requests, and the
preallocated-array error. The diagnostic run recorded 11,807 known and
389 unknown lookup requests.

GNU gcov recorded **813/1,364 branch directions taken** for this
routine. The count includes generated bounds checks, array lowering,
and allocation/error handling. It is distinct from the source-line
result. Deliberate allocator exhaustion and out-of-contract counts
were excluded. The preallocated array exercises the source-level
allocation failure handler. Lookup behavior is checked through the
shared NWTC helper. Its internals are outside this instrumented
module, and the exact-hit M-leading branch is unreachable with this
AeroDyn channel table. VTK, ADI and the separate all-blade-node selector
are outside this L0.

### Reproduction

Use the original GNU pin builds, Python and the matching OpenBLAS
runtime on PATH. Use a fresh destination. With OpenMP set
OMP_NUM_THREADS=4. The current launcher uses the GNU/Windows archive
layout and executable suffix.

```sh
python tests/aerodyn-setoutparam/run_l0.py ../openfast-pin-r8 build-setoutparam/oracle --coverage
python tests/aerodyn-setoutparam/check_coverage.py build-setoutparam/oracle/AeroDyn_IO_ref.f90.gcov
python tests/aerodyn-setoutparam/run_l0.py ../openfast-pin-r4 build-setoutparam/r4
python tests/aerodyn-setoutparam/run_l0.py ../openfast-pin-r8 build-setoutparam/r8
python tests/aerodyn-setoutparam/run_l0.py ../openfast-pin-omp build-setoutparam/omp
```

The final coverage report is in `build-setoutparam/coverage`.
The Release logs are `build-setoutparam/{r4,r8,omp}.log`.

Five Serial R8 negative controls compiled disposable modified copies
using the same harness. The tower mask, sign, index, units and severity
mutations all failed in the expected L0 group. Logs and the mutation
driver used for this run are under `build-setoutparam/mut-*.log` and
`build-setoutparam/mutate.py`.

## Host C++ selector

The overlay preserves `SetOutParam(OutList, p, p_AD, ErrStat, ErrMsg)`.
With OPENFAST_KOKKOS enabled, one C call resolves the fixed-width
names and signs and classifies known disabled and unknown entries.
The Fortran caller supplies the generated name and index tables and
the original configuration mask. The C++ code returns positive
one-based table slots, zero for disabled and -1 for unknown.
The mask has a zero lower bound and is indexed by the generated
output indices. Fortran owns allocation, units, names and diagnostics.
No generated parameters or other output routines changed.

| Release configuration | ON versus pin | OFF versus pin |
| --- | --- | --- |
| Serial R4 | 448/448 exact | 448/448 exact |
| Serial R8 | 448/448 exact | 448/448 exact |
| OpenMP R8 | 448/448 exact | 448/448 exact |

All 13 groups pass in each run. The new fixture passes a strided
character slice with an unused tail and checks adjacent sentinels.
The additional instrumented Serial R8 run passes with bounds checks.
Its C++ source coverage is 52/52 executable lines and 36/38 branch
directions. The short-string padding alternative cannot occur with
the passed 20/19 widths and a single optional prefix. The fixtures
do not take the greater-than-z byte branch of ASCII conversion.
Original mask coverage and error-path exclusions remain as above.

For R8 the original, ON and OFF AeroDyn_IO objects have the same
102 defined global symbols. The OFF object refers to the original
NWTC lookup. The ON object refers to the new C++ symbol. Nonblank
preprocessed OFF lines match the frozen file exactly.

```sh
python tests/aerodyn-setoutparam/run_l0.py ../openfast-pin-r8 build-setoutparam/final-r8-on --overlay on
python tests/aerodyn-setoutparam/run_l0.py ../openfast-pin-r8 build-setoutparam/final-r8-off --overlay off
```

Use the same commands with r4 or omp and separate destinations.
Append --coverage for an instrumented run. Logs from this pass are
in `build-setoutparam/final-*.log`.

A fresh OpenMP R8 CMake overlay build linked `aerodyn_driver` using
Kokkos 5.3.0 and the new selector. The actual driver initialized and
ran `ad_BAR_SineMotion` against the corresponding pin driver with four
threads. The packed header and payload matched after excluding the
generated description. Configuration, build and smoke logs are under
`build-setoutparam/integration-*`.

### Targeted integration follow-up

All comparisons below use Release R8 with four OpenMP threads and
the same toolchain on the unmodified pin. Packed binary comparison
excludes the generated description.

| Check | Result |
| --- | --- |
| ON BAR SineMotion with nodal channels and initialization surfaces and lines | One packed output matches; all 20 VTK file paths and complete file bytes match. |
| ON 5MW GSPotent | Packed header and payload match. |
| ON MultipleHAWT | Both turbine headers and payloads match. |
| ON B1n2 OLAF | Packed header and payload match; 61 relative VTK paths agree. The OLAF VTK file contents were not compared. |
| ON BAR with DBEMT disabled and DBEMTau1 requested | Drivers succeed. Both packed files match and contain the channel with the INVALID unit. |
| ON BAR with an unknown channel followed by DBEMTau1 | Both drivers fail initialization with the same unknown-channel diagnostic and leave no binary output. |
| OFF build, BAR SineMotion and MultipleHAWT | Fresh standalone driver builds without Kokkos. The three packed outputs match. All 20 BAR initialization VTK files match byte for byte. |
| ON ADI C binding | Shared library builds; all 12 exported names and ordinals match. The unchanged MHK Python driver passes its stored added-mass check on both DLLs. The 21 printed samples, channel headers and final per-node added-mass file match. |

The OFF and ON build logs, driver tests and Python logs are under
`build-setoutparam/integration-*`, `build-setoutparam/checks-*` and
`build-setoutparam/selector-driver-cases-verified`. The local
`run-integration-checks.py` and `check-driver-errors.py` under that
build root generated the comparisons. The tests exercise the
selector through the existing output, VTK and C-binding paths.
Full Phase 3 regression, general C API lifecycle and all VTK modes
remain outside this targeted follow-up.

### Small-case CPU check

Run `tests/bemt/stock_timing.py` with eight measured alternating
pairs per case, one discarded warmup pair, four OpenMP threads and
one OpenBLAS thread. Each run also compares the packed output. The
median paired wall ratios (ON/pin) were 0.9895 for BAR SineMotion,
0.9681 for MultipleHAWT and 0.9705 for 5MW GSPotent. All three
sampled cases satisfy the P4 limit of 1.10. These are driver timings
for the whole overlay on three decks. They do not measure an isolated
SetOutParam speedup. The raw data are in
`build-setoutparam/p4/timing.csv`.

### Full Phase 3 regression on 2026-12-11

Ran all 209 registered CTests on the unchanged `12fa3fc` pin and
the current overlay based on `6f3e066`, including SetOutParam.
Both builds used the same prepared pin source and r-test `dfb039d`,
GNU 16.2.0, Release R8, Fortran OpenMP OFF and one OpenBLAS thread.
The overlay used Kokkos 5.3.0 Serial. CTest used six workers per
build. Both AeroDyn unit tests passed on both builds.

| Evidence | Pin passed / failed | Overlay passed / failed | New failures |
| --- | --- | --- | --- |
| Initial CTest, all 209 pairs | 185 / 24 | 184 / 25 | 1, md_VIV |
| With matched targeted follow-ups | 199 / 10 | 199 / 10 | 0 remaining |

The first-pass `md_VIV` MoorDyn driver on the overlay reported
a NaN at simulation startup. The pin passed. Both standalone
drivers then finished normally with fresh copies of the same
inputs in separate clean directories. Both fresh outputs passed
the original MoorDyn regression comparator at the registered
tolerances. The MoorDyn implementation and driver objects match
byte for byte between builds. The standalone executable has no
SetOutParam reference. The initial asymmetry was not reproduced.
Keep the first-pass result in the record.

The same 14 of 16 Python import failures passed on each side when
rerun with the paired dependency environment. The remaining 10
shared failures are four stored-reference comparison differences,
the InflowWind and SeaState Python comparators, the two Windows
unit tests, `openfast_io_library` and `openfast_driver_stderr`.
For the first four, the pin and overlay outputs match each other
after excluding the binary description, linearization preamble or
SubDyn generation timestamp as applicable. The two Python
comparators reject ragged arrays on both sides. Their fresh
numeric output files match line for line after the timestamp
header. These shared failures remain recorded.

The [209-case results table](phase3-results.csv) records the initial
and verified outcomes side by side. Raw JUnit reports and console
logs are local under `build-setoutparam-phase3`. The same directory
contains Python retry exit codes and the first and clean-retry
MoorDyn logs and comparator results.
Use `compare_rtest.py` in this test unit to regenerate the raw
comparison. It exits 1 for this raw report because md_VIV changed.

# AllBldNdOuts_InitOut · Job 4 unit 6

2026-12-16 · [Host placement and audit](../../notes/aerodyn-all-bld-nd-outs-init-out-placement.md).
CPU port and incremental system verification complete. CUDA and scaled
validation remain deferred. The frozen and candidate results are separated below.

## Contract

AeroDyn_AllBldNdOuts_IO.f90 208–263 on 12fa3fc exports
AllBldNdOuts_InitOut(InitOut, p, InputFileData, ErrStat, ErrMsg).
Keep RotInitOutputType INOUT, RotParameterType and RotInputFile IN,
integer(IntKi) status and caller-length character message OUT. Preserve
the unused input file argument. Class B covers exact fixed-width names,
units, status, padded message, array bounds, guards and unchanged inputs.
The caller owns all arrays. Only the selected slice is overwritten.

## Frozen CPU fixtures

[Generator and independent predictions](run_headers.py) and
[Fortran caller](l0_headers.f90). The previous selector campaign already
compiled two original modules per configuration. Reuse the saved pin
self-test objects, with one module renamed. The caller uses -O0 and
-fcheck=all. The Release objects retain their original optimization.
A separate Python model decodes each slot with divmod, applies I3.3
and 20-character assignment, and compares the entire stream including
guards. No previous selector or writer suite is rerun.

| ID | Observation checked |
|---|---|
| H01 | Two blades, mixed spelling, aliases, disabled FbN with INVALID units, duplicate and reordered node IDs, ordinary and acoustic offsets, lower bound −1 and protected tail. Node changes fastest. |
| H02 | Twelve synthetic blades, zero offsets, exact output extent. Preserve leading blanks, blank names, two-digit blades and 20-byte units. Clip the concatenated header to 20 bytes. |
| H03 | Node 999 prints 999. Nodes 1000 and 1001 print three asterisks. Continue populating outputs after Severe. |
| H04 | NumBlNds=1000 with only node 1 selected still reports Severe. Message lengths 0, 1, 21, 87 and 8196. |
| H05 | Empty channel, node or blade dimensions. Leave output guards intact. With no output allocation and 1000 total nodes still report Severe. |
| H06 | Direct-call node IDs 0, −1 and 1000 on a 100-node rotor print 000, ***, *** without a total-count warning. These are synthetic inputs outside normal node selection. |
| H07 | Seeds 1 and 7, 200 cases each. Vary offsets, lower bounds, message length, blades, ordered lists and channel selections. |

For an independent consumer check, the earlier selector N10 probe
matched names, units and numerical values for 12 slots in both modules.
The candidate runs below also exercise this probe directly.

## Frozen results

[Recorded stream hashes](pin-results.csv) cover GNU 16.2 Release Serial
R4, Serial R8 and Fortran OpenMP R8 at four threads. Each passed 412
pairs (12 fixed and 400 generated), totaling 19,219 populated slots
per configuration. The 1,723,007-byte streams are identical across
configurations. These results measure original behavior only.

Six R8 mutations each failed the paired comparison on H01. Removing
the acoustic offset, substituting the loop index for the selected ID,
removing leading zeroes and swapping blade and channel loops changed
headers. Skipping disabled units changed units. Warning at 999 instead
of above 999 changed diagnostics. Each mutation compiled and reached
a field-specific failure. The original sources and objects stayed intact.

## Frozen reproduction

Use Windows Python with GNU tools and git.exe on PATH. BUILD is the
matching Release pin build. SAVED is build-selection/r4, r8 or omp.
Use a new OUT for each run and add --controls only for Serial R8.

```sh
python run_headers.py "$BUILD" "$SAVED" "$OUT"
```

Local inputs, dumps and logs are under build-headers. Cost label
nodal-header-oracle covers the pre-port work.

## Host implementation

The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90)
retains the public signature, status reset, total-node warning, offset
and original OFF loop. ON returns after the warning if any dimension
is empty. Each channel passes two fixed-width source fields and the
exact contiguous slices for the selected blades and nodes. No C++
code receives a Fortran derived type. The [host fill](../../src/modules/kokkos/src/aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp)
formats the blade index once per blade per channel, emits three node
digits or three asterisks and copies the clipped name and full units.
It uses no heap storage, device allocation or persistent scratch. Its
translation unit was already linked by ofk_kernels.cmake.

### API and direct comparison

- A1/A3 passed for four nodal module symbols in six direct builds and
  the 12 ADI and 22 OpenFAST DLL exports in incremental R8 links.
  The ON .mod files differ from the previous selector build. The sole
  token change after decompression and whitespace normalization is the
  GNU ARRAY_OUTER_DEPENDENCY attribute on AllBldNdOuts_InitOut. Dummy
  arguments are unchanged. Existing compiled callers linked successfully.
- A2 is scoped to the two production files above, tests and records.
  The worktree includes previous units. A5 OFF preprocessing matched
  all 1,314 nonblank, non-comment lines after trimming trailing spaces.
  All three OFF .mod files matched their original counterparts byte for
  byte. Serial R4 compiled and linked. No raw object identity claim.
- R1 CPU and R4 passed. [ON and OFF results](overlay-results.csv)
  were checked against both the independent byte model and saved input
  and output streams. Each of the six suites passed 412 pairs with
  19,219 populated slots. Each also ran the original selector's N10
  caller with just the downstream fixture, covering 12 slots and guards.
  R3 has no real-kind thresholds in the header path.
- R2 is partial. In Serial R8 the [coverage run](run_capture.py) used
  -O0 and gcov on both Fortran modules and the new C++ function, with
  bounds checking on the overlay. The stream matched Release. The pin
  warning fired 97 times in 412 calls. The pin function reached 93%
  block coverage, including all explicit loop and warning outcomes.
  The bounds-instrumented Fortran wrapper reached 65% of compiler
  blocks. All C++ fill blocks and eight branch edges were exercised,
  including 598 overflow slots across 1,592 calls. A separate Linux
  [ASan/UBSan buffer check](check_buffers.cpp) passed 13,000 records
  with guarded destinations and non-terminated inputs. The sandbox
  blocked LeakSanitizer's exit check in the first attempt. The final
  test completed outside that sandbox with leak detection enabled.

### R5 and P1

The [capture routine](run_capture.py) placed probes around AeroDyn.f90
line 144 in a build copy of 12fa3fc. Stock B1n2 OLAF and MultipleHAWT
produced three calls on GNU OpenMP R8. The [paired replay](l0b_headers.f90)
restored selected node IDs, channel records and the existing output
prefix. The reference and ON public routines matched the captured
status, entire message, headers and units, including 15 preceding slots
on each MultipleHAWT rotor. The unused RotInputFile remains default
initialized. A6 includes both rotors and the integrated four-rotor case.

[Ten paired batches per call](header-times.csv) followed one validation
call per implementation. The order alternates. The timer covers repeated
fills into preallocated arrays and status checks. Each batch ends with
a full comparison outside the timer. The reported medians apply to this
Windows GNU runtime, including the pin's internal formatted writes.

| Capture | Nodal slots | Reps per batch | Pin µs/call | ON µs/call |
|---|---:|---:|---:|---:|
| B1n2 | 24 | 8333 | 299.636 | 0.239 |
| MultipleHAWT 1 | 390 | 512 | 5007.953 | 2.512 |
| MultipleHAWT 2 | 390 | 512 | 4953.194 | 2.501 |

### A. Agreement with the Fortran baseline

The [focused drivers](check_drivers.py) reuse the three modified decks
from the selector review. The strict payloads from the Time header onward
matched the pin for B1n2, both MultipleHAWT files and fixed MHK. The
fast B1n2 output differs from the pin as before. All eight files matched
their corresponding selector-build mode. All names and units matched.

The [system runner](system_headers.py) used build-nd5's Ninja commands
and CTest registration. Copied archives received the current Fortran
module, nodal C++ object and lookup object. The two newly linked drivers
and both DLLs were checked for ofk_nodal_headers. These are incremental
links. The full build of the previous unit remains intact.

[R6 results](cpu-r6.csv) cover 16 newly run regression cases per mode.
The seventeenth entry, aerodyn_utest, reused each prior passing status
after comparing executable bytes and checking absence of the new binding.
A4 passed in the tested outputs. Strict matched 25/25 selected pin files,
fast matched 19/25. Both matched all 25 previous same-mode files. Binary
comparisons exclude the description, ADI text excludes the timestamp
line and VTK files use every byte. The six historical fast differences
are in the two 5MW and four native/Python wing and wake simulations.

### B. Reproducibility

[R7](cpu-r7.csv) passed at 1, 1 and 4 threads in each mode. Each process
linked to the updated archives produced the same 1,723,007-byte L0
stream. Both binary and high-precision B1n2 outputs matched within mode.
Across modes the binary payload matched but 352 text values differed,
with a peak absolute difference of 2.274e-13. This does not establish
R8 on the scaled case.

### P4 and remaining scope

[Whole-process measurements](driver-pairs.csv) used the prior pin OpenMP
driver and the updated incremental Fortran OpenMP ON driver in strict
mode. Four threads, affinity 0xf, one OpenBLAS thread. One warm-up
pair and 20 measured pairs per modified deck ran after R6 and R7.
The timer includes process startup, simulation and output writes. All
84 runs terminated normally and matched the saved pin text. Median
paired ratios are computed separately from each executable's median.

| Deck | Pin ms | ON ms | Median ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| B1n2 OLAF | 256.65 | 247.00 | 0.9314 | 2/20 |
| MultipleHAWT | 525.51 | 522.21 | 0.9653 | 3/20 |

P4 passes by paired median on these two decks. P2 has no full per-step
size sweep. A7, P3, P5 and P6 device checks do not apply to this host
fill. L1–L4 and F1–F5 are in the placement note. A8 and R1 CUDA are
deferred. R2 and R8 limitations remain. No Slurm jobs or GPU hours.
Cost label nodal-header-port covers this continuation, including Windows
approval waits. Token counts, API-equivalent USD and active hours were
unavailable. No gate.sh runs or changes to the equivalence class.

## Candidate reproduction

Use Windows Python and the paths above. HEADERS is a fresh build-headers
sibling of the existing build-selection directory SEL. Keep the frozen
header streams under HEADERS/r4, r8 and omp for the R7 comparison.
For each matching BUILD, SAVED and CONFIG, use a new directory for each
MODE (on or off). FULL is build-nd5. PRIMARY contains the archived pin
builds. The final offline check also works under WSL with local paths.

```sh
python run_headers.py "$BUILD" "$SAVED" "$HEADERS/$MODE-$CONFIG" --overlay "$MODE"
python check_drivers.py "$HEADERS" "$SEL/review" "$VTK/fomp" "$FULL" "$HEADERS/drivers"
OMP_NUM_THREADS=1 python run_capture.py coverage "$R8" "$HEADERS" "$HEADERS/coverage"
OMP_NUM_THREADS=4 python run_capture.py capture "$OMP" "$HEADERS" "$HEADERS/capture"
python system_headers.py "$PRIMARY" "$FULL" "$SEL" "$HEADERS" "$HEADERS/system"
python ../aerodyn-bld-nd-outs-set-out-param/time_decks.py "$SEL/review" "$PRIMARY/build-nodal-gpin" "$HEADERS/timing" --driver-build "$HEADERS/drivers/fomp"
python ../aerodyn-bld-nd-outs-set-out-param/check_system.py "$PRIMARY/build-bemt-full-resume" "$SEL/system" "$HEADERS/system" "$HEADERS/r6.csv" --dump headers.bin
```

For the timing command use affinity 0xf. Local logs under build-headers
include on-*, off-*, coverage, capture, drivers, system and timing.

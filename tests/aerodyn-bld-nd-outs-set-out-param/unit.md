# AeroDyn nodal output channel selection

Job 4 · CPU L0, R6, R7 and two small-case timing checks complete, 2026-12-16.
[Gate summary and R2 follow-up](gates.md) · [Placement and source inventory](../../notes/aerodyn-bld-nd-outs-set-out-param-placement.md)

## Contract

Use the public AllBldNdOuts_SetParameters(InputFileData, p, p_AD,
ErrStat, ErrMsg) at AeroDyn_AllBldNdOuts_IO.f90:1307–1422 to exercise
private BldNdOuts_SetOutParam(BldNd_OutList, p, p_AD, ErrStat, ErrMsg)
at 1437–1660 on 12fa3fc. Keep BldNd_OutList(:) CHARACTER(ChanLen) IN,
both records INOUT, status and caller-length message OUT. Preserve
private visibility and the public caller. Limit production
changes to the lookup, with allocation and error handling in Fortran.
The ON build delegates fixed-width lookup to C++ on the host.

## Completed static audit

Run the command with the pin file followed by the local overlay file.

```sh
python3 audit_table.py "$PIN/modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90" \
  "$REPO/src/modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90"
```

The [audit](audit_table.py) found identical sorted names, resolved
numeric IDs and units. All 169 rows cover 156 IDs. Thirteen additional
spellings include CM/CMA and CN/CXA. This establishes table consistency
only. It does not check executable behavior.

## L0 design

Use a renamed pin module sharing the existing types. Start with two
independent pin instances. First compare positive and negative valid,
disabled and missing requests in one ordered list (N02–N04). Require
nonempty records. For class B compare every defined integer, sign,
fixed-width name and unit including blanks, full message and status,
bounds, allocation state and unchanged inputs. Exclude uninitialized
node-array tails from value claims. No edits to the frozen pin.

| ID | Probe | Expected observation to verify |
|---|---|---|
| N01 | All 169 names, mixed case, aliases, duplicates, last entry, list longer than count | Table row and numeric ID remain distinct. Read only the requested prefix. |
| N02 | MM, mM, MAlpha, -Alpha, _Alpha, blank and leading spaces | Full M-name has priority. A negative match raises Severe, removes one character and resets the valid sign to +1. |
| N03 | Disabled and negative disabled, including FBN/FBXA with MHK_None | Keep name handling and Severe before setting ID and sign to zero and units to INVALID. |
| N04 | Unknown and negative unknown interleaved with valid names, long and short messages | Severe before Fatal where appropriate. Keep the remaining iterations, ordered diagnostics and truncation. |
| N05 | MHK on/off, FVW, BEMT, other wake mode, UA on/off | Cover all independent masks at 1548–1607, including UA disabled by FVW. |
| N06 | Zero/negative/excess blades, zero channels, valid list after clamp | Check skipped allocation and whether a warning is cleared at 1541–1542. |
| N07 | ALL, TIP, ROOT, quoted numeric subset, bad node, empty input | Preserve parent early returns, numeric order, duplicates and the used prefix only. |
| N08 | Preallocated output with independent fresh node storage, two rotors interleaved | Observe allocation error and retention, no cross-instance writes. Separate parent allocation failure. |
| N09 | 19/20 character boundaries, padded names, sign prefixes, strided section via test-only wrapper | No byte over-read. Verify original request spelling and unchanged guards. |
| N10 | Public InitOut and writer with ordinary and AA offsets and invalid IDs | Match header/units, zero channels, prefix and suffix guards in channel/blade/node order. |

Pin self-comparison and mutation results are recorded below. The first positive real-deck capture is recorded below. Track API, R6/R7, CPU setup and small
case cost separately. Device placement and fusion are out of scope.
Cost is recorded with the shared Job 4 inventory session.

## Frozen CPU oracle and sensitivity · 2026-12-16

[Observed counts and dump hashes](pin-results.csv) come from the original
GNU 16.2 Release builds of 12fa3fc, r-test data unused. No overlay source
participated in the reference runs. Only the module name changes on
one side. The [launcher](run_selection.py) reuses build_parts from the
adjacent nodal writer test to read flags and libraries and verifies
both public definitions with nm. The [Fortran caller](l0_selection.f90)
uses -O0 -fcheck=all, each public module uses -O3 -ffp-contract=off.
The Release modules themselves are not bounds-instrumented.

| Configuration | Public pairs | Input requests | None / Warn / Severe / Fatal | Dump bytes |
|---|---:|---:|---:|---:|
| Serial R4 | 436 | 6,341 | 28 / 1 / 365 / 42 | 3,867,830 |
| Serial R8 | 436 | 6,341 | 28 / 1 / 365 / 42 | 3,867,830 |
| Fortran OpenMP R8, four threads | 436 | 6,341 | 28 / 1 / 365 / 42 | 3,867,830 |

Each public suite has 36 fixed pairs and 200 generated pairs per seed
(1 and 7). The request count includes input lists skipped by the parent.
The diagnostic counts refer to deliberate input cases. All pairs matched
and the three nonempty metadata dumps have identical SHA-256. They store
status, full padded message, counts, used nodes and output records.
The [independent predictions](selection_cases.py) use the audited pin
table but implement prefix resolution, masks, parent results and message
construction separately. Each output stream matched those bytes.
The two Fortran calls also check allocation bounds, guards and inputs.
No numerical wake or trajectory claim follows.

### Behaviors to preserve

- N01/N05 cover the 169 names under three wake modes, two MHK settings
  and both UA states. CM/CMA both choose 77 and CN/CXA both choose 80.
  Table rows and channel IDs cannot be interchanged.
- N02–N04 distinguish MM and mM from MAlpha. An explicit minus or
  underscore strips one character. Negative disabled FBXA still raises
  Severe before its ID and sign become zero. Negative unknown channels
  report Severe then Fatal, and later entries are processed. The mixed
  list was checked with message lengths 8196, 1, 36 and 121.
- N06 confirms that a three-blade request on a two-blade rotor clamps to
  two. With one valid channel the helper clears the parent's warning.
  With zero requests the warning survives. N07 covers duplicates and
  ordering, including the quoted list "4,2,4", and fatal input paths.
- N08 covers both already-allocated arrays separately. Both return Fatal
  and retain the pre-existing allocation, bounds and sentinel values.
  The [additional Serial R8 instance caller](l0_instances.f90) passed on
  both modules. It kept B's MHK-enabled FBXA live while replacing A's
  disabled FbN record with CmA. This is separate from the 436 pairs.
- N09 includes fixed-width boundary and blank names. Two additional
  Serial R8 pairs exercise a stride-two section with guards, totaling
  179 requests. Only those isolated build copies expose the private
  helper. The original public module remains unchanged.
- N10 checks headers and the actual writer on both sides. VUndxi and
  disabled FBN span two blades and three selected nodes, including a
  duplicate. The 12 results follow five ordinary/acoustic slots and
  precede two sentinel slots. All headers, units, values and guards
  matched the expected order.

### Negative controls

Each mutation changes only the candidate copy of the pin in its own
build directory. The eight Serial R8 controls all failed at the paired
comparison. Crashes or compile failures are not accepted as detections.

| Change | First failing case | Field |
|---|---|---|
| Ignore negative prefix handling | N02_sign | status |
| Remove two characters | N02_sign | name |
| Enable FBXA for MHK_None | N03_disabled | index |
| Store table row as ID | N02_sign | index |
| Shift validity mask by one | N05_0_0_0 | index |
| Return on first unknown | N04_mixed_8196 | message |
| Reverse BEMT wake guard | N05_0_0_0 | index |
| Replace UA disjunction with conjunction | N05_0_0_0 | index |

### Reproduction and next checkpoint

Use Windows Python with Git for Windows and the matching GNU tools on
PATH. Use a new output root. The commands describe completed runs.
Only the A/B/A caller reuses the public R8 objects. Local logs are
build-selection/{r8,r4,omp,stride,instances}.log. Dumps, generated
inputs and mutation failure logs live in the corresponding folders.

```sh
export OPENBLAS_NUM_THREADS=1
OMP_NUM_THREADS=1 python run_selection.py "$R8" "$OUT/r8" --mutations
OMP_NUM_THREADS=1 python run_selection.py "$R4" "$OUT/r4"
OMP_NUM_THREADS=4 python run_selection.py "$OMP" "$OUT/omp"
OMP_NUM_THREADS=1 python run_selection.py "$R8" "$OUT/stride" --stride
OMP_NUM_THREADS=1 python run_selection.py "$R8" "$OUT/instances" --instances-from "$OUT/r8"
```

Cost label nodal-selection-l0 covers the frozen oracle work.

## Host lookup candidate · 2026-12-16

The [C++ resolver](../../src/modules/kokkos/src/aerodyn-setoutparam/setoutparam.cpp)
shares ASCII uppercasing, binary search and prefix handling with ordinary
SetOutParam. One C call per positive list returns one-based rows (zero
for unknown) and raw signs. The [Fortran module](../../src/modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90)
retains the generated table, allocation, diagnostic order and one-based
ID mask. Temporary integer arrays are local to each invocation. OFF retains
FindValidChannelIndx. Both C++ sources were already in ofk_kernels.cmake.
Standalone nodal writer tests now link both through build_nodal_cpp.

### CPU L0a

[Recorded output hashes](overlay-results.csv) cover ON and OFF in Serial R4,
Serial R8 and OpenMP R8 (four threads). Each of the six suites passed 436
pairs. Both input and output streams matched the corresponding saved pin
streams byte for byte. The runner checks the candidate object's undefined
symbols for the C binding on ON builds and its absence on OFF builds.
ON R8 also passed both stride pairs and the independent A/B/A caller.
These are direct GNU module builds against the pin libraries.

[Ordinary ABI comparison](check_ordinary.py) compiled the previous
7334d62 source and this candidate with Linux g++ in separate libraries.
All 1,606 ordinary names contributed to 8,037 requests per mask.
Returned rows and signs matched for all-enabled, all-disabled and mixed
synthetic masks with reversed IDs. This check isolates the C interface.

### CPU L0b

[Capture script](run_replay.py) instruments a private build copy of
AeroDyn.f90 around the call at pin line 1688. The stock ad_B1n2_OLAF
driver case produces one fresh setup. The stream stores the consumed
configuration, node specification, requested prefix and defined output
fields. The [replay caller](l0b_selection.f90) uses the R8 ON objects
from the public suite and the [same result format](l0b_result.inc).
The 12 channels and two nodes produced 24 outputs. Counts, status,
padded message, active nodes, IDs, signs, names and units matched exactly
across 8,942 bytes. SHA-256 was
`02d30397920b2a896739b0a774af75bfc740abaabd701edddf4835212cd9a338`.
The capture is for one initialization call. No trajectory comparison
or general R5 completion is claimed.

### Reproduction

Use fresh output paths and the same environment as the frozen runs.
For each build and mode run the first command with the corresponding
OMP_NUM_THREADS. ON_R8 points to the completed Serial R8 ON directory.
The last two commands use the repository root and Linux Python.

```sh
python run_selection.py "$BUILD" "$DEST" --overlay "$MODE"
python run_selection.py "$R8" "$OUT/on-stride" --stride --overlay on
python run_selection.py "$R8" "$OUT/on-instances" --instances-from "$ON_R8"
python run_replay.py "$R8" "$OUT/olaf-r8" "$ON_R8"
git.exe show 7334d62:src/modules/kokkos/src/aerodyn-setoutparam/setoutparam.cpp > "$OUT/before.cpp"
python3 tests/aerodyn-bld-nd-outs-set-out-param/check_ordinary.py "$OUT/before.cpp" "$PIN/modules/aerodyn/src/AeroDyn_IO_Params.f90"
```

Logs are under build-selection/ with on-, off-, ordinary and olaf-r8
labels. Cost label nodal-selection-port covers this work.

## Incremental CPU review · 2026-12-16

[Review runner](review_cpu.py) uses existing Windows GNU Release builds.
It copies the AeroDyn and, for ON, kernel archives into fresh directories,
replaces only the nodal module and lookup members with the corresponding
L0 objects and replays Ninja link commands with redirected outputs.
It checks the lookup symbol in the resulting binaries. The R4 ON,
OpenMP R8 ON and R8 OFF drivers linked. The two DLLs use the R8 ON objects
and the existing Kokkos OpenMP build with Fortran OpenMP disabled.
This verifies incremental links. The later independent R8 build is described below.

### API and coverage

- A1 passed for four nodal module symbols on all six direct builds
  and four integrated archives. A2 is a scoped review only. The tree
  contains earlier uncommitted changes, including VTK and BEMT work.
- A3 passed for 12 AeroDyn Inflow and 22 OpenFAST DLL exports including
  ordinals. A4 passed for headers and units in the four text files below.
- A5 matched 1,192 GNU module definitions in the R8 OFF AeroDyn archive.
  The initial link from build-vtk/off included an extra ac_from_cos.
  That archive predates the BEMT correction. The accepted link uses
  build-vtk/a5/off and is saved in review/off-a5. Both runs are retained.
- A6 includes the independent A/B/A caller and two turbines below.
  A7 has no device-owned state. A8 CUDA is deferred.
- R2 measured the renamed pin helper at lines 1437–1660 with GNU gcov,
  Serial R8, -O0 and --coverage. A dedicated instrumented run of the
  436 fixtures reproduced the archived dump. The helper was called 427
  times. All 75 executable lines ran. Both outcomes occurred at lines
  1548, 1576, 1589, 1601, 1619, 1628, 1634, 1640 and 1641. Of 46
  compiler branch edges, 37 were taken in this run. The later
  [zero-length probes](gates.md) bring the union to 38. Untaken edges occur at message
  initialization (1542), allocation (1618) and procedure exit (1660).
  The allocation error handler ran once. Full branch coverage is open.

### Driver comparisons

[Recorded results](driver-results.csv) use three modified r-test decks.
Each adds cM, CmA and vUndxi. The MHK case also enables Fbxi, Mbya and
VRel. The driver writes ES26.17E3 text at four OpenMP threads. All
comparisons start at the Time header, excluding the timestamp preamble.
Columns include Time. Strict matched the frozen OpenMP driver and the
previous strict driver exactly. Fast matched the previous fast driver
exactly in all four files. The initial cross-mode check stopped on
B1n2 OLAF. A separate prior-fast control and the outstanding MHK run
completed the comparison using saved results from that first run.

B1n2 OLAF had 374 numeric values differing between fast and the pin.
The largest absolute difference was 2.274e-13 in AB1N002Fn at data row 6.
The difference was already present in the previous fast driver.
The other three files matched numerically. The focused decks are separate from the system checks below.

### Setup timing

[Raw paired timings](setup-results.csv) use the [timing caller](time_selection.f90)
with the captured 12-channel B1n2 input. The GNU OpenMP R8 executable
alternates pin and ON batch order, with four threads configured, one
warm-up pair and ten measured pairs of 50,000 calls. This serial host
setup includes allocation, status and count checks, and deallocation.
Median times were 4,677 ns for the pin and 4,482 ns for ON, a ratio of
0.958. Individual batches overlap. No whole-step speedup is inferred.
P2 and P4 require separate system timings.

### Reproduction and evidence

Use Windows Python with the GNU tools, Ninja and git.exe on PATH.
Set OMP_NUM_THREADS=4 and OPENBLAS_NUM_THREADS=1. L0 is the completed
build-selection directory. VTK is build-vtk including a5/off. PRIMARY
is the original checkout containing build-nodal-gpin and
build-nodal-main-omp. Its parent is BUILDS. Use a fresh OUT directory.
The final two commands only read artifacts and can run in WSL with
local paths. [Offline checks](check_review.py) reuse the VTK PE parser.

```sh
python review_cpu.py "$L0" "$VTK" "$PRIMARY" "$OUT" time coverage fomp r4 off dll drivers
python3 check_review.py "$L0" "$OUT" "$BUILDS"
python3 review_cpu.py "$L0" "$VTK" "$PRIMARY" "$OUT" compare
```

Local evidence is in build-selection/review, review.log, followup.log
and api-final.log under build-selection. Cost label nodal-selection-review.


## Independent Windows build and CPU system checks · 2026-12-16

### Build and API

A new Ninja directory (build-nd5) completed all 842 steps of the default
build. CMake used the archived build-bemt-full-resume/source tree. The
nodal Fortran source there matched 12fa3fc before overlay substitution.
The project include points to this checkout's src/cmake/ofk_overlay.cmake.
The Windows adapter from build-nodal-main-omp supplies compat.c for
ofk_ad_glue_resid_test only. GNU 16.2 Release, R8, Kokkos 5.3.0 OpenMP,
Fortran OpenMP OFF and OpenBLAS match the R6 configuration. Both testing
options were ON. The log includes legacy Fortran warnings in FFTPACK.
The two changed production files emitted no diagnostics.

The full build matched the four nodal module symbols and the 12 ADI and
22 OpenFAST DLL exports against the archived pin. For the separate OFF
objects saved during L0, all three .mod files were byte-identical to the
matching pin. GNU cpp -traditional-cpp -P with HAS_FORTRAN2008_FEATURES
and OPENFAST_DOUBLE_PRECISION produced 1,314 matching nonempty lines
after skipping full-line comments and trailing whitespace. Raw .o files
differ. They embed different source paths. After ignoring RIP-relative
displacements in objdump -d --no-show-raw-insn, three immediate operands
differ per configuration, corresponding to the READ statements at pin
1352, 1376, 1381 and overlay 1810, 1834, 1839. No raw object identity
claim is made.

### A. Equality with the Fortran baseline (R6)

[All 17 registered cases](cpu-r6.csv) passed in strict and fast mode.
The pin passed the same selection using archived pin.xml and recheck.log.
The [runner](run_system.py) enumerates CTest commands for aerodyn_utest,
OLAF and 5MW_MRSemi_DLL_WSt_WavesIrr. Each mode gets private binaries
and output folders. One OpenMP and one OpenBLAS thread were set per
case. The regression scripts kept their original tolerances. Python
cases used the same py-retry interpreter and retry.py import wrapper
as the reference corrections. Neither candidate suite needed retries.

| Outputs compared with the pin | Strict | Fast |
|---|---:|---:|
| Binary payload excluding variable description | 18/18 | 12/18 |
| Binary channel names and units | 18/18 | 18/18 |
| Sphere VTK including every byte | 6/6 | 6/6 |
| ADI Python text after timestamp line | 1/1 | 1/1 |

The [offline comparison](check_system.py) also matched all 25 selected
files in each mode to the corresponding pre-selector build-vtk outputs
using the same exclusions. Both 5MW cases and native and Python
HelicalWake and EllipticalWing account for the six fast differences
from the pin. These differences predate the new lookup. The binary
comparison covers stored values and scaling metadata. The unit test
is scored by exit status alone.

### B. Reproducibility within each mode (R7)

[Six process runs](cpu-r7.csv) used thread counts 1, 1 and 4 in each
mode. The L0 caller and frozen reference objects were linked against
the new production archives using the fresh Ninja driver link command.
The executable contained ofk_nodal_channel_lookup. Every run produced
the same nonempty 3,867,830-byte dump as the pin. The stock B1n2 OLAF
driver case also ran with both binary and ES26.17E3 output enabled.
Within each mode all three binary payloads and all three 60-row text
outputs from the Time header onward matched exactly. R7 passes on this
CPU configuration. The mode setting is confirmed in driver logs.
The selector itself has no mode switch.

Across modes the stored binary payloads agree. Full-precision text
shows 352 different numeric entries with peak absolute difference
2.274e-13. Binary scaling can hide these differences. This comparison
does not establish R8 on a scaled wake.


### Paired wall time on two short driver cases

[Timing script](time_decks.py) and [all 40 measured pairs](driver-pairs.csv).
The timing run started after the R6 and R7 jobs exited. To match Fortran
OpenMP settings, the original build-nodal-gpin and incremental review/fomp
drivers were used here. Both are GNU R8 Release with Fortran OpenMP ON,
four threads, CPU affinity mask 0xf and one OpenBLAS thread. The candidate
uses strict Kokkos OpenMP. The independent R6 build has Fortran OpenMP OFF.

Each modified deck used the earlier cM, CmA and vUndxi requests.
One warm-up pair preceded 20 measured pairs per case in alternating
order. Each process ran in a fresh folder. Timings include launch,
simulation and file writes. All 84 executions terminated normally and
matched the corresponding saved pin text from the Time header onward.

| Case | Pin median ms | ON median ms | Median paired ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| B1n2 OLAF | 212.30 | 198.09 | 0.9222 | 0/20 |
| MultipleHAWT | 385.62 | 395.43 | 1.0263 | 1/20 |

P4 passes by paired median for these two cases. Both ratios are below
1/0.95 as well. These complete process measurements do not establish
P2 per-step performance across a size sweep or isolate lookup speed.

### Reproduction and remaining scope

Use the archived source under PRIMARY/build-bemt-full-resume/source
and a new BUILD directory. Copy compat.c and local-overlay.cmake from
PRIMARY/build-nodal-main-omp, pointing the latter's first include at
this worktree's src/cmake/ofk_overlay.cmake. Use the Windows GNU,
CMake and Ninja PATH entries from the handoff and Windows Python.
SYS must be fresh. L0 is build-selection and VTK is build-vtk.
Run from the unit directory with absolute paths.

```sh
cmake -S "$PRIMARY/build-bemt-full-resume/source" -B "$BUILD" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBLA_VENDOR=OpenBLAS -DCMAKE_PREFIX_PATH="$UCRT64" \
  -DCMAKE_PROJECT_INCLUDE="$BUILD/local-overlay.cmake" -DBUILD_TESTING=ON -DBUILD_UNIT_TESTING=ON \
  -DOPENMP=OFF -DDOUBLE_PRECISION=ON -DOPENFAST_KOKKOS=ON -DKokkos_ROOT="$KOKKOS_OMP" -DPython_EXECUTABLE="$PYTHON"
cmake --build "$BUILD" -j 8
python run_system.py "$PRIMARY" "$BUILD" "$SYS" "$L0" strict
python run_system.py "$PRIMARY" "$BUILD" "$SYS" "$L0" fast
python run_system.py "$PRIMARY" "$BUILD" "$SYS" "$L0" det
python check_system.py "$PRIMARY/build-bemt-full-resume" "$VTK" "$SYS" "$SYS/r6.csv"
python time_decks.py "$L0/review" "$PRIMARY/build-nodal-gpin" "$SYS/timing"
```

For timings use a process restricted to the first four available CPUs.
Local logs are build-nd5/full.log and build-selection/system/{strict,
fast,det,timing}.log. The two R6 suites and R7 ran concurrently with
isolated output paths. This is a CPU checkpoint. R1/A8 CUDA checks
remain deferred, R2 has untaken compiler edges and R8 has no scaled
trajectory result. P3 and P6 device-transfer and allocation checks are
inapplicable to the host-only selector. No fusion was introduced.

E1 covers the pin helper at 1437–1660 including generated tables. The
overlay adds 27 Fortran lines and the shared C++ file changed by 36
insertions and 12 deletions. E2–E7 are partially recorded in the cost
ledger under nodal-selection-system and the earlier unit labels.
One continuation request, no gate.sh iterations and no Slurm jobs
in this phase. CPU core-hours, token counts and API-equivalent cost
were unavailable. No GPU time was used.

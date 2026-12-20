# AeroDyn AD_SetVTKDefaultBladeParams

Job 4, Haokun Wu. CPU L0 characterization on `7334d62`, oracle `12fa3fc`.
Host C++ geometry implemented locally. Matched ON and OFF CPU L0 passed. CPU R5 replay and two-frame VTK comparisons passed.

[Placement, source audit and named cases](../../notes/aerodyn-set-vtk-default-blade-params-placement.md)

## Contract and ownership

`AD_SetVTKDefaultBladeParams(M, BladeShape, tipNode, rootNode, cylNode, errStat, errMsg, BlChord)`
is in pin `modules/aerodyn/src/AeroDyn_IO.f90:2796-2862`. Its counterpart
in the original 7334d62 overlay is at `src/modules/aerodyn/src/AeroDyn_IO.f90:2930-2996`.
Preserve the public Fortran signature and OFF body. Inputs are a reference
mesh, three one-based indices and an optional ReKi chord vector. The
caller owns the INOUT blade record and its allocatable (2,66,n) SiKi
coordinates. Keep allocation and error propagation in Fortran. No new
external API. The host implementation is in
`src/modules/kokkos/src/aerodyn-set-vtk-default-blade-params/` and registered in ofk_kernels.cmake.

ADI_Init reaches the fallback via AD_SetVTKSurface only for fresh setup
without supplied profiles. Driver and ADI writers use the resulting
vertices. See pin `AeroDyn_Inflow.f90:123-128`, `AeroDyn_IO.f90:2668-2690,2740`
and `AeroDyn_Inflow_C_Binding.f90:2732`. FAST_Subs, the VTK writers,
registry files and other output routines are outside this unit.

## Planned gates

| Gate | Evidence required |
| --- | --- |
| L1–L4, F1–F5 | Host setup, no device state, no transfer or fusion. Keep the branch and evaluation order. |
| A1–A6 | Compare Fortran symbols, changed paths, DLL exports, VTK names and array schema. Keep OFF and R4 builds. V10 and I03 cover independent instances. |
| A7, A8 | No device residency contract. Verify the Kokkos 5.3 OpenMP and CUDA build matrix separately. |
| R1, R3 | Class B for defined fills. Pin vs renamed pin first. Then matched pin vs Serial R4, Serial R8 and Kokkos OpenMP R8 with Fortran OpenMP off, contraction off on both sides. Require zero differing bits in every stored component. Check both runtime modes and retain the class-B host path. CUDA build/run evidence remains separate. |
| R2, R4 | V01–V11 cover scaling, both shapes, boundaries, stride, precision, input guards and reuse. E01–E05 characterize undefined error aggregation, failed allocation and invalid geometry. Never mark unobserved branches passed. |
| R5 | Capture a real fallback call on the pin. Replay through the public interface and verify all vertices. Mark synthetic fixtures separately. |
| R6, R7 | I01–I04 plus matched system gates, AeroDyn unit tests and no new failures. Compare nonempty dumps across processes and thread counts. |
| R8 | No wake integration or solver state change. A VTK geometry comparison cannot establish trajectory bounds. |
| P1–P6 | Report initialization cost separately. Check P2/P4 end-to-end limits on a matched VTK-enabled case. No device kernel, device allocation or wake-size crossover is proposed. |

## First test milestone (completed)

Start with V01, E01 and E02. The pin reads undefined OUT storage at
`AeroDyn_IO.f90:2816-2818` through `NWTC_Base.f90:92-109`. Document
raw outcomes and write completion before scaling up. Preserve any
instability as an explicit coverage gap. Add bounds and floating-point
diagnostics separately from the release oracle. No production correction
is implied by this plan.

Cost tracking uses the ledger row for `01a265d2/vtk-analysis`.
The original request and its resumption account for two task prompts.
Token counts, active hours and USD (API-equivalent) are unavailable.

## Pre-port L0 evidence on 2026-12-16

**Pre-port CPU characterization passed for the defined geometry.**
The pin and the 7334d62 overlay still implement this helper in the same
Fortran. This evidence tests the oracle, fixtures and current call path.
This first campaign preceded the C++ and OFF checks below.

### Reproduction

Use an original GNU Release build of the pin for each configuration.
The launcher reads its compiler, precision, OpenMP option, ftnmods and
OpenBLAS path. It expects g++, nm and Python on PATH. Use a fresh output
directory per invocation. From this unit directory run the following
with the paths set to the three original builds and an output root.

```sh
export OPENBLAS_NUM_THREADS=1
python run_l0.py "$R8" "$OUT/probe" --self --probe
python run_l0.py "$R4" "$OUT/r4" --diagnostics
python run_l0.py "$R8" "$OUT/r8" --diagnostics
OMP_NUM_THREADS=4 python run_l0.py "$OMP" "$OUT/omp" --diagnostics
python check_mutations.py "$R8" "$OUT/mutations"
```

[run_l0.py](run_l0.py) renames only AeroDyn_IO on the oracle side,
checks both defined symbols with nm and builds both modules at -O3
with -ffp-contract=off. NWTC and AeroDyn types come from the pin.
The overlay uses OPENFAST_KOKKOS and links its existing host output
objects. [l0_vtk.f90](l0_vtk.f90) uses a separate -O0 bounds-checked
caller so the backing-store probes can be inspected. The compiler was
GNU 16.2 on Windows. Serial means Fortran OPENMP=OFF. OpenMP R8 has
Fortran OPENMP=ON. No Kokkos kernels run in this helper.

### Pin self-check first

Serial R8 V01/E01/E02 compared 13 pairs and 7,956 real32 words with
zero mismatches. The complete probe dump was subsequently reproduced
as the prefix of each R8 run. Inputs use independent storage. A normal
five-node example verifies root and tip ordinates 2.25 and 0.390625.
The diagnostic observations below are specific to this build.

| Probe | Seed or setup | Observed result on both sides |
| --- | --- | --- |
| E01 | Status 0 or 1, message length 1 or 8196 | Four fills. Status and message storage retained the probe values. |
| E01 | Status 4 or 5, same lengths | Four allocations with all 660 words zero per call. The guard returns before the geometry loop. |
| E02 | Matching allocation, then a separate object with different bounds | Status 4, already-allocated diagnostic. Bounds and every original word retained in both cases. |
| E02 | Successful fresh fill followed by a second call with status seed 1 | Status 4 and preserved first result. The observed message prepends the six prior B characters and a newline. |

At pin `AeroDyn_IO.f90:2802-2803,2816-2818` the output dummies are
undefined on entry. `NWTC_Base.f90:102-109` skips assignment on local
success and reads the prior aggregate on error. Allocation itself zeros
the new buffer (`NWTC_IO.f90:985-998`). Matching raw bytes cannot define
these outputs. Preserve this issue for a separate policy decision.
For any port, keep raw observations visible and do not score a zero-only
pair as a successful geometric fill.

### Per-case results

Each numeric cell gives the number of matching direct pairs. Each
configuration used seeds 1 and 7 with 200 generated cases each.
The long and strided chord inputs have nonunit actual lower bounds.
The driver compares raw real32 words including signed zeros, allocation,
bounds, raw status and full message, mesh node count, pointer targets
and input data including guards. Direct writes are inferred from the
result and sentinels. The extra instrumented probe below checks full
overwrite on a representative case.

| Case | Serial R4 | Serial R8 | OpenMP R8 | Coverage |
| --- | ---: | ---: | ---: | --- |
| V01 | 1 | 1 | 1 | Caller indices, unequal chords, cylinder and airfoil witnesses |
| E01 | 8 | 8 | 8 | Four filled and four zero-only pairs |
| E02 | 4 | 4 | 4 | Three retained buffers and one fresh setup fill |
| V02 | 2 | 2 | 2 | Omitted and unallocated optional actual also match each other |
| V03 | 2 | 2 | 2 | 22 percent split and neighbors, both chord modes |
| V04 | 1 | 1 | 1 | Equal radii and nearest neighbors on a shuffled blade |
| V05 | 2 | 2 | 2 | Shifted root, repeated radius, outboard node and changed motion |
| V06 | 4 | 4 | 4 | Two through four nodes and cyl=tip |
| V07 | 1 | 1 | 1 | Signed zeros, negative and mixed-kind chord values |
| V08 | 2 | 2 | 2 | Contiguous and strided sections also match each other |
| V09 | 1 | 1 | 1 | Large translation and non-axis-aligned offsets |
| V10 | 3 | 3 | 3 | Interleaved A/B/A, independent stored results |
| V11 | 400 | 400 | 400 | 1,985,412 and 1,945,812 words by seed, including n=145 |
| I03 | 2 | 2 | 2 | Direct controls for two fallback blades on rotor 2 |
| Total | 433 | 433 | 433 | Zero differing words or observed state mismatches |

Each run compared 3,953,700 words, including 3,949,704 words from
426 filled pairs. The other 2,640 zero-only and 1,356 retained words
belong to diagnostic cases. I01 checked the already-allocated surface
early return. I02 checked move ownership and the known profile shape
and values on rotor 1. I03 compared both parent implementations against
direct calls. These parent checks passed on all three builds.

The OpenMP executable also ran as a separate process with one thread.
Its nonempty pairs.bin matched four threads and Serial R8, SHA-256
`28d918f9d5eaa2931f2b8b5f74d4ad5aa2f45b92124410d058a27aa72577cde1`.
The dump contains the matched direct result, status, message and bounds.
R4 is assessed against its own pin.

### Isolated diagnostics and coverage limits

[diagnostics.py](diagnostics.py) and [exceptions.f90](exceptions.f90)
ran in all three configurations. E04 calls the actual two Release
modules. E03, E05 and the split witness use a separate checked copy
extracted from the pin in the build directory.

| Case | Same observations on all three builds |
| --- | --- |
| E03 | Simulated failed allocation inside a copy of AllR4Ary3. No array, status 4 and a 2640-byte request. No real out-of-memory event. |
| Split witness | One hit at equality inside the <= branch. All 660 poisoned coordinates replaced with pin-matching values. |
| E04 | Coincident endpoints with n=1 or 2 raised IEEE invalid on both sides, including with supplied chord. Without chord all 132 or 264 words were NaNs. With chord there were no NaNs. Observed payloads matched. |
| E05 | Five separate processes detected out-of-bounds access for empty mesh, bad tip, root, cylinder and short chord. Invalid input has no defined recovery contract. |

The pre-port version of [check_mutations.py](check_mutations.py) detected eight isolated Serial
R8 mutations at coordinate-bit comparison. Swapping atan2 arguments,
removing cylinder equality, dropping the supplied chord, using the first
chord everywhere and skipping point 66 failed V01. Replacing distance
with an index cutoff failed V04. Mishandling a strided chord failed V08
on negative versus positive zero. Rounding positions before subtraction
failed V09.

**Open coverage.** No dereference of a disassociated Position, real
allocator exhaustion, trapping-mode guarantee, or independent definition
of the undefined error fields. I01 covers caching only. WrVTK=0 dispatch,
I04 file writes across frames and R5 live capture remain outside these
synthetic L0 calls. No system, performance or GPU claim. See the separate post-port checks below.

Local evidence lives under `build-vtk-l0/` in the primary workspace.
The probe, three final logs, supplemental R8 diagnostic log, control
logs and binary dumps are build artifacts. Ledger session
`01a265d2/vtk-l0` records one task prompt. Token cost, active hours and
USD (API-equivalent) are unavailable.

## C++ port and CPU L0, 2026-12-16

**Pass for the local geometry port on 7334d62.** The public module
procedure still allocates the array, merges and checks errors, computes
blade and cylinder lengths and the 22 percent split, and owns the S809
tables. Only the node and point loops from pin `AeroDyn_IO.f90:2824-2860`
move behind a precision-selected C binding. The original loop remains
under the OFF branch. The R4 and R8 entry points share one host template
in [vtk_blade.cpp](../../src/modules/kokkos/src/aerodyn-set-vtk-default-blade-params/vtk_blade.cpp).
No device data, persistent state, new output format or fast variant.

Explicit shapes allow Fortran to pack strided inputs at the call. An
absent optional chord maps to a null pointer. Positions, default-real
tables and scaling coefficients retain their build precision. C++ uses
the original norm reduction order, SiKi assignment boundaries and
float trigonometry. In particular, the R8 airfoil ordinate is rounded
after subtracting pitch. Fortran owns the (2,66,n) output throughout.

### Matched differential results

Use the reproduction commands above with the current launcher. Repeat
the three build configurations with `--off` in fresh directories to
exercise fallback. The launcher checks the undefined references of
`candidate.o` with nm. ON references exactly the precision-selected
`ofk_vtk_blade_r4` or `ofk_vtk_blade_r8`. OFF references neither.
An initial nm path error was corrected before recording these runs.

| Original 12fa3fc vs local | ON pairs | OFF pairs | Differing real32 words per run | State differences |
| --- | ---: | ---: | ---: | ---: |
| Serial R4 | 433 | 433 | 0 / 3,953,700 | 0 |
| Serial R8 | 433 | 433 | 0 / 3,953,700 | 0 |
| OpenMP R8, four threads | 433 | 433 | 0 / 3,953,700 | 0 |

The earlier case table applies to all six runs, including the cached
parent, profile move and two fallback blades. All nonempty 19,344,744-byte
direct dumps matched the corresponding archived pre-port dump byte for
byte. OpenMP R8 ON at one thread with OFK_MODE=fast also matched the
four-thread strict dump. This unit has a single arithmetic path.
R4 SHA-256 is `020d128d332b7a7a7f5534c9c4fb48fd30455ca5778f67f7a47ed81b47e71471`.
R8 retains the hash above.

Each ON configuration also ran E03–E05. E04 compared the actual C++
path with the pin, including the IEEE invalid flag, with the same
observations as above. E03, E05 and the poisoned split witness remain
pin-copy diagnostics. Original error handling was left intact. Each
direct suite still has 426 fills, four zero-only and three retained
results. The latter seven are diagnostic observations, not valid
geometry fills. The INTENT(OUT) issue remains open.

All eight Serial R8 C++ sensitivity controls failed at the expected
bit-level check. V01 caught reversed angle arguments, loss of the cylinder
tie, ignored chords, first-chord reuse, missing point 66 and premature
R4 rounding of xc before pitch subtraction. V03 caught an index cutoff
and V09 caught position narrowing. The ordinary V08 stride test passed.

The CMake OpenMP R8 overlay built and linked `aerodyn_driver` with the
new translation unit. Local evidence is under `build-vtk-port/` in the
primary workspace (r4, r8 and omp with -on and -off suffixes, omp-one,
controls and integration.log). This initial build check preceded the R5 and file comparisons below. The CPU results here cover direct GNU
builds against matched pin archives, not a CUDA run.

Ledger session `01a265d2/vtk-port` records one task prompt. Active hours,
tokens and USD (API-equivalent) are unavailable.

## R5 capture, replay and VTK files on 2026-12-16

**CPU R5 and the scoped A4 VTK checks passed.** The local candidate is
the host loop on 7334d62. The oracle is GNU 16.2 Release OpenFAST
12fa3fc with r-test dfb039d. [Results per configuration and case](r5-results.csv)
include hashes. The table below gives counts for **each** configuration.

| Case | Fallback calls | SiKi words | Blade frames | Points / polygons per blade frame | VTP + legacy VTK |
| --- | ---: | ---: | ---: | --- | ---: |
| ad_EllipticalWingInf_OLAF | 1 | 5,280 | 2 | 2,640 / 2,652 | 11 + 2 |
| ad_HelicalWakeInf_OLAF | 3 | 20,196 | 6 | 3,366 / 3,400 | 15 + 2 |
| ad_MHK_RM1_Fixed, profiles disabled | 2 | 8,448 | 4 | 2,112 / 2,108 | 17 + 0 |
| ad_MHK_RM1_Fixed, original profiles | 0 | — | 4 | 1,248 / 1,271 | 17 + 0 |
| ad_EllipticalWingInf_OLAF, WrVTK=0 | 0 | — | 0 | — | 0 + 0 |

These are short driver runs on disposable deck copies. Set WrVTK=2
except for the disabled control, retain WrVTK_Type=1 and shorten TMax
to 200 s for elliptic or 0.2 s otherwise. The two OLAF polars already
specify NumCoords=0. Only the MHK fallback variant substitutes zero for
the nine external NumCoords references in copied polars. The original
MHK profile control keeps them all. No blade position or chord was
synthesized. Each variant used identical inputs across its four drivers.

### Evidence at the interface

[run_l0b.py](run_l0b.py) probes the caller immediately around the existing
call in `modules/aerodyn/src/AeroDyn_IO.f90:2680` on the pin and the
equivalent local call. It creates build-only copies and leaves the
helper itself untouched. Each trace file is opened with status=new
for a unique rotor and blade. The expected call set and the fallback
notice must agree. The 40-, 51- and 32-node meshes produced 66 points
per node. The supplied MHK profiles produced 39. No extra call occurred
on the later frame.

Live pin and ON records matched byte for byte. [replay_vtk.f90](replay_vtk.f90)
restores the referenced mesh fields, indices, chord and raw caller error
storage from each pin record in a new process. Both the stock archive
and the uninstrumented port replay through the public Fortran procedure.
The checks cover allocation from an empty blade, unit lower bounds,
shape (2,66,n), every real32 bit, status and full message, unchanged
positions and chord, and mesh pointer association on replay. Empty
results and nonfinite values fail. Both replay executables rejected
a disposable R8 elliptic record with one flipped bit at (1,1,1).

| GNU configuration | Pin and ON replays | Coordinate bit differences | State differences | Matching file set |
| --- | --- | ---: | ---: | --- |
| Serial R4 | 6/6 each | 0 / 33,924 | 0 | 64/64 |
| Serial R8 | 6/6 each | 0 / 33,924 | 0 | 64/64 |
| Fortran OpenMP R8, four threads | 6/6 each | 0 / 33,924 | 0 | 64/64 |

In all 18 live calls, the observed status was zero before and after.
The message retained the caller's `Allocating BladeShape` text
(pin `AeroDyn_IO.f90:2669`). This is compiler-specific evidence. The
undefined INTENT(OUT) issue documented under E01/E02 remains open.

### File checks and scope

For each case the unmodified pin driver is the file oracle. The
instrumented pin, uninstrumented candidate and instrumented candidate
must reproduce every relative filename and byte, including the two
blade surface frames 0 and 1. Blade XML checks also cover point counts,
polygon connectivity bounds and offsets. The file checks include
formatted vertices and topology. The raw traces establish bitwise
agreement before formatting. I01 now covers VTK disabled and I04
covers two frames. This is an equivalence check, not a VTK reader
compatibility certification.

To isolate AeroDyn_IO, the three matched campaigns link the driver,
ADI, NWTC and remaining archives from the same pin build. For an extra
integration check the full CMake overlay driver (Release R8, Kokkos
5.3.0 OpenMP, Fortran OpenMP off, strict, one thread) matched all
64 Serial R8 files and the disabled control. This run had no probes.

Run from the unit directory with fresh destinations and original
builds that include aerodyn_driver. The integrated comparison reuses
the saved R8 inputs and manifest.

```sh
OMP_NUM_THREADS=1 python run_l0b.py "$R4" "$OUT/r4"
OMP_NUM_THREADS=1 python run_l0b.py "$R8" "$OUT/r8"
OMP_NUM_THREADS=4 python run_l0b.py "$OMP" "$OUT/omp"
OMP_NUM_THREADS=1 python check_integrated.py "$OUT/r8" "$DRIVER" "$OUT/integrated"
```

Local evidence is in `build-vtk-r5/` in the primary workspace.
Each summary.csv row hashes the concatenated pin records in filename
order and the concatenated ASCII SHA-256 strings in vtk.csv order.
Binary traces require matching compiler layout and precision.
Full system regression, wider API checks, performance and CUDA remain
open. No production code changed for this evidence. Ledger session
`01a265d2/vtk-r5` records one task prompt. Active time, tokens and
USD (API-equivalent) are unavailable.

## CPU review and integration, 2026-12-16

The new evidence below uses the local VTK edits on 7334d62. The archived
six L0 runs and R5 runs were read without rerunning them. The Fortran and
C++ sources matched the saved build-vtk-port copies byte for byte. The
earlier nodal unit's 209 tests and the team's Slurm jobs contribute no
candidate runs to these results.

### Interface review

- A1/A2. The signature through the optional BlChord declaration matches
  the pin. With OPENFAST_KOKKOS undefined, the VTK procedure differs only
  in local declaration grouping, case and comments. The executable lines
  from allocation through the last point agree. Only AeroDyn_IO.f90,
  vtk_blade.cpp and ofk_kernels.cmake changed in production. The parent
  call, ADI and FAST_Subs are unchanged.
- A6. There is no mutable C++ static storage. Every pointer expires at
  return. V10 and I03 cover independent allocations. The system cases
  include ad_QuadRotor_OLAF and 5MW_Land_QuadRotor_DLL_WSt_OLAF. Their
  regression status alone cannot establish that they used the fallback.
- L1–L4 and F1–F5. This is host initialization. The geometry remains
  live for output and there is no loop fusion, allocation on a device
  or host/device transfer. A7 has no device state to test. The original
  undefined error storage still limits the R2 claim.

### System configuration and reproduction

Use the archived build-bemt-full-resume/pin for the GNU 16.2 Release
R8, Fortran OPENMP=OFF baseline. Its CMake source copy has the same
AeroDyn_IO as 12fa3fc. Use pin.xml and the three successful Python
dependency corrections in recheck.log. For the candidate,
build-nodal-main-omp/local-overlay.cmake points to this worktree.
The VTK driver build had updated libaerodynlib.a and libofk_kernels.a.
The VTK translation unit has -ffp-contract=off.

The local build-vtk directory holds separate outputs. Reuse the Ninja
link commands from the integrated build for aerodyn_utest, openfast,
libopenfastlib.dll and libaerodyn_inflow_c_binding.dll, redirecting
both binary and import library paths. Use the saved integrated
aerodyn_driver. Both DLLs and both drivers contain the VTK C entry
points. The unit test links only the archive members it needs and
does not exercise the helper directly.

Select the registered commands with
`ctest --show-only=json-v1 -R '^aerodyn_utest$|OLAF|5MW_MRSemi_DLL_WSt_WavesIrr'`.
Redirect build and working paths into fresh strict and fast trees.
Keep the original case scripts and tolerances. Use the baseline's
py-retry interpreter and the existing retry.py --execute wrapper
for script imports. Use one OpenMP thread and one OpenBLAS thread
per case. Local cases.json and individual logs are under build-vtk
(strict) and build-vtk/fast. The scope is the 17 selected commands.

### R7 with a real default blade

A separate full Release R8 build used Fortran OPENMP=ON and Kokkos
5.3.0 OpenMP. For each of strict and fast, run the saved omp/helix/input
in three new directories with 1, 1 and 4 OpenMP threads, respectively.
All six runs emitted the fallback notice. Each reproduced the pin's
17 VTK files byte for byte. Concatenating the two parts of
[read_payload](../bemt/compare_driver_outputs.py) for ad_driver.outb
gave SHA-256 `bfd2248c228681bd8de9d534929d74eb3f9b94712c4192511b79016f5ac24c7f`
in all six runs. This checks stored channel data and metadata excluding
the variable description. The result is specific to this two-frame deck.
Local artifacts are under build-vtk/det. No R8 trajectory bound follows
from these comparisons.

### Symbol evidence and A5 exception

Use [check_api.py](check_api.py) with GNU nm and objdump on PATH.
Here PORT is build-vtk-port, PIN is build-bemt-full-resume/pin, OMP is
build-nodal-main-omp, OUT is build-vtk and OLD is build-nodal-goff.

```sh
python check_api.py "$PORT" "$PIN" "$OMP" "$OUT" --off "$OUT/off" --prior-off "$OLD"
```

- A1 passed for all 19 AeroDyn_IO global module definitions (type and
  name) across the six saved objects and integrated ON and OFF libraries.
  Only the oracle's module prefix was normalized.
- A3 passed for the affected DLLs. The ADI export table has 12 named
  entries and OpenFAST has 22. Names and table indices agree with the
  archived pin. No new C export appeared.
- A5 exact archive comparison **fails**. The new R8 OFF driver built
  successfully. Its libaerodynlib.a contains all 1,192 pin module
  definitions plus `__bemtuncoupled_MOD_ac_from_cos`. The same 1,193
  definitions occur in the pre-VTK OFF archive. This helper is private
  in the existing overlay (BEMTUncoupled.f90 lines 49 and 1002–1006).
  The check intentionally reports the difference with a nonzero exit
  after the attribution check. See build-vtk/api-final.log. No waiver
  or change to BEMT was made.

### R6 and A4 results

[All 17 cases](cpu-r6.csv) passed in strict and in fast. The pin
passed the same 17 after its archived Python environment corrections.
No candidate case required a retry. The CSV separates test exit status
from stored output equality. A zero file count for aerodyn_utest means
that only its exit status was scored.

| Selected output comparison against pin | Strict | Fast |
| --- | ---: | ---: |
| Binary channel files excluding description | 18/18 | 12/18 |
| Sphere VTK files including all bytes | 6/6 | 6/6 |
| Python ADI text excluding generation timestamp line | 1/1 | 1/1 |

All 18 fast binary results matched the pre-VTK fast archive under
build-nodal-gates/fast using the same read_payload comparison. The
six differences from the pin were already present in the two 5MW
cases and the native and Python HelicalWake and EllipticalWing cases.
The A4 channel names and units are assessed separately from data
and scale factors. No claim of bitwise fast solver agreement with
Fortran or full-precision trajectory equivalence is made.

Names and units matched the pin in all 18 binary files in each mode.
The separate Release R4 build (Kokkos Serial, Fortran OPENMP=OFF)
compiled and linked aerodyn_driver. Build logs are in build-vtk/r4,
build-vtk/off and build-vtk/fomp under make.log.

### Local CPU cost of VTK setup

Compare the original build-nodal-gpin with build-vtk/fomp on the same
Windows host. Both use GNU 16.2 Release R8, Fortran OPENMP=ON and
OpenBLAS. The overlay uses Kokkos 5.3.0 OpenMP strict. The timing
process and its children used CPU mask 0xf, four OpenMP threads,
OMP_DYNAMIC=FALSE and one OpenBLAS thread. Timing began after the
system runs and builds finished.

[time_setup.f90](time_setup.f90) uses the first blade record from
each saved omp case. Compile it with the corresponding ftnmods,
-O3 -fopenmp -fdefault-real-8 -fdefault-double-8 -fstack-reuse=none.
Use each build's Ninja aerodyn_driver link line with the driver main
object replaced by this caller and a new output path. Pass the path
to pin_trace/call-1-1.bin. The experiment times 10,000 public calls
per batch, including allocation, status checks and release (the last
release is outside the timer so its output can be checked). Discard
one warm-up batch. Check all coordinates on the last fill of every
batch. Status storage is seeded as observed in this build.

| Case | Nodes | Pin median µs/call | Overlay median µs/call |
| --- | ---: | ---: | ---: |
| MHK | 32 | 10.243 | 5.538 |
| Elliptic | 40 | 14.843 | 5.759 |
| Helix | 51 | 16.679 | 5.485 |

[All nine batches per executable](setup-us.csv) show substantial
variation. The pin ran first for each case. These are repeated
allocation and fill costs on a local host. They cannot establish an
end-to-end speedup or predict single-call cold latency.

For P2/P4 run [time_driver.py](time_driver.py) with the saved omp
campaign, original build, overlay build and a fresh destination.
Time the whole process including startup, simulation and file writes.
Use fresh input copies, one warm-up pair and 20 measured pairs per case.
Alternate order and take the median of paired overlay/pin wall ratios.
The limits are 1/0.95 for P2 and 1.10 for P4. Require a fallback notice,
normal termination and the archived VTK manifest on every invocation.

| Case | Pin median ms | Overlay median ms | Median paired ratio | Pairs above 1.10 |
| --- | ---: | ---: | ---: | ---: |
| MHK | 4396.76 | 4493.66 | 1.0163 | 4/20 |
| Elliptic | 239.06 | 224.39 | 0.9142 | 3/20 |
| Helix | 460.50 | 440.03 | 0.9860 | 3/20 |

**P2 and P4 pass by paired median on these three local cases.**
[All 60 measured pairs](driver-pairs.csv) include run order. All 126
processes including warm-ups passed the file checks. Ten individual
pairs exceeded 1.10. For MHK the sixth and fifteenth ordered ratios
are 0.979 and 1.077, spanning the P2 threshold. The short jobs include
process and filesystem noise. The data support no general speedup claim.

### Resume and cost

The original unit scope is 67 Fortran lines, including 37 geometry
lines at pin 2824–2860. The C++ file has 67 lines. The overlay Fortran
diff adds 28 lines and removes four. The CPU review used separate
commands, no gate.sh iterations and no GPU time. Ledger label
vtk-cpu-review covers the inspection and continuation (two prompts).
The wall estimate includes waiting for Windows execution approvals.
Tokens, USD (API-equivalent), active hours, human minutes and CPU
core-hours are unavailable. E1–E6 accounting remains partial.

Open items are the pre-existing A5 archive mismatch, the limits on
defined error behavior and branch coverage, and A8/R1 CUDA build and
execution evidence. The local OpenMP build cannot certify CUDA.
No device kernel, wake crossover or per-step device allocation is
introduced by this helper. No Benchmark 2 or DBEMT batch work was run.

### A5 follow-up, 2026-12-16

**A5 passed after the separate [BEMT correction](../bemt/unit.md#off-critical-induction-threshold-2026-12-16).**
This supersedes the initial OFF exception and resume item above.
The fresh build-vtk/a5/off Release R8 driver linked. The OFF archive
matches all 1,192 original module definitions, with no exceptions.
Use the earlier check_api.py command with `--off "$OUT/a5/off"`
and omit --prior-off. The old OFF tree is retained as evidence of the
original discrepancy. See build-vtk/a5/check.log.

The BEMT source and test are a separate A2 scope from VTK. Keep the
two changes separable when preparing review. The ON comparison covers
the changed BEMT procedures in all three CPU configurations. Existing
VTK results are unchanged. R2 coverage limits, partial E1–E6 records
and deferred CUDA evidence remain open.

## Local review index

See the [gate matrix and reproduction boundaries](gates.md) for the
current verdict after the A5 follow-up. The earlier chronological
sections retain the original observations.

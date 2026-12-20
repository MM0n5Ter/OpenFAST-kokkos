# All-blade nodal polar frames • Job 4 unit 23

[Placement](../../notes/aerodyn-nodal-frame-placement.md).
Pin 12fa3fc, AeroDyn_AllBldNdOuts_IO.f90 lines 322–329.
The [Fortran shim](../../src/modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90)
retains the [public API and dispatcher](../aerodyn-calc-write-all-bld-nd-output/unit.md),
no-output return, wing map and R_pi storage. A single
[host call](../../src/modules/kokkos/src/aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp)
uses physical blade count for azimuth spacing. Multiplication by
TwoPi precedes division. Trigonometric values are ReKi and the hub
orientation is R8Ki. Each full three-term product accumulates in
double with contraction disabled before conversion to ReKi. Class B
for finite physical inputs on the tested same-platform GNU builds.

## Direct CPU checks, 2026-12-18

The [generator](run_frame.py) reuses the [public fixture](../aerodyn-calc-write-all-bld-nd-output/l0_all_blade_node.f90)
with 408 new projections per build. Each checks candidate and pin
diagnostics, input snapshots, complete output buffers, prefix and
suffix sentinels. All [nine streams](results.csv) save 216 slots per
call including padding. ON and OFF matched pin bitwise in serial R4,
serial R8 and Fortran OpenMP R8. All six builds retained the four
module symbols and module bytes of unit 7, the previous change to
this module. OFF preprocessing matched unit 22 and the selected
matrix loop matched the pin.

| Probe | Contract |
|---|---|
| F01 | Five physical blades and three requested. Reversing both sine signs in a private R8 build failed at output element 18 on call 1. |
| F02–03 | Identity and quarter-turn hub orientations. |
| F04–408 | Oblique hubs, one through seven physical blades, one through three requested, repeated station order 5, 1, 5, both time samples and all wake modes. |
| Channels | All XYZ polar projections of inflow, disturbed inflow, structural velocity, induced velocity, distributed force and moment, buoyancy force and moment. |

[Coverage](coverage.csv) uses R8 Fortran -O3 and separately -O0
-ffrontend-optimize with C++ -O0 and gcov. Both matched the Release
stream. The pin reached 6/6 lines and 18/18 edges. The C++ frame
helper and wrapper reached 14/14 lines and 8/8 edges. ON Fortran
reached 1/1 line and 1/2 edges. The zero physical blade branch after
the earlier no-output return is unhit in this set. See the additional guard probes below.

## Driver capture

Both archived short decks originally had empty OutList_Nodal lists.
The first unchanged R8 MHK probe returned before matrix construction
and produced no trace. The [active copies](capture_frame.py) request
VUndxp, VUndyp, VUndzp, Fxp, Fyp and Fzp on two blades, all stations.
MHK has two physical blades. HelicalWake has three. The [audit](audit.py)
checks active pin and candidate driver payloads, including 17 VTK
files per MHK launch. All [18 records](r5.csv) matched byte for byte,
including the third HelicalWake matrix. Windows [standalone replay](replay.cpp)
linked the production object and reproduced 405 elements exactly.
Both DLLs retained all 22 OpenFAST and 12 ADI exports and ordinals.

## Cross-platform check

The strict Linux replay of Windows records failed. All 162 MHK and
231 of 243 HelicalWake elements matched. The [12 differences](cross-host.csv)
are one ULP each in the third physical blade's second and third rows
in double precision, across three evaluations and two configurations.
The third blade was included in matrix capture but was outside the
requested channel range in this deck.

An [extracted Fortran loop](extract_frame.py) compiled on Linux
with GNU Fortran 13.2 and the [C++ replay](native.cpp) matched
405/405 elements bitwise on Linux. ASan and UBSan covered the C++
code, with leak checking disabled. The Linux Fortran reference had
the same 12 differences against Windows. This is an isolated native
comparison, not a Linux solver build.

The Windows [probe](trig.f90) and Linux reference gave identical
third-blade azimuth and cosine. The Windows sine was
`-0x1.bb67ae8584ca9p-1`, the Linux sine `-0x1.bb67ae8584ca8p-1`.
[Substituting just that sine](check_trig.py) reproduces every
different element exactly. Cross-host bitwise equality remains open.

## Reproduction

Use a fresh ROOT and OUT, the frozen PRIMARY checkout, and save
unit 22's AeroDyn_AllBldNdOuts_IO.f90 as ROOT/before.f90. Keep
the build-selection oracle objects, build-nodes lookup objects,
build-node-clearance/system archives, build-cant short decks and
PRIMARY's build-vtk-r5 and build-nodal-gpin. The local Windows
launcher was build-nodal-frame/gates.py. From this directory use
the GNU Windows toolchain and one BLAS thread. For CFG r4, r8 and
omp set OpenMP threads to one, one and four respectively.

```sh
python -B run_frame.py "$PRIMARY" "$ROOT" "$CFG" pin
python -B run_frame.py "$PRIMARY" "$ROOT" "$CFG" on
python -B run_frame.py "$PRIMARY" "$ROOT" "$CFG" off
python -B run_frame.py "$PRIMARY" "$ROOT" "$CFG" active
```

Run control, releasecov and inlinecov for r8 only. Then run the
incremental checks once, with timing separate from regression.

```sh
python -B system_frame.py "$PRIMARY" "$ROOT" link
python -B system_frame.py "$PRIMARY" "$ROOT" det
g++ -std=c++20 -O2 -ffp-contract=off replay.cpp "$ROOT/on-r8/nodal.o" -o "$ROOT/replay.exe"
"$ROOT/replay.exe" "$ROOT"
python -B time_frame.py "$PRIMARY" "$ROOT"
python -B system_frame.py "$PRIMARY" "$ROOT" reg
python -B extract_frame.py "$PRIMARY/deps/openfast/modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90" "$ROOT/reference.f90"
gfortran -O3 -ffp-contract=off "$ROOT/reference.f90" trig.f90 -o "$ROOT/trig.exe"
(cd "$ROOT" && ./trig.exe)
```

Use Linux GNU tools for the evidence audit and native check.

```sh
python3 -B system_frame.py "$PRIMARY" "$ROOT" exports
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage capture timing system
gfortran -O3 -ffp-contract=off -c "$ROOT/reference.f90" -o "$ROOT/native-pin.o"
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie native.cpp "$ROOT/native-pin.o" ../../src/modules/kokkos/src/aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp -o "$ROOT/native"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/native" "$ROOT" > "$ROOT/native.log"
python3 -B check_trig.py "$ROOT" "$OUT"
```

## Performance

The [runner](time_frame.py) used the active decks, strict OpenMP
R8, affinity 0xf, four OpenMP threads and one BLAS thread. Each
deck used one warm-up pair and 20 alternating pairs. All 84
launches matched active pin driver payloads, including 17 VTK
files per MHK launch.

| Deck | Pin median ms | ON median ms | Median ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| [MHK](driver-pairs.csv) | 3839.04 | 3952.31 | 0.9988 | 4 |
| [HelicalWake](helix-pairs.csv) | 157.76 | 147.78 | 0.9406 | 5 |

Both decks passed P4 by paired median. Separate medians may differ
in ordering. Whole-process timing includes startup and file I/O.

## Incremental Windows CPU integration

[R6](cpu-r6.csv) passed 16 fresh cases per mode and reused the
unchanged aerodyn_utest after checking that the nodal procedure
and bindings are absent. All 25 payloads per mode matched unit 22.
Against 12fa3fc strict matched 25/25 and fast retained the same six
differences.

[R7](cpu-r7.csv) reproduced the 705024-byte stream in six processes
(one, one and four threads per mode). B1n2 binary and high precision
text were stable within each mode. Across modes the text had 352
numeric differences, peak absolute delta 2.274e-13. Clean CMake,
isolated P1, solver P2, scaled validation and CUDA were open at this stage.

## Clean Windows Release integration · 2026-12-19

This check covers the uncommitted Job 4 overlay on 7334d62, with the
frozen OpenFAST 12fa3fc baseline. All 171 source digests matched
[the Benchmark 2 overlay](https://github.com/MM0n5Ter/OpenFAST-kokkos/blob/7492c2a63d525ed96ddec38870de9710cd54cde7/benchmarks/cylinder/input/overlay.sha256).
The local build used the archived baseline source under
`PRIMARY/build-bemt-full-resume/source`. A separate comparison of 553
source, build and test files against the frozen checkout found no
differences after CRLF normalization. This comparison excludes the
r-test dataset and generated output.

An empty build directory completed all 843 Ninja steps with GNU 16.2,
CMake 3.31.8, Kokkos OpenMP, Release R8, Fortran OPENMP=OFF and OpenBLAS.
The local Windows compatibility adapter supplies setenv and unsetenv
only for ofk_ad_glue_resid_test. No incremental production archive or
object was imported. The R7 driver uses the saved paired caller and
oracle as test fixtures with the clean production libraries.

The OpenFAST DLL retained 22 named exports and the AeroDyn Inflow DLL
retained 12, including ordinal order, against both the pin and unit 23.
GNU objdump on Windows now prints an ordinal base and hint column.
The [export reader](../aerodyn-set-vtk-default-blade-params/check_api.py)
checks both output formats. The original reader rejected the pin's new
table format. Three CTest checks passed on the new build
(`ofk_types_views`, `ofk_ad_glue_errstat`, `aerodyn_utest_trapping_flags`).

[Clean R6](clean-r6.csv) passed 17/17 in each mode. The new unit test
executable ran in both modes. No case status was reused. All 25 selected
payloads per mode equal their unit 23 counterparts. Strict matches 25/25
against the pin. Fast matches 19/25. The same six files differ as in
the incremental build, covering 5MW Land QuadRotor, 5MW MRSemi and the
native and Python cases for EllipticalWing and HelicalWake. A file
mismatch here is distinct from a regression tolerance failure.

All six R7 rows matched [the archived hashes](cpu-r7.csv), including
the 705,024-byte frame reference and the driver binary payload and
high-precision text. Within each mode all three processes agreed.
Strict and fast text differed at 352 values, with maximum absolute
difference 2.274e-13. This check concerns the local Windows CPU subset.
The merged-tree suite, CUDA, the plain -O0 rotor-load issue and
cross-host equality remain separate.

### Reproduce the clean build check

Use the [Windows build recipe](../aerodyn-bld-nd-outs-set-out-param/unit.md#reproduction-and-remaining-scope)
through the Ninja build step, with a fresh BUILD and the current overlay.
The local directories were build-j4 and build-j4-review/results.
Use the same runtime PATH and working tree as the incremental Windows
checks. With the saved unit 23 system directory and frozen test oracle,
run from the repository root with a fresh OUT.

```sh
python -B tests/aerodyn-nodal-frame/check_clean.py "$PRIMARY" "$BUILD" \
    build-nodal-frame/system build-selection/r8/oracle.o "$OUT" \
    api smoke strict fast det compare
```

[Executable and DLL hashes](clean-binaries.json) identify this build.
The check compares exports, output records and test statuses.
Binary hashes may change on relink.

## Third blade and rounding reference · 2026-12-19

The [three-blade run](../aerodyn-rotor-loads/probe_modes.py) changed
only BldNd_BladesOut from 2 to 3 on copies of the active R8 HelicalWake
deck. The Windows pin and clean strict driver matched from the Time
header through both records, with 1,098 columns including time.
The original two-blade deck and all three new runs mark the unrelated
B1N9Clrnc column INVALID. It is excluded from the blade 3 statistics.
[Blade 3](blade3.csv) contributed six channels at 51 nodes, or 612
values. All strict values matched. Fast retained exact undisturbed
velocities. The three force channels had 19, 37 and 20 different
values respectively. The largest absolute force difference was
1.5461e-11 N/m and the largest channel-peak-normalized difference was
1.8783e-14. These are comparisons of two solver modes on Windows.

The [trigonometric reference](trig-rounding.csv) addresses a separate
question about the original Fortran results on the two hosts. At the
captured binary64 angle 0x1.0c152382d7365p+2 the cosine agrees.
The Linux sine is the nearest binary64 value. The Windows sine is
one ULP more negative. The [offline audit](../aerodyn-rotor-loads/audit_modes.py)
uses exact rational Taylor sums. Two consecutive sums bound the value
once the alternating terms decrease. Both endpoints round to the same
binary64 value. The conclusion concerns this sampled argument only.

The earlier Linux check covers the extracted Fortran loop and the
native C++ frame helper. No Linux solver run is claimed here. Preserve
the host-specific pin for strict comparisons. A common sine value would
change the result on at least one host. Cross-host bitwise equality
remains open. See the [reproduction commands](../aerodyn-rotor-loads/unit.md#reproduction-with-the-existing-fixtures).

## Dispatch guard and isolated P1, 2026-12-20

[Four paired R8 probes](frame_guards.py) complement the archived 408
projections without adding to their counts. Each starts with one blade,
one VUNDXP channel and one station. After setup the probes suppress
output by setting the requested count to zero (G1), the channel count
to zero (G2) or the station count to zero (G3). G1 and G2 return early.
G3 calls the frame helper. G4 also clears the physical blade count
after setup and skips the helper. Keeping zero stations prevents access
to an empty frame array. All four matched the pin and preserved sentinels.

[Guard counts](guard-coverage.csv) show both dispatch edges in each
instrumented build. G4 is synthetic. The pin caps requested blades at
the physical count during setup (lines 1335–1337), so a normal request
with zero blades returns earlier. The 408 projections alone cover 1/2
edges. This check closes the unit 23 dispatch gap only.

The P1 comparison measures ns per complete R8 frame call against the
extracted Fortran loop at the same blade count. The target is parity
(port/pin ≤ 1). [Raw pairs](polar-timing.csv) and [medians](polar-medians.csv)
use Windows GNU 16.2.0, -O3, -fopenmp, contraction off, one thread
pinned to logical CPU 0. Neither loop contains a parallel region.
The [build script](time_polar.py) removes the diagnostic trig return
from the Fortran wrapper. The wrapper retains its local hub assignment.
The [timer](time_polar.cpp) cycles through three archived Helix hubs,
checks both implementations bitwise at each size and checks the three-blade
case against the captured matrices. Other blade counts reuse those hubs
for a synthetic sweep. After 15000 warmup calls per implementation and
size, 20 pairs alternate the first implementation. Each batch makes
3 × floor(300000 / blades) calls, with output checks outside the timer.

Only one blade met the median target. At three blades the median
paired ratio was 1.0553 (27.06 ns pin and 28.58 ns port as separate
medians). Ratios vary across pairs, especially at one and two blades.
These timings exclude the dispatcher, solver and file I/O. P2 remains open.

With the Windows tools on PATH, run from this directory using fresh
output directories. The guards require the archived selection oracle,
nodal and lookup objects and both prior gcov reports. Timing requires
the active OpenMP Helix pin trace and the original OpenMP build cache.

```sh
python -B frame_guards.py "$PRIMARY" "$OUT/guards"
python -B time_polar.py "$PRIMARY" "$OUT/polar"
```

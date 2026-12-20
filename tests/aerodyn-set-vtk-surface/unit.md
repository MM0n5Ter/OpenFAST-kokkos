# AD_SetVTKSurface · Job 4 unit 9

[Placement](../../notes/aerodyn-set-vtk-surface-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:2611–2692.
`AD_SetVTKSurface(InitOutData_AD, u_AD, VTK_Surface, errStat, errMsg)`
takes AD_InitOutputType INOUT, AD_InputType TARGET IN, allocatable
AD_VTK_RotSurfaceType(:) INOUT, integer(IntKi) OUT and character(*)
OUT. Class B for each SiKi radius and all defined caller-visible state.
The port covers the tower radius loop only.

| Probe | Audit |
|---|---|
| T01 | No tower nodes, preserve the original zero-length allocation behavior. |
| T02 | Three nodes, 87.6 m nominal height, final node beyond physical top. |
| T03 | Translated non-axis-aligned coordinates and repeated base position. |
| T04 | Noncontiguous positions with guards on skipped columns. |
| T05 | Two rotors of different lengths, move profile data, then reuse preallocated surfaces. |
| T06 | Seeds 1 and 7, 200 variable-size cases per seed. Check exact angle-independent radii and input storage. |

N=1 would index station zero. N=2 or a coincident physical top and
base would divide by zero. These are outside the finite test domain.
The original top selection and division are retained.

## CPU evidence, 2026-12-17

The [Fortran entry](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
keeps the allocation and early return, physical height and diameter
calculation, warning and error handling, profile ownership and blade
fallback. For a positive node count it calls the R4 or R8 binding
in the [VTK translation unit](../../src/modules/kokkos/src/aerodyn-set-vtk-default-blade-params/vtk_blade.cpp).
That unit was already in CMake. Each iteration computes the norm
in ReKi, rounds it to SiKi and multiplies it by the SiKi taper.
The half-diameter uses the default-real precision. The output stays
SiKi. The Fortran interface permits a temporary for a strided mesh.

### A1–A8 and R1–R4

* [Public caller](l0_tower.f90) and [GNU harness](run_tower.py).
  Three pin self-comparisons and six ON/OFF suites passed the
  [405 cases](results.csv) per configuration. Each stream contains
  27,489 radii, 109,956 bytes and zero mismatched bits. The two
  random batches are deterministic. Serial R4, Serial R8 and Fortran
  OpenMP R8 were used. The four-thread configuration sets OpenBLAS
  threads to one. The endpoint mutation set only the final taper
  increment to zero and failed T02 at station 3 as expected.
* Each ON/OFF object retained all 19 module symbols and the exact
  module bytes of its corresponding unit 8 build. After preprocessing,
  OFF matched the previous overlay, and the public procedure matched
  the pin. No caller changed. Standalone unit 8 test links now
  include the current VTK object for new AeroDyn_IO builds.
* R2 remains partial for the parent. Serial R8 gcov with -O0
  reported 28/34 executable lines and 50/90 edges in the original,
  26/32 and 47/86 in the wrapper. The six lines without direct
  coverage perform the existing blade fallback, reached separately
  by MHK. Compiler-generated allocation branches also remain.
  The R8 tower C++ implementation reached 6/6 loop-function lines,
  both loop edges and all three entry lines. Its 405 calls exclude
  the empty tower and cached return and include a second rotor.
  The gcov output stream matched Release.
* Allocation and status semantics of the existing blade fallback
  are left unchanged. The synthetic public suite supplies profiles.
  The MHK case checks observed results of the fallback without
  extending the contract for undefined OUT values.
* The incremental [integration harness](system_tower.py) replaces
  AeroDyn_IO.f90.obj and vtk_blade.cpp.obj in copies of the SIMD
  archives. Both driver configurations, OpenFAST and the two DLLs
  contain the tower, cant and nodal bindings. The DLLs retained all
  22 OpenFAST and 12 ADI exports, including ordinals. No clean CMake
  rebuild or CUDA run is included.

### R5

[Capture inventory](r5.csv). The previous MHK input copies and
unmodified pin VTK files were reused. The two variants use dummy
blade coordinates and supplied profiles respectively. Separate
traced builds of the original and ON procedure recorded station
count, XYZ and radii after the loop. Each tower contained 13 stations.
All six records matched byte for byte. For each configuration and
variant the traced and uninstrumented ON files matched the 17 saved
VTK files, 102 uninstrumented files total including 12 tower frames.
The two decks share tower geometry. They test different blade paths.

The [direct replay](replay_tower.cpp) independently reconstructed the
taper from the original GNU streams and checked all 78 radii, input
bytes and sentinel guards under Linux GCC ASan and UBSan. Leak
checking was disabled. No device buffers or Slurm jobs were used.

### Reproduction

Run from the unit directory using Windows GNU Release builds and
absolute paths. PRIMARY is the original OpenFAST-kokkos directory.
ROOT is a new build directory beside build-cant-simd. For the
offline comparison keep a copy of the previous overlay AeroDyn_IO.f90
as ROOT/before.f90. The archived run used build-tower. Set CONFIG
to r4, r8 and omp in turn with one, one and four OpenMP threads.
Use OPENBLAS_NUM_THREADS=1. The original renamed object and saved
MHK fixtures come from PRIMARY/build-vtk-port and PRIMARY/build-vtk-r5.
The unit 8 SIMD build supplies the unchanged cant object.

```sh
python -B run_tower.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_tower.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_tower.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_tower.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

Use control and coverage modes only for r8. Then run link, det and
reg with system_tower.py. Allow regression to complete before timing.
The Windows launcher selected CPU affinity mask 0xf. Run exports
and [offline checks](audit.py) with Linux GNU tools and a fresh OUT.

```sh
python -B system_tower.py "$PRIMARY" "$ROOT" link
python -B system_tower.py "$PRIMARY" "$ROOT" det
python -B system_tower.py "$PRIMARY" "$ROOT" reg
python -B time_tower.py "$PRIMARY" "$ROOT"
python3 -B system_tower.py "$PRIMARY" "$ROOT" exports
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct system timing
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay_tower.cpp ../../src/modules/kokkos/src/aerodyn-set-vtk-default-blade-params/vtk_blade.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

### R6 and R7

[System inventory](cpu-r6.csv). Strict and fast each passed 16 new
cases. The unchanged aerodyn_utest binary does not link the tower
routine. Its bytes and saved status were checked before reuse. All
25 files per mode retained the prior SIMD build's channel payloads.
Strict matched 25/25 original payloads and fast matched 19/25.
The six existing differences are the two 5MW cases and native and
Python variants of EllipticalWing and HelicalWake. No header or unit
changes were observed.

[Independent processes](cpu-r7.csv). Six public caller runs linked
to the updated production archives matched the saved R8 stream, with
one, one and four threads per mode. The B1n2 driver payloads and
ES26.17E3 text repeated within each mode. The cross-mode comparison
still had 352 differences with peak absolute delta 2.274e-13.
B1n2 checks overall reproducibility. Tower-specific evidence comes
from the public caller and MHK captures.

### P1 setup time

[GNU OpenMP R8 procedure timings](setup-times.csv) compare the public
routine with a single tower and no blades. The [caller](time_tower.f90)
allocates a fresh surface per call, includes cleanup between calls,
and checks final radii outside each timed batch. The 13-station input
and expected radii come from the first original MHK trace. Other
sizes use synthetic sloping towers. Each size had one warm-up pair
and ten alternating measured pairs. The paired ratio is the median
of individual ON/pin ratios.

| Stations | Pin median ns | ON median ns | Paired ratio |
|---:|---:|---:|---:|
| 3 | 504.58 | 410.33 | 0.7705 |
| 13 | 861.28 | 438.04 | 0.4901 |
| 51 | 1912.86 | 290.19 | 0.1535 |
| 101 | 3801.17 | 603.47 | 0.1560 |
| 1001 | 34501.28 | 1710.06 | 0.0507 |

The original OpenMP R8 object calls NWTC TwoNorm in the station
loop. The new object retains the single scaling call and invokes
the host loop once. These are short initialization measurements.
They cannot establish P2 time-step performance. The scaled R8
check and CUDA remain open.

### P4 complete process

[Driver measurements](driver-pairs.csv) used the original OpenMP R8
build-nodal-gpin driver and the incremental ON driver in strict mode,
four OpenMP threads, one OpenBLAS thread and affinity 0xf. The
[launcher](time_tower.py) timed startup, the modified 0.2 s MHK case
and output. It verified all 17 VTK files after each process ended.
All 42 processes passed, including one warm-up pair. For the 20
measured pairs the pin median was 4024.55 ms and ON was 3992.89 ms.
The median paired ratio was 0.9995. Two pairs exceeded 1.10.
P4 passes by the paired median. No overall speedup is claimed.

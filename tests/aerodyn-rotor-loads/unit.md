# Hub and blade-root loads • Job 4 unit 14

[Placement and fusion](../../notes/aerodyn-rotor-loads-placement.md).
Pin 12fa3fc, AeroDyn_IO.f90:361–398. The public
[Calc_WriteOutput interface](../aerodyn-calc-write-output/unit.md)
is unchanged. Scope covers two matrix products at the hub and
two for each blade root with output channels. Class B for finite
physical inputs in the tested GNU Release builds.

The [Fortran code](../../src/modules/aerodyn/src/AeroDyn_IO.f90)
keeps both mesh transfer loops, hub accumulation, output indexing
and rotor power. The [host function](../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp)
reads a column-major 3 by 3 R8Ki orientation and two ReKi vectors.
It accumulates both dot products in double precision with contraction
off. Each component is converted to ReKi before power or channel
use. Both bindings reuse the existing translation unit. No state,
device transfers or new CMake source.

## Direct CPU checks, 2026-12-17

The [fixture](fixture.py) uses the existing output comparison
utilities with a new list of 406 cases. A repeated four-blade
fixture gives 408 paired evaluations per configuration.

| Probe | Contract |
|---|---|
| L01 | Two blades, independent oblique hub and root frames. Transposing the matrix in an isolated R8 control fails case 1 at AllOuts element 170. |
| L02 | Zero blades still evaluate the hub transformation. |
| L03 | Four blades, three calls with changing displacements and remap flags. |
| L04 | Vary the rotation, load scale, blade count, BEMT sample and wake mode. MHK cases keep the fixture's hub frame to preserve the buoyancy checks. |
| L05 | Check every AllOuts component, status, messages, induced velocity, transferred loads, map state and input sentinels against the renamed pin. |

[Results](results.csv). Pin, ON and OFF agree bitwise within serial
R4, serial R8 and Fortran OpenMP R8. Each saved stream contains
13 channels per call (hub force, moment, power and first root
force and moment). The complete comparison occurs in memory.
All six module files and 19 exported module symbols matched
unit 13. The first R8 OFF post-run check looked for the previous
OFF object under the optimized checkpoint. After locating the
reused original OFF object, the saved results passed offline.
Preprocessing OFF matched the previous overlay and the corresponding
pin load block. DLL exports retained 22 OpenFAST and 12 ADI entries.

### Plain -O0 mismatch and coverage scope

The plain GNU -O0 R8 coverage build **failed** the first paired
comparison at B2AeroFx (AllOuts index 176, comparison element 177).
The [diagnostic](diagnose.py) links the existing objects and saves
the first matrix row and global force from this case. The
[frame data](diagnostic.csv) show identical inputs in the two builds.

| R8 configuration | Candidate | Original |
|---|---:|---:|
| Plain -O0 | 89.74208968718037 | 89.74208968718034 |
| Release | 89.74208968718037 | 89.74208968718037 |

The two-ULP difference is consistent with contraction in the
unoptimized original's MATMUL path. Separate operations reproduce
the Release value and a fused reconstruction reproduces the plain
-O0 original. This does not identify the exact runtime instructions.
The [audit](audit.py) reconstructs both using the recorded doubles.
The production kernel keeps contraction disabled. No tolerance
was added. Plain -O0 equivalence remains open.

[Coverage](coverage.csv) uses two additional R8 builds with Fortran
-O0 -ffrontend-optimize and Fortran -O3 respectively, each with
-O0 C++ and gcov. Both passed all 408 comparisons and produced
the same stream as the Release pin. Each reached 26/26 lines
and 4/4 edges in the ON load block and 10/10 lines and 4/4 edges
in the R8 C++ function. The binding ran 1431 times (408 hub,
1023 roots). The pin reached 26/26 lines but only 30/40 edges
in the same region. Missing edges were attributed to the MATMUL
statements at 367, 372, 387 and 393. R2 for the pin remains partial.

## Actual loads and replay

The [probe](capture_loads.py) records frame index, direction
cosines, both global vectors and all six reported local components
in a private HelicalWake OLAF driver copy. It uses the short
unit 8 input with the blade angle column removed. The [36 records](r5.csv)
cover three output calls per configuration, each with frame 0
for the hub and frames 1 to 3 for the roots. Traced ON records
matched the pin byte for byte. Traced and ordinary ON driver text
matched the saved pin from the Time header.

The [Linux ABI replay](replay.cpp) reproduced all 216 components
bitwise with ASan and UBSan, leak checks disabled. Input bytes
and output guards stayed intact. An R4 control using single
precision throughout changed 20 of 72 components.

## Incremental integration

[R6](cpu-r6.csv). Both modes passed 16 fresh cases and reused
one byte-identical aerodyn_utest after verifying the absence of
Calc_WriteOutput and the new binding. All 25 payloads matched
unit 13 in each mode. Strict matched 25/25 original payloads.
Fast matched 19/25 with the same six existing differences.

[R7](cpu-r7.csv). Three processes per mode with one, one and four
threads reproduced the 42432-byte R8 stream. B1n2 binary and
high precision text matched within each mode. Cross-mode text
had 352 numeric differences with maximum absolute delta 2.274e-13.

[P4](driver-pairs.csv). Strict OpenMP R8, affinity 0xf, four OpenMP
threads and one BLAS thread. All 84 launches including warm-up
pairs matched the saved text. Both median paired ratios passed.

| Deck | Pin median ms | ON median ms | Median paired ON/pin | Pairs above 1.10 |
|---|---:|---:|---:|---:|
| HelicalWake | 119.71 | 114.81 | 0.9843 | 0/20 |
| MultipleHAWT | 400.13 | 399.55 | 0.9995 | 1/20 |

Clean CMake, isolated P1 timing, solver P2 step timing, scaled
validation and CUDA remain open.

## Reproduction

Use fresh ROOT and OUT directories. PRIMARY is the original
checkout. Keep unit 13's AeroDyn_IO.f90 as ROOT/before.f90.
Retain build-vtk-port under PRIMARY and the prior build-cant,
build-tower, build-blade-inputs, build-bemt-radius and
build-bemt-radius-simd checkpoints in this worktree. Use Windows
GNU tools, one BLAS thread and one, one and four OpenMP threads
for CONFIG r4, r8 and omp. From this directory, for each CONFIG
run the following in order.

```sh
python -B run_loads.py "$PRIMARY" "$ROOT" "$CONFIG" pin
python -B run_loads.py "$PRIMARY" "$ROOT" "$CONFIG" on
python -B run_loads.py "$PRIMARY" "$ROOT" "$CONFIG" off
python -B run_loads.py "$PRIMARY" "$ROOT" "$CONFIG" capture
```

For r8 only, use modes control, coverage, releasecov and inlinecov
separately. The plain coverage mode returns nonzero on this toolchain.
Run diagnose.py with PRIMARY and ROOT after the ordinary coverage
attempt. Keep the failed output. Then use these Windows commands.

```sh
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" link --loads
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" det --loads
python -B time_loads.py "$PRIMARY" "$ROOT"
python -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" reg --loads
```

Use Linux GNU tools for the offline checks.

```sh
python3 -B ../aerodyn-set-vtk-surface/system_tower.py "$PRIMARY" "$ROOT" exports --loads
python3 -B audit.py "$PRIMARY" "$ROOT" "$OUT" direct coverage diagnostic capture timing system
g++ -std=c++20 -O2 -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie replay.cpp ../../src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp -o "$ROOT/replay"
ASAN_OPTIONS=detect_leaks=0 "$ROOT/replay" "$ROOT"
```

## GNU debug arithmetic check · 2026-12-19

For same-host R8 load comparisons with debug symbols, use
`-O0 -g -ffrontend-optimize -ffp-contract=off` on both Fortran modules
and `-O0 -g -ffp-contract=off` on the C++ output kernel. With GNU 16.2
on Windows, the [debug caller](debug_loads.py) ran the current Job 4
AeroDyn_IO and the renamed pin with all 408 paired calls passing.
The 42,432-byte load stream matched the [Release pin](results.csv)
exactly. The caller used -fcheck=all and the remaining libraries came
from the R8 builds. This is a module comparison, not a Debug solver build.

The [fixed-size probe](matmul_probe.f90) isolates the projection in
12fa3fc modules/aerodyn/src/AeroDyn_IO.f90:387. Its first row uses
the original failing values. The other 256 matrices and vectors are
synthetic arithmetic inputs. The C++ binding comes from the clean
Release archive. All five Fortran configurations use -ffp-contract=off.

| Fortran flags | Imports _gfortran_matmul_r8 | Differences from C++ |
|---|---|---:|
| -O0 | yes | 264/771 |
| -O0 -ffrontend-optimize | no | 0/771 |
| -Og | yes | 264/771 |
| -O3 | no | 0/771 |
| -O3 -finline-matmul-limit=0 | yes | 264/771 |

The [results](matmul-modes.csv) separate optimization level from
library dispatch. All 264 projections that distinguish fused from
separate rounding followed the fused reconstruction when the GNU
runtime routine was imported. The remaining 507 agree either way.
The C++ kernel consistently followed separate rounding. This establishes
the rounding behavior of the probe on this toolchain. No specific
instruction inside the DLL was traced. Plain -O0 remains a known
mismatch. The recommended flags apply to this test and leave the
production flags, acceptance criteria and frozen source untouched.

### Reproduction with the existing fixtures

Use Windows GNU tools, the original R8 build PIN, the fresh Job 4 R8
build CLEAN and a new OUT directory. Run from the repository root.
The probe also uses the saved HelicalWake input and the R8 pin load
stream. The offline audit needs Python 3.10 or later and the saved
trigonometry records under build-nodal-frame.

```sh
L=tests/aerodyn-rotor-loads
python -B "$L/probe_modes.py" "$PIN" "$CLEAN" "$OUT" probe helix
python -B "$L/debug_loads.py" "$PIN" "$CLEAN" "$OUT/debug-final"
python -B "$L/audit_modes.py" "$OUT" build-nodal-frame "$OUT/report"
```

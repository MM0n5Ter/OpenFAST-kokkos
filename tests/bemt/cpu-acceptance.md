# BEMT and DBEMT CPU non-performance acceptance

**PASS within the tested CPU scope, 2026-12-11.** This is the shared
gate matrix for [BEMT](unit.md) and [DBEMT](../dbemt/unit.md).
It applies to the integrated scalar production overlay at bb8dd05
against OpenFAST 12fa3fc, r-test dfb039d. The local test and record
additions are included. GNU 16.2 Windows Release Serial R4, Serial R8
and OpenMP R8 are the tested configurations. No separate fast arithmetic
path is enabled for this port. PASS refers to the CPU part of a gate.
N/A identifies a condition outside this decision. FAIL in the effort
table denotes unavailable accounting evidence.

The complete project has **no all-backend sign-off**. A8 and R1 still
require CUDA evidence for that decision. No P gate is adjudicated here.
The standalone DBEMT batch experiment has no call site in AeroDyn.

## API

The [placement record](../../notes/bemt-dbemt-placement.md) preserves the
archive, build, binding, deck and VTK results. New checks read the existing
artifacts unless a distinct L0 case is identified below.

| ID | CPU verdict | Evidence |
| --- | --- | --- |
| A1 | PASS | All 1,284 pin module symbols retained in each of three matching AeroDyn archives. InterpolateDBEMTInput is Fortran-private. Existing callers and bindings built unchanged. |
| A2 | PASS | File inventory below. The overlay repository parent is 46ebb5d. The independent OpenFAST repository stays clean at 12fa3fc. |
| A3 | PASS | Full serial R8 build trees have identical DLL paths and exact PE export names and ordinals for all ten paths below. Prior OpenMP AeroDyn/InflowWind comparison also passed. |
| A4 | PASS | Per serial precision, 220 identical input files and 14 matching binary headers and payloads excluding generated descriptions. Channel names and units match byte-for-byte per harness §4. All 20 BAR initialization VTK files matched paths, arrays and bytes. |
| A5 | PASS | OFF serial R8 driver built and matched three high-precision outputs. All 1,284 OFF archive symbols matched. Isolated OFF R4/R8 modules retained the same 45 symbols. R4 ON compiled and ran. |
| A6 | PASS | Both saved JUnit files show ad_QuadRotor_OLAF and 5MW_Land_QuadRotor_DLL_WSt_OLAF passing. ad_MultipleHAWT exercises two turbines. New l0_dbemt_guards interleaves three live instances across eight updates each. Static C++ declarations in the integrated files are functions. No mutable per-instance globals. |
| A7 | N/A | Fortran owns and copies host state. No device-resident state. Repeated and backward steps are still checked in l0_dbemt. |
| A8 | PASS (CPU) | openfast-overlay-omp/CMakeCache.txt points to kokkos-omp-install. Its KokkosConfigVersion.cmake reports 5.3.0. build.ninja uses -std=c++20 and -fopenmp. ofk_kernels.cmake requests 5.3...<6. CUDA H100 remains unverified. |

A2 uses `git diff --name-only 46ebb5d HEAD`, `git status --short` and
`git -C deps/openfast status --short`. The upstream pin is not a commit
in the overlay history. Allowed changes for this unit are:

- src/modules/aerodyn/src/{BEMTUncoupled,DBEMT,mod_root1dim}.f90
- src/modules/kokkos/ofk_kernels.cmake, src/modules/kokkos/src/bemt/bemt_projection.cpp
  and src/modules/kokkos/src/dbemt/{dbemt_step.cpp,dbemt_discrete.hpp,dbemt_batch.hpp}
- tests/bemt/ and tests/dbemt/ harnesses, scripts and cards, notes/README.md,
  notes/bemt-dbemt-placement.md and tools/cost/ledger.csv.

Local AGENTS.md and .agents/ predate the work and are excluded from the
change set.

A3 uses GNU objdump on PE binaries. Paths are relative to each paired
build. The scope is generated libraries under modules and glue-codes,
including staged copies. External runtime DLLs and r-test fixtures are
outside that scope.

| DLL path | Matched exports |
| --- | ---: |
| glue-codes/labview/libwavetanktesting_c_binding.dll | 30 |
| modules/aerodyn/libaerodyn_inflow_c_binding.dll | 12 |
| modules/hydrodyn/libhydrodyn_c_binding.dll | 5 |
| modules/inflowwind/libifw_c_binding.dll | 5 |
| modules/moordyn/libmoordyn_c_bind_static.dll | 5 |
| modules/moordyn/libmoordyn_c_binding.dll | 5 |
| modules/openfast-library/libopenfastlib.dll | 22 |
| modules/seastate/libseastate_c_binding.dll | 14 |
| modules/wavetanktesting/libmoordyn_c_bind_static.dll | 5 |
| modules/wavetanktesting/libwavetanktesting_c_binding.dll | 30 |

## Regression

| ID | CPU verdict | Evidence |
| --- | --- | --- |
| R1 | PASS (CPU) | Class B bit checks on both seeds 1 and 7, 200 randomized cases per sweep plus fixed cases. Serial R4/R8 and OpenMP R8. CUDA excluded. |
| R2 | PASS (ported guards) | Scope and checks below. This does not assert complete source-file coverage or all possible runtime faults. |
| R3 | PASS | Both cards record the eight default-kind hits from literal-kinds.py, threshold neighbors, warning and cap tests and R4/R8 agreement. |
| R4 | PASS | New guard-only cases passed 6/6. BEMT and DBEMT write fixed-size output vectors. DBEMT also updates in-place state. No OLAF Uind accumulator exists in these interfaces. |
| R5 | PASS (R8) | Real AeroDyn captures cover 2D, a copied polar 145-node deck and all DBEMT modes, including history at step 6. Both candidate and renamed pin matched captured bits. OLAF wake geometry does not drive the BEM solver. |
| R6 | PASS | Both AeroDyn unit checks passed. Paired 209-test serial R8 suite had 185 passes and 24 failures on each side, zero new failures. Fourteen paired Python retries passed. Ten common failures remain, detailed in the placement record. |
| R7 | PASS | Nonempty MD5 checks for each dumped subset at 1/1/4/4 threads. Independent saved four-thread overlay ad_MultipleHAWT T1 and T2 files also match byte-for-byte between build-bemt-p4-2 and build-bemt-p4-2-repeat, including descriptions. |
| R8 | N/A | This gate concerns long-time free-vortex wake drift after reordered wake arithmetic. No wake integrator or wake summation changed. The OLAF regression cases remain included in R6. |

### R2 audit against pin source lines

| Pin file and lines | Cases and outcomes |
| --- | --- |
| BEMTUncoupled.f90:115–132,250–279,1200–1261 | l0_bemt velocity, projection and hub/tip grids cover drag and loss flag combinations, signed and reverse flow and both models. |
| BEMTUncoupled.f90:513–711,714–847 | test_induction fixed and seeded calls, reverse flow, momentum, rotation, Buhl, singular k, cosine tolerance, unit axial and negative-unit tangential limits, perpendicular yaw. |
| BEMTUncoupled.f90:850–856,878–964,985–1028,1040–1092,1160–1195 | Coefficient and high-load loops, zero quadratic denominator, quartic and Glauert root selection, both angle signs and zero H. |
| mod_root1dim.f90:158–219 | Existing step grids plus new full solver traces. Actual pin solver compiled with module rename only. The test supplies analytic residuals in place of airfoil evaluation to drive both solvers through the same brackets. |
| DBEMT.f90:303–398,403–497 | First update, nonzero state, both input samples, local and fixed radius, all three modes, first and suppressed warnings, 100-second cap. |
| DBEMT.f90:500–585,587–874 | Before/after output, rejected discrete derivative, continuous derivative, RK4 startup, AB4 and ABM4, repeated and backward steps, duplicate-time fallback and extrapolation. |

The archived BEMT gcov report shows all 110 branch directions taken
in the 13 listed routines checked by check_cpu_coverage.py. The one
other reached routine with a missing direction is the unchanged
getNewPhi zero-vector guard at BEMTUncoupled.f90:1274. Whole-file line
coverage remains 59.09%. DBEMT has all branch sites reached across
eight checked routines (190 reported directions). The original file
has 95.47% line coverage. The 12 unexecuted lines are allocation failure
handlers in DBEMT_Init, outside the migrated arithmetic. Compiler/runtime
fault paths and all error-propagation outcomes are not claimed.
Unchanged BEMT.f90 bracket selection and AeroDyn.f90 sample scheduling
remain system-level coverage, outside the extracted kernels.

The new solver check compared 248 complete traces per build, including
the final root, every evaluation point, count, validity and status.
All six pin decisions at lines 158, 160, 177, 185, 209 and 211 took both
directions. R8 serial recorded 190 positive and 160 negative minimum
steps. The unchanged diagnostic, optional argument and unbracketed
paths are outside the step port. The analytic residual module belongs
only in the isolated test directory.

### R4 and A6

l0_bemt_guards places the two-component relative velocity in the middle
of a four-element array for six angles and checks both guards and the
pin result. l0_dbemt_guards uses three separate mode instances and three
reference instances, rotates call order, and updates only (2,1) on a
3 by 2 grid. Both output guards, both velocity vectors, initialized flags,
history indices and all four mode-3 history entries are checked. The
active node uses the oracle and five untouched nodes use pre-call snapshots.
The shared time constants use the oracle because each call updates them.

### Reproduction

Use the saved build trees for read-only audits. The new guard cases can
be run independently after building their targets. The solver script
requires a fresh destination for each GNU build. These commands show R8,
with r4 and omp substituted for the other two configurations.

```sh
python tests/bemt/check_cpu_exports.py build-bemt-full-resume/pin build-bemt-full-resume/overlay
python tests/bemt/check_cpu_coverage.py build-cpu-l0/bemt-final-cov/BEMTUnCoupled_ref.f90.gcov build-cpu-l0/dbemt-cov/DBEMT_ref.f90.gcov
ctest --test-dir build-cpu-l0/bemt-r8 -R '_guards$' --output-on-failure
ctest --test-dir build-cpu-l0/dbemt-r8 -R '_guards$' --output-on-failure
python tests/bemt/solver_coverage.py ../openfast-pin-r8 build-solver-r8
```

## Placement, fusion and exclusions

| ID | Verdict | Applicability |
| --- | --- | --- |
| L1 | FAIL for device placement | Node work scales with blade span and rotor count, independent of wake population. Retain host placement. |
| L2 | PASS | Runs in per-step induction and state update. |
| L3 | FAIL for device placement | Inputs live on the host. No transfer-budget evidence for a device move. |
| L4 | FAIL for device placement | The enclosing solve depends on host AirfoilInfo, UA and Fortran solver control. |
| F1 | N/A | No proposed producer-consumer kernel fusion. |
| F2 | N/A | No fused variant. |
| F3 | N/A | No packing counter transformation. |
| F4 | PASS | Update, output and derivative calls remain independently callable. |
| F5 | N/A | No fused kernel replaces a reference kernel. |
| P1–P6 | N/A to this decision | Performance is excluded by request. Prior results and local slowdowns remain on the cards. |

L1–L4 are prerequisites for device placement. Their outcome requires
the current host placement and does not fail the CPU acceptance decision.

## Effort records

| ID | Verdict | Evidence or limitation |
| --- | --- | --- |
| E1 | PASS | Three pin files contain 1,343 / 925 / 235 physical lines. Overlay Fortran diffs add 270 / 196 / 43 lines and remove 0 / 5 / 0 respectively. C++ and headers add 598 lines, including 31 experimental batch lines. Counts include comments and guards. |
| E2 | FAIL | Ledger rows exist. Codex token breakdown and USD (API-equivalent) are unavailable. |
| E3 | PASS for this follow-up | One user instruction, no manual technical intervention or request for an override. |
| E4 | N/A | No tools/gate.sh in this checkout. Direct checks and CTest are recorded above. |
| E5 | FAIL | Local elapsed time recorded. Active hours, human minutes and final merge date unavailable. |
| E6 | FAIL | No GPU jobs. Local CPU core-hours unavailable. |
| E7 | N/A | End-of-unit rates require missing effort data. |

These reporting gaps remain visible separately from CPU correctness.

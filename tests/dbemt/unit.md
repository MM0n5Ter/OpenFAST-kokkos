# DBEMT unit card

Status: the host C++ finite-difference update and continuous derivative pass the initial L0 comparison. See [BEMT/DBEMT placement](../../notes/bemt-dbemt-placement.md).

- Baseline: OpenFAST `12fa3fc`, `modules/aerodyn/src/DBEMT.f90` and the existing `DBEMT_Types`. Snapshot the public declarations and exact signatures from the pin before editing.
- Caller: `BEMT.f90` calls initialization, reinitialization, node updates, output and derivatives. Preserve the caller signature, Fortran indexing, `ErrStat/ErrMsg`, state ownership and history. Preserve the `OPENFAST_KOKKOS=OFF` path.
- L0: rename the pinned module to `DBEMT_ref`, share `DBEMT_Types`/NWTC with the candidate, and compare two separately initialized instances before introducing any C++ change. Run the fixed DBEMT cases in the audit table, followed by seeded inputs. Compare both components after each step, including history for mode 3 and a reset/replay.
- Equivalence target: class B on the strict CPU path for updated velocities and continuous state history, pending ref-vs-ref stability. Record error codes and message behavior.
- System checks: build and run `aerodyn_utest`. Select OpenFAST r-test decks with `Wake_Mod = 1` and confirm enabled constant, variable and continuous DBEMT modes from their actual AeroDyn inputs. Record case names and tolerated errors once the pinned r-test data is available.
- API and performance: compare exported symbols and preprocess the OFF path against the pin. Profile before selecting the C++/Kokkos boundary and report whole-case wall time alongside any isolated kernel timing.
- Resume: extend L0 coverage, build and test the full overlay, and profile the pinned BEMT/DBEMT path. System gates have not been run.

## Running the initial L0 baseline

Use a pinned, serial GNU Fortran build with the static libraries
and module files available. Use the same compiler for the harness.

```sh
cmake -S tests/dbemt -B build/dbemt-l0 -DOPENFAST_PIN_BUILD=/path/to/serial-r8-pin
cmake --build build/dbemt-l0
ctest --test-dir build/dbemt-l0 --output-on-failure
```

The driver compares the DBEMT overlay against the pinned Fortran module
renamed to `DBEMT_ref`. It advances all three modes through
a fixed input ramp and repeats after reinitialization. It compares both state
components bitwise and includes the integration history for mode 3. The
additional fixed cases and seeded inputs above are follow-up coverage.
Verified on Windows with GNU Fortran 16.2.0, CMake 3.31.8 and OpenBLAS 0.3.34. The pin was built in Release with DOUBLE_PRECISION=ON and OPENMP=OFF. CTest passed 1/1 for pin versus the renamed reference across modes 1, 2 and 3.

## First implementation

Modes 1 and 2 call a host C++ kernel for the two-component state update.
Fortran supplies the time constants and the decay factors computed in its
original precision. The original public procedures and types are reused. Mode
3 calls the host C++ derivative through the original Fortran RK4 and ABM4
integrators. Fortran retains the mode check, time constants and history.
The host kernel is registered with the existing `ofk_kernels` target and does
not launch a Kokkos kernel. The stand-alone harness builds just the DBEMT
overlay and this C++ source.

The overlay-versus-reference CTest passed 1/1 in the same serial R8 Windows
environment. Full OpenFAST regression and performance remain pending.

## R4 and extended L0 checks

Both serial R4 and R8 pass against the pinned reference. The R4 build
keeps the original mixed precision: DBEMT states and their derivatives
use R8Ki, while inputs and local filter coefficients use ReKi. Coverage
also includes both time constants, CalcOutput before and after state
initialization, direct derivatives and the error when derivatives are
requested in either discrete mode.

The [AeroDyn driver regression](../bemt/unit.md#aerodyn-driver-regression) covers DBEMT modes 1–3 against the local R8 pin.

[Coupled OpenFAST cases](../bemt/unit.md#coupled-openfast-regression) also passed for modes 1–3, including mode-3 linearization.

## Continuous-mode integration updates

The final weighted state update in RK4, the AB4 predictor, and the
Adams-Moulton corrector now evaluate in host C++ for both state vectors.
Fortran still coordinates interpolation, derivative calls, RK4 stage
construction and the derivative history. The state arrays stay R8Ki
in both precision builds.

R4 and R8 L0 passed, including startup, multistep integration history
and reset. The OFF preprocessed DBEMT source matches the pin ignoring
blank lines. The updated serial R8 executable passed the upstream
`Fake5MW_AeroLin_B1_UA4_DBEMT3` linear comparator, and its fresh time
series and four linearization files matched the pin after excluding
generation metadata. The official AeroDyn driver regression
`ad_BAR_SineMotion_UA4_DBEMT3` also passed after rebuilding.

## RK4 intermediate states

The host C++ path now scales the first three RK4 derivative vectors and
constructs their intermediate states. The final weighted update also
scales the fourth derivative. Fortran retains input interpolation,
derivative-call sequencing and Adams history management.

Serial R4 and R8 L0 passed, and OFF preprocessing matched the pin with
blank lines ignored. The rebuilt serial R8 AeroDyn driver and coupled
OpenFAST passed the official mode-3 driver and linearization regressions.
Fresh mode-3 time series and linearization outputs matched the local pin
after removing their generation metadata. No performance measurements
were taken for this change.

## Serial DBEMT node-update microbenchmark

Compared `DBEMT_UpdateStates` with its renamed Fortran pin in a single
Windows Release R8 process. Each run started with reinitialized state
and performed 20,000 steps on three blades with 19 nodes each, for
1,140,000 update calls. Inputs varied periodically in induced velocity,
disk speed and disk induction. Timings include input preparation,
status checks and node updates. For each mode the variants alternated
order over seven pairs and the first pair was discarded. Final state
checksums agreed in every pair.

| Mode | Pin median (ns/node update) | Overlay median (ns/node update) | Paired overlay / pin median | Range |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 96.37 | 87.39 | 0.891 | 0.838–0.977 |
| 2 | 105.34 | 88.96 | 0.873 | 0.770–1.111 |
| 3 | 777.19 | 759.37 | 1.019 | 0.666–1.577 |

Mode 1 was faster in each measured pair. Mode 2 had a lower median but
included a slower pair. Mode 3 did not show a stable direction, and the
measurements do not isolate interpolation, history management or call
overhead. This is a synthetic serial probe, not a system speedup claim.

## Mode 3 call-path audit

These counts are from the source for one successful UpdateStates call
on a blade node. They are not sampled durations.

| Node update | Input interpolations | Derivative calls | Fortran-to-C++ calls |
| --- | ---: | ---: | ---: |
| RK4 startup, n <= 2 | 4 | 5 | 10 |
| ABM4 steady state, n > 2 | 2 | 2 | 6 |

During steady state the two-component induced and reduced state
vectors call the same predictor separately and then the same corrector
separately. Each pair can share one boundary crossing without moving
interpolation or history ownership. The history shift occurs only on
a new step index, and a repeated index proceeds without shifting.
The weights and interpolated inputs need to stay identical when
testing an integration-boundary change.

## Combined Adams update calls

Each AB4 predictor and each Adams-Moulton corrector now handles both
state vectors in one C ABI call. The steady-state mode-3 path drops
from six Fortran-to-C++ calls per node to four, including the two
existing derivative calls. Arithmetic and history ownership are unchanged.

Serial R4 and R8 L0, OFF preprocessing, the mode-3 upstream AeroDyn
driver regression, and the upstream coupled linearization comparator
passed. Fresh mode-3 time series and all four linearization outputs
matched the pin when excluding generation metadata.

The existing serial node-update benchmark was rerun with both the
previous and new executables. For mode 3, the paired median overlay
to pin time ratio was 0.971 before and 0.970 after (ranges 0.929–1.016
and 0.896–1.018). This did not establish measurable improvement from
combining the calls.

## Repeated and backward step indices

The serial R4 and R8 L0 cases now exercise mode 3 after multistep startup
and after reset. Repeating the final step index refreshes the newest
derivative without shifting earlier derivative entries. Passing an older
step index returns the upstream fatal status and message while preserving
the step index, dynamic state and derivative history. Both builds passed
the expanded test.

## Variable time-constant limits

Mode 2 L0 exercises high disk axial induction and low disk inflow
independently. Both warnings match the reference status and text on
the first call and are suppressed on the repeat call. The resulting
state and both time constants match bitwise, including the 100-second
tau1 cap for low inflow. R4 and R8 passed.

The mode-2 tau1 formula and cap now run in host C++. Fortran retains
both input clamps and their shared warning flag. It passes the original
literal coefficients in ReKi so the arithmetic keeps the build's
rounding. R4 and R8 L0, OFF preprocessing, and the fresh R8
ad_5MW_GSPotent upstream regression passed. Its decoded outputs
matched the local pin exactly. No timing was taken for this change.

## Secondary time constant

Host C++ computes the radial ratio factor and tau2. Fortran still
selects configured span ratios for modes 1 and 3 and the current input
span ratio for mode 2. The L0 test now uses different values for these
sources and checks which enters the update. R4 and R8 L0 passed.
The rebuilt R8 AeroDyn driver passed ad_BAR_SineMotion, ad_5MW_GSPotent
and ad_BAR_SineMotion_UA4_DBEMT3, with identical decoded outputs
against the local pin. OFF preprocessing matched the pin ignoring
blank lines. No coupled timing was taken.

## Combined RK4 final update

Both state vectors now share the final RK4 C ABI call. For the current
source this removes one startup boundary crossing per node; it does
not change the steady-state Adams call count. R4 and R8 L0 passed, as
did the upstream R8 mode-3 driver and coupled linearization comparators.
The first comparison with a previously saved pin matrix again showed
a 1.319e-11 maximum difference. Fresh paired runs matched in decoded
time series and numeric entries of the coupled linearization matrix.
No timing measurements were taken.

## Adams history shift

Host C++ now shifts both derivative vectors when Fortran detects an
increasing step index. The Fortran step-index policy and storage
ownership are unchanged. R4 and R8 L0 passed, including reset, repeated
steps without a shift and rejection of a backward step. The R8 upstream
AeroDyn mode-3 regression passed, and its decoded series matched the
pin. OFF preprocessing matched the pin ignoring blank lines.
No coupled regression or timing was performed for this change.

The Adams history-shift follow-up rebuilt the serial R8 OpenFAST
executable. Fresh pin and overlay runs of
`Fake5MW_AeroLin_B1_UA4_DBEMT3` matched in the 111-sample time series
and all four linearization files after removing generation metadata.
The overlay passed both upstream comparison scripts for that case.

## Two-point continuous input interpolation

The RK4 and Adams paths now compute the two-point interpolation weights and
result in host C++. The time offsets and weights use double precision in
both builds. The wrapper keeps the generated Fortran fallback for duplicate
times or other input sizes. Both R4 and R8 L0 passed, including a check that
duplicate times preserve the upstream fatal status, message and state.

The rebuilt serial R8 AeroDyn and coupled mode-3 linearization comparators
passed. Fresh paired coupled time series and all four linearization files
matched after excluding generation metadata. OFF preprocessing matched the
pin ignoring blank lines. No timings were taken.

An additional replay starts at 2^20 seconds, where the 0.05-second step
is smaller than single-precision timestamp spacing. The mode-3 second
input sample is placed three quarters of the way through each step, so
the final RK4 stage and Adams corrector use extrapolation. The R4 and
R8 L0 comparisons against the pinned Fortran implementation both passed.

An archive symbol check on the serial R8 build found all 45 original
GNU Fortran global definitions across BEMTUncoupled, DBEMT and
mod_root1dim. The overlay adds one global definition for the
Fortran-private helper `InterpolateDBEMTInput`. The archive symbol sets
therefore differ even though the original definitions are present.

Both serial R8 AeroDyn/InflowWind C-binding DLLs built successfully on
Windows. Their PE export tables match in all 12 names and ordinals.
The private interpolation helper is absent from the DLL export table.
This was a static comparison of the interface.

On the same builds, Python loaded both DLLs and resolved all 12 C
functions. The pinned pyOpenFAST wrapper successfully called
`ADI_C_PreInit` for one turbine and `ADI_C_End` on both DLLs, with zero
error status after each call. Rotor setup and time stepping remain
outside this smoke check.

The pinned `py_ad_MHK_RM1_Fixed` Python driver subsequently ran all
20 steps with both DLLs, exercising BEMT and DBEMT mode 2 through the
AeroDyn/InflowWind C interface. The 36 output channels at 21 times
and the final 64 nodal 6-by-6 added-mass matrices matched exactly.
Both runs passed the driver's stored added-mass reference check.
The local run substituted an ASCII XML reader for the unavailable VTK
Python package and selected the two DLLs explicitly in scratch copies
of the case.

The OpenMP R8 AeroDyn/InflowWind C-binding DLL also built for both the
pin and overlay. All 12 PE export names and ordinals matched. The pinned
pyOpenFAST wrapper loaded both libraries and returned zero error status
for one-turbine `ADI_C_PreInit` and `ADI_C_End` on both. This OpenMP
check covered interface loading and lifecycle calls.

The 20-step `py_ad_MHK_RM1_Fixed` differential run also passed with
the R8 OpenMP DLLs, using four OpenMP threads and one OpenBLAS thread.
Both builds passed the stored added-mass reference check. The 36
channels at 21 times and all 64 final nodal 6-by-6 matrices matched
exactly. The run used the same local ASCII VTK reader as the serial
comparison and collected no performance measurements.

For each build, the serial and four-thread runs also produced identical
formatted channel files after excluding the generation timestamp.
Their added-mass output files matched byte for byte.

## Experimental discrete batch kernel

`dbemt_batch.hpp` updates a caller-owned Kokkos View in the selected
execution space, with one work item per blade node. It shares the
scalar arithmetic for modes 1 and 2 and takes prepared time constants
and decay factors as inputs. The AeroDyn time loop still uses the
scalar interface. The prototype leaves initialization, diagnostics,
state ownership and mode 3 on their current paths.

Configure the DBEMT test with `-DOFK_TEST_DBEMT_BATCH=ON` and
`-DKokkos_ROOT=/path/to/kokkos`, in addition to the matching pinned
build settings. Run `ctest -R l0_dbemt_kokkos_batch --output-on-failure`.
The test uses the Kokkos default execution space and compares 0, 1,
and 257 nodes in both precisions to the scalar C ABI. Serial and
four-thread OpenMP passed bitwise. For a CUDA configuration use the
matching CUDA-enabled Kokkos install and its `nvcc_wrapper` as the
C++ compiler. CUDA compilation and device execution are unverified.

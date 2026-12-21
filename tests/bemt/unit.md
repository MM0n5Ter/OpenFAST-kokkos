# BEMT lift and drag projection

## CPU non-performance verdict, 2026-12-11

**PASS for the integrated host path at bb8dd05.** The
[formal matrix and evidence](cpu-acceptance.md) are part of this card and
supersede earlier pending CPU entries. Scope is Serial R4/R8 and
OpenMP R8. No production code changed during closeout.

| IDs | Decision |
| --- | --- |
| A1, A2, A3, A4, A5, A6 | PASS for CPU. See archive, scope, DLL, I/O, OFF and multi-instance evidence. |
| A7, A8 | A7 N/A for host state. A8 PASS for CPU only. H100 unverified. |
| R1, R2, R3, R4 | PASS for CPU, with R2 limited to the migrated guards. The new solver check compares full Brent traces. l0_bemt_guards checks both ends of the velocity output. |
| R5, R6, R7, R8 | R5 PASS for R8 captures, R6 and R7 PASS. R8 N/A to this scalar port. |
| L1, L2, L3, L4 | L2 PASS. L1, L3 and L4 FAIL for device placement. Keep the host implementation. |
| F1, F2, F3, F4, F5 | F4 PASS. Others N/A without fusion. |
| P1–P6 | Excluded from this decision. |
| E1–E7 | See shared effort table. No human technical intervention in this follow-up. Cost and active-time reporting remain incomplete. |

- Boundary: `BEMTUncoupled.f90:250` at pin `12fa3fc`. Keep the public signature, drag flags and tangential sign convention. Fortran evaluates sine and cosine in the original precision. Host C++ projects lift and drag without FMA.
- Callers: BEMT output (`BEMT.f90:1405`) and induction residual (`BEMTUncoupled.f90:415`). This is a small host operation on the existing dependency path. Root solving and other BEMT paths still use upstream Fortran.
- L0: serial R4 and R8 pass against a renamed Fortran reference. The fixed matrix has 144 cases across all four drag-flag combinations, signed zero, positive and negative angles, and zero and nonzero coefficients. Both outputs must match bitwise.
- API: the preprocessed OFF source matches the pin with blank lines ignored. System regressions and performance are pending.

```sh
cmake -S tests/bemt -B build/bemt-l0 -DOPENFAST_PIN_BUILD=/path/to/serial-pin
cmake --build build/bemt-l0
ctest --test-dir build/bemt-l0 --output-on-failure
```

## Relative velocity for unsteady aerodynamics

`GetRelativeVelocity` at `BEMTUncoupled.f90:115` now computes the axial and
tangential components in host C++. Fortran retains the cant-angle cosine and
`TwoNorm`. `SetInputs_for_UA` uses the routine for both BEM variants
(`BEMT.f90:2383,2386`).

L0 adds 2,700 input combinations spanning reverse and zero flow, both signs
of cant, velocity correction, and induction factors at the 1 and -1
boundaries. Both components and their norm match the pinned Fortran bitwise
in serial R4 and R8.

## AeroDyn driver regression

On Windows with GNU 16.2.0, OpenBLAS and Kokkos 5.3.0 Serial, both the
pinned serial R8 driver and the overlay driver completed the following
cases from pinned r-test `dfb039d`.

| Case | DBEMT mode | Output channels | Samples |
| --- | ---: | ---: | ---: |
| ad_BAR_SineMotion | 1 | 126 | 70 |
| ad_5MW_GSPotent | 2 | 370 | 2,400 |
| ad_BAR_SineMotion_UA4_DBEMT3 | 3 | 126 | 188 |

The binary output headers, channel names, units, time information, scaling and
packed sample data match byte for byte after excluding the description string.
These are AeroDyn driver comparisons against the local pin, with full OpenFAST
regressions and performance still pending.

## Hub and tip loss

`getHubTipLossCorrection` (`BEMTUncoupled.f90:1200` on the pin) now
computes the Prandtl factors and their product in host C++. The original
Fortran geometry, near-zero test and 3D positive-inflow gate supply the
inputs. The strict host path keeps the original per-factor clamp and
disabled-factor defaults.

The serial R4 and R8 L0 comparison includes 4,608 loss cases per build and
matches bitwise. Cases cover both BEM variants, all flag combinations, zero
and signed angles, and both sides of the clamp. The three pinned AeroDyn
driver decks above were rerun, along with a local copy of
`ad_BAR_SineMotion` set to `BEM_Mod = 2` (126 channels, 70 samples).
The four R8 binary outputs match the local pin except for the description.

## Tangential induction ratio

Both BEM variants call `getTangentialInduction` (pin
`BEMTUncoupled.f90:666`). The host C++ kernel computes the nonsingular
`kp` expression, including the momentum yaw correction. Fortran still
owns the singularity tests, reverse-flow sign and final `ap` conversion.
The kernel forms `4*F` in ReKi before the remaining R8Ki operations.

The test-only reference exposes the private routine without changing
its body. L0 compares both `kp` and `ap` bitwise in 648 combinations
per precision, including reverse flow, zero cosine, momentum off/on,
axial induction of one and the `kp=1` guard. Both R4 and R8 passed.
The four serial R8 AeroDyn driver outputs again matched their pinned
counterparts byte for byte except for the description string.

## Induction residual

The final residual expressions in `inductionFactors0` and `inductionFactors2`
run in host C++. Fortran still owns the induction state, solution validity,
near-singular predicates and Brent iteration. The 2D path computes Vy/Vx in
the original ReKi precision before promotion.

The R4 and R8 L0 drivers each exercised 240 calls across the two routines,
comparing the residual, four induction outputs and validity flag against
the pin. All matched bitwise. The serial R8 AeroDyn driver rebuilt and the
four regression cases again matched the pin except for the output
description. Preprocessing the OFF build still matches the pin with
blank lines ignored.

## 2D axial induction

The 2D axial induction factor in `inductionFactors0` now uses host C++
for the momentum, Buhl and propeller-brake formulas. Fortran still
determines the flow region, evaluates the singularity predicates and
sets the validity flag. The Buhl correction keeps its ReKi intermediates.

The expanded induction L0 matrix covers 400 calls per precision across
the two BEM variants. Both R4 and R8 match the pin, and all four serial
R8 AeroDyn driver outputs again match the pin except for the description.
The preprocessed OFF source matches the pin with blank lines ignored.

## 3D axial induction

In `inductionFactors2`, the host C++ path computes local solidity, corrected
axial velocity, the corrected loading parameter and the low-load axial
induction formula. It also fills the Glauert quartic coefficients. Both
cant cosines are computed by Fortran in their original kinds, and the
R4 path keeps the original rounding of the blade-chord product and
corrected axial velocity. The empirical thrust branch and the quartic
root solve and selection remain in Fortran.

Both precision builds passed the 400-call induction L0 matrix, including
the 3D cases with momentum correction enabled and disabled. All four R8
AeroDyn driver cases again match the pin except for the description string.
The preprocessed OFF source matches the pin with blank lines ignored.

## High-thrust continuation coefficients

The host C++ path in `getEmpiricalCoefficients` computes thrust and slope
at the critical induction, applies the skewed thrust floor at unit
induction and solves for the three quadratic coefficients. Fortran
retains the critical-induction lookup and the yaw power expression so
the pin's default-real exponent precision is preserved. High-thrust
root solving and selection still run in Fortran.

The 40 direct coefficient cases per precision match the pin bitwise
in R4 and R8, including the two momentum conventions, yaw values near
90 degrees and four loss factors. All four R8 AeroDyn driver outputs
again match the pin except for the description string. The preprocessed
OFF source matches the pin with blank lines ignored.

## High-thrust axial induction

The quadratic branch in `axialInductionFromEmpiricalThrust` evaluates its
selected root in host C++. Fortran retains the denominator tolerance,
flow-angle sign test and the tangential phase-out factor. In the quartic
branch, C++ assembles the five coefficients and Fortran solves and selects
the roots as before.

Both R4 and R8 passed the 90-case direct high-thrust matrix, which compares
the selected axial induction and phase-out factor bitwise for the quadratic
and quartic paths. The four R8 AeroDyn driver outputs match the pin except
for the description. The OFF preprocessed source matches the pin with blank
lines ignored.

The quadratic and quartic tangential induction phase-out expressions now
also run in host C++. Fortran still selects the phase-out branch and handles
the unit-induction and negative-load guards. The existing 90-case high-thrust
matrix passed in R4 and R8, and the four R8 AeroDyn outputs again matched the
pin except for the description. OFF preprocessing matched after omitting
blank lines.

## Coupled OpenFAST regression

Built the `openfast` executable from the original pin and from the overlay
in Release R8 with GNU 16.2.0 and OpenBLAS on Windows. The overlay uses
Kokkos 5.3.0 Serial. Ran three unmodified input decks from r-test `dfb039d`
with `Wake_Mod = 1`. The local pin and overlay both terminated normally.

| Case | DBEMT mode | Output channels | Samples |
| --- | ---: | ---: | ---: |
| AWT_YFix_WSt | 1 | 30 | 501 |
| MHK_RM1_Fixed | 2 | 40 | 1,501 |
| Fake5MW_AeroLin_B1_UA4_DBEMT3 | 3 | 34 | 111 |

All three `.outb` files matched byte for byte after ignoring their description
strings. This includes time metadata, channel definitions, scaling and encoded
sample data. The four linearization files from the mode-3 case also matched
after removing the generation timestamp and build-description line.
These are comparisons with the local pin for the three cases, with the
broader regression suite and performance gates still pending.

## Initial serial CPU timings

Timed the coupled Windows Release R8 executables on the same machine with
OpenFAST OpenMP disabled, Kokkos Serial on the overlay, and
`OPENBLAS_NUM_THREADS=1`. Measured process wall time including startup,
simulation and output. Ran six sequential pairs per case, alternating
which executable ran first. Excluded the first pair as warm-up.

| Case | Pin median (s) | Overlay median (s) | Median paired overlay / pin | Paired range |
| --- | ---: | ---: | ---: | ---: |
| AWT_YFix_WSt | 7.501 | 7.333 | 1.003 | 0.891–1.057 |
| Fake5MW_AeroLin_B1_UA4_DBEMT3 | 0.155 | 0.161 | 1.038 | 1.000–1.105 |

The paired timings do not establish a speedup. The short linearization
case includes process startup and output, and the observed spread is
larger than its median difference. The coupled output comparison still
passes after timing. OpenMP P2 and scaling measurements remain pending.

## Serial induction routine microbenchmark

Measured `inductionFactors0` and `inductionFactors2` directly in the
same Windows Release R8 process, alternating the overlay and renamed
Fortran pin. Each timed run made 8 million calls (40,000 repetitions of a
200-input matrix with varying flow angle, load, velocity and yaw). Wake
rotation was enabled and 3D momentum correction was enabled for four
out of every five inputs. The timer also covers input preparation and
checksum accumulation. Seven pairs were recorded per model, with the
first discarded as warm-up. Both variants produced identical checksums.

| Model | Pin median (ns/call) | Overlay median (ns/call) | Median paired overlay / pin | Paired range |
| --- | ---: | ---: | ---: | ---: |
| 2D | 19.72 | 22.03 | 1.102 | 1.006–1.190 |
| 3D | 173.32 | 181.57 | 1.050 | 1.018–1.134 |

Both overlay routines took longer in each measured pair on these
synthetic inputs. The measurement includes the current fine-grained
Fortran-to-C calls but does not isolate their cost. It excludes the
caller-side polar interpolation and Brent iteration and is not a
per-step profile or an OpenMP gate.

## Single-call 2D induction

The 2D axial and tangential induction and residual now share a single C ABI
call. Fortran calculates the input trigonometry, solidity, loading parameter
and flow region, and receives the same outputs as before. The C++ path
uses the pin's R8 near-equality rule and keeps the ReKi arithmetic in the
velocity ratio and Buhl correction. R4 and R8 passed the existing L0 suite.
The OFF source matches the pin with blank lines ignored.

The 8-million-call serial probe was repeated back to back with the previous
and consolidated executables. Six measured pairs per executable excluded
the warm-up pair.

| 2D version | Pin median (ns/call) | Overlay median (ns/call) | Paired overlay / pin median | Range |
| --- | ---: | ---: | ---: | ---: |
| Separate calls | 19.94 | 20.94 | 1.047 | 0.931–1.177 |
| Single call | 18.58 | 16.58 | 0.888 | 0.852–1.004 |

This is evidence about the local 2D routine on the synthetic probe. The 3D
path was untouched and its paired medians varied from 0.990 to 0.978 across
the two runs. No new whole-executable timing was taken.

After rebuilding the coupled executable, all three time-series files still
matched the pin except for description strings. The module-specific
linearization files also matched. The coupled mode-3 linearization file
did not match exactly: 76 numeric entries changed, with maximum absolute
difference 1.319e-11. The source of this difference and the formal
linearization tolerance gate remain to be checked.

### Linearization follow-up

Re-running the pinned executable changed its saved coupled linearization
matrix without rebuilding or changing the input deck. Re-running the overlay
reproduced its previous matrix. The two fresh outputs then matched exactly
after removing generation metadata. Ten additional alternating runs per
executable all produced the same normalized coupled matrix hash. All four
linearization files and all three time-series files also matched in the
final comparison under the same normalization used above.

The earlier difference was not reproducible with freshly paired outputs.
The source of the one-off baseline difference is unconfirmed. The upstream
test runner registers this case through its linear regression comparator;
the results above are direct local pin-versus-overlay comparisons.

### Upstream regression comparators

The upstream OpenFAST regression scripts at `12fa3fc` passed for both the
pin and overlay using the time-series outputs of `AWT_YFix_WSt`,
`MHK_RM1_Fixed` and `Fake5MW_AeroLin_B1_UA4_DBEMT3`, against the stored
r-test baselines at `dfb039d`. The scripts used `-n` to compare outputs
from the completed runs and the CTest tolerance arguments `2 1.9`.
The upstream linearization comparator also passed for both builds on
`Fake5MW_AeroLin_B1_UA4_DBEMT3` with its registered `-highpass 0.05`
option. This covers these three cases, with the broader suite pending.

### Expanded AeroDyn driver regression

The upstream `executeAerodynRegressionCase.py` passed all ten selected
AeroDyn BEM cases on both the pin and the overlay (serial R8, tolerance
arguments 2 and 1.9). The set was ad_5MW_GSPotent, ad_AWT_GSShadow,
ad_BAR_SineMotion, ad_BAR_SineMotion_UA4_DBEMT3, ad_BAR_RNAMotion,
ad_BAR_CombinedCases, ad_MHK_RM1_Fixed, ad_MHK_RM1_Floating,
ad_MultipleHAWT and ad_timeseries_shutdown.

The upstream binary reader also decoded and compared all fourteen output
arrays between builds, including the extra outputs of the combined-case
and multiple-turbine decks. All fourteen arrays matched exactly.

### OpenMP AeroDyn driver timing

Built baseline and overlay Release R8 with OpenFAST `OPENMP=ON`, GNU
16.2.0 and single-threaded OpenBLAS. The overlay used Kokkos 5.3.0
with its OpenMP backend. Timed the unchanged `ad_5MW_GSPotent` deck
(DBEMT mode 2) on the same Windows machine with 1 and 4 OpenMP threads.
Each group alternated run order and excluded its first of five pairs.
Wall time includes startup and output.

| Threads | Pin median (s) | Overlay median (s) | Median paired overlay / pin | Paired range |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 1.9321 | 1.9366 | 1.0044 | 0.9673–1.0121 |
| 4 | 1.9201 | 1.8817 | 0.9845 | 0.9758–1.0074 |

Both builds passed the upstream regression at 1 and 4 threads. The final
four-thread decoded output arrays matched exactly (2,400 samples and
370 data channels plus time). This one deck shows comparable runtime.
The ported BEMT/DBEMT paths use host scalar code; this experiment
does not imply four-thread scaling or establish the full P2 size sweep.

### Blade-node scaling with OpenMP

Used the same Release R8 OpenMP executables and `ad_5MW_GSPotent`
reference deck (DBEMT mode 2). In temporary copies, subdivided each of
the 18 spanwise intervals by factors 1, 2, 4 and 8. Continuous blade
properties were interpolated linearly and each new point took the
nearest original airfoil ID (ties take the right endpoint). Set TMax
to 10 s and disabled all-node output for each size. Kept three blades,
the original timestep and the same 28 selected data channels. Both
builds used four OpenMP threads and one OpenBLAS thread. Five pairs
were run at each size, alternating order and discarding the first
pair as warm-up. Timings are driver wall times.

| Nodes per blade | Pin median (s) | Overlay median (s) | Median paired overlay / pin | Range |
| ---: | ---: | ---: | ---: | ---: |
| 19 | 0.7300 | 0.7293 | 1.0094 | 0.9558–1.0478 |
| 37 | 1.1376 | 1.1932 | 1.0415 | 0.9863–1.0940 |
| 73 | 2.0680 | 2.0780 | 1.0048 | 0.9719–1.0205 |
| 145 | 3.8006 | 3.7606 | 0.9892 | 0.9776–1.0162 |

At each size the pin and overlay result arrays matched exactly
(800 samples, 28 channels plus time). The paired medians were within
the P2 0.95x baseline-speed threshold for this deck, with individual
37-node pairs slower than that threshold. The measured range does
not cover coupled OpenFAST, GPU, or other BEM/DBEMT configurations.

### API and final AeroDyn rerun

The serial R8 AeroDyn archives expose the same 43 GNU Fortran global
definitions belonging to BEMTUnCoupled and DBEMT. With Kokkos disabled,
both overlay files preprocess like the pin after ignoring blank lines,
and compiling them yields byte-identical GNU Fortran module files.
In the enabled build, the outer `bemt.mod` and `dbemt_types.mod` hashes
match. The `bemtuncoupled.mod` and `dbemt.mod` files differ in compiler
procedure attributes (`ARRAY_OUTER_DEPENDENCY` and `IMPLICIT_PURE`).
Their decoded metadata matches after normalizing those attributes
and whitespace.

On the current source, BEMT and DBEMT L0 passed in R4 and R8. The
ten upstream AeroDyn BEM regressions also passed again, with all
fourteen decoded output arrays matching the pinned driver.

## 3D quartic root selection

The empirical-thrust root selection and the nonnegative inflow-angle
branch of Glauert root selection now evaluate in host C++. Both consume
the first two real parts after the existing Fortran quartic solve and
sort. The negative-angle Glauert branch still uses the original Fortran
minimum. R4 and R8 L0 passed. Four R8 AeroDyn driver cases, including
the 3D BAR variant, produced identical binary output after excluding
description strings. OFF preprocessing matched the pin ignoring blank
lines. No timing or coupled regression was run for this change.

### Coupled rerun after 3D root selection

The latest overlay passed the upstream time-series comparator for all three
original coupled decks and the mode-3 linear comparator. The first direct
comparison against saved pin outputs differed on MHK and the coupled mode-3
linearization. Fresh runs of those two pin decks matched the overlay exactly
under the existing metadata exclusions. The MHK pin rerun itself differed
from its saved output, including a 351.32 difference in RtFldMxh. The cause
of the run-to-run baseline difference is unconfirmed.

Two local copies of the mode-3 deck used polar BEM (BEM_Mod = 2) with
SkewMomCorr off and on. Their decoded time series and all four linearization
files matched the respective local pin, excluding generation metadata.
These variants were compared to the local pin.

The negative-inflow-angle Glauert branch also uses the C++ selector.
Both serial precision L0 tests passed. Both freshly rerun polar-BEM
coupled variants (skew momentum correction disabled and enabled) matched
the pin in decoded time series and all four normalized linearization
files. OFF preprocessing still matches the pin ignoring blank lines.

## Brent trial step

The host C++ Brent helper chooses the interpolation or bisection step
and updates the two step distances. Fortran retains the bracket, tolerance,
residual callback, termination and diagnostic output. Disabling the
overlay reproduces the pin after blank lines are ignored.

The R4 wrapper compiled. The R8 AeroDyn driver passed three upstream
cases covering DBEMT modes 1–3. Both R8 polar-BEM coupled variants
matched the pin in time series and all four linearization files after
generation metadata was removed. Dedicated iteration tracing and timing
were not performed.

The dedicated Brent trial-step L0 test compares the C ABI helper with the
pinned Fortran formulas, including the updated step history and diagnostic
branch. Each precision passed 12,960 states: 9,810 direct bisections,
747 inverse-quadratic steps, 217 linear steps and 2,186 rejected
interpolations. Both step distances matched bitwise. This is a single-step
comparison; the original residual callback and loop remain in Fortran.

The same L0 target also runs the pinned and C++ step functions through
a shared test loop for five synthetic residuals (linear, cubic, cosine,
exponential and a flat cubic root). R4 and R8 matched bitwise at every
residual evaluation point and at the final root, with identical iteration
counts. The test uses synthetic callbacks; the production BEMT callback
is exercised by the driver and coupled regressions above.

The Brent helper now also returns the next trial point, applying the
original signed minimum-step rule in the same C ABI call. Fortran
still updates the bracket and invokes the residual. Both precision
L0 suites passed, including the 12,960 state comparisons and the five
synthetic trajectories. Both serial R8 coupled polar-BEM variants
matched the local pin after excluding generation metadata. The OFF
preprocessed source matches the pin ignoring blank lines.

### R8 coupled and driver rerun after Brent next-point update

All ten selected upstream AeroDyn BEM cases passed again and the
fourteen decoded outputs matched the pinned driver. All three selected
coupled OpenFAST time-series comparisons and the mode-3 linearization
comparison also passed the upstream scripts. The direct comparison
with the local pin matched for all three time series and all four
linearization files after excluding descriptions and generation metadata.
The R8 AeroDyn archives have identical sets of 45 GNU Fortran global
definitions across BEMTUncoupled, DBEMT and mod_root1dim.

### Coupled serial timing after Brent next-point update

Repeated the same coupled Release R8 wall-clock comparison against the
pin with the latest overlay. Alternated order for five pairs per case,
discarded the first pair and set OpenMP and OpenBLAS thread limits to one.
Wall time includes process startup, simulation and output.

| Case | Pin median (s) | Overlay median (s) | Paired overlay / pin median | Range |
| --- | ---: | ---: | ---: | ---: |
| AWT_YFix_WSt | 7.2496 | 7.2877 | 1.0052 | 0.9888–1.0407 |
| Fake5MW_AeroLin_B1_UA4_DBEMT3 | 0.1556 | 0.1514 | 0.9849 | 0.9424–1.0583 |

The timings show no stable speedup on these decks. The three coupled
time-series arrays still matched the pin after the timing runs.

The latest OpenMP overlay rebuilt the double-precision AeroDyn driver
successfully. A static check found the same set of 45 Fortran global
definitions for BEMTUncoupled, DBEMT and mod_root1dim in the pin and overlay
archives. The attempted timing rerun was interrupted by automatic review
and yielded no verified new timing results.

### Coupled serial output audit

The local binary comparison passed for the fresh R8 AWT_YFix_WSt output
(30 channels, 501 samples) and the earlier Fake5MW_AeroLin_B1_UA4_DBEMT3
output from the same overlay executable (34 channels, 111 samples).
All four Fake5MW linearization files match after excluding generation
metadata. The retained MHK_RM1_Fixed output (40 channels, 1,501 samples)
also matches, but predates the current executable. Its fresh run was
interrupted and is still pending.

### Serial R4 AeroDyn driver regression

Four standalone AeroDyn driver decks completed with both the pinned
Fortran R4 build and the Kokkos Serial R4 overlay. The binary payloads
matched byte for byte after excluding the description string.

| Case | Channels | Samples |
| --- | ---: | ---: |
| ad_BAR_SineMotion | 126 | 70 |
| ad_5MW_GSPotent | 370 | 2,400 |
| ad_BAR_SineMotion_UA4_DBEMT3 | 126 | 188 |
| ad_BAR_SineMotion_BEM3D (local polar variant) | 126 | 70 |

For the three stock decks, the pinned r-test channel comparator also
checked the R4 outputs against the stored references with rtol=2 and
atol=1.9 (orders of magnitude). Pass counts, including time, were
96/127 for each BAR case and 356/371 for 5MW GSPotent. The R4 pin and
overlay produced identical binary payloads, so the same columns failed
for both builds and the overlay introduced no channel regressions.

The serial R8 pin passed all columns in the same comparison against
the same stored reference files (127/127, 371/371 and 127/127).
R4 failures include rotor aerodynamic coefficients and loads in the
BAR cases and blade nodal pitching moments in the 5MW case. The
precision comparison does not identify the cause of the R4 differences.

The BAR power-coefficient discrepancy is present at the first sample
(t=0), with R4/R8 values of -0.346290/-0.088529 for SineMotion and
-0.364356/-0.111003 for SineMotion UA4 DBEMT3. In 5MW GSPotent all
15 flagged columns are blade-1 nodal pitching moments at nodes 5--19.
Their stored reference is exactly zero and the maximum absolute R4
value across those columns is 0.000122071 N-m/m.

At the first BAR sample, both precisions report 6 rpm and the same
axial rotor-average flow speed to six significant digits (2.66724 m/s).
The hub-axis aerodynamic torque already differs: approximately
-211283 versus -54152 N-m for SineMotion and -222306 versus -67752 N-m
for SineMotion UA4 DBEMT3 (R4 versus R8). AeroDyn computes rotor power
as angular speed times that torque, so the discrepancy is present
upstream of the reported power-coefficient calculation.

The case-local driver and AeroDyn data files have identical hashes
between the R4 and R8 runs. At t=0 in SineMotion, the largest blade-1
sectional force and angle-of-attack differences cluster at nodes
23--29. At node 27 the angle of attack is 2.10337 degrees in R4 versus
3.07682 degrees in R8. The discrepancy is therefore already visible
in the sectional aerodynamic outputs before rotor-load aggregation.

A scratch copy of the SineMotion deck added nodal `AxInd`, `TnInd`,
`Phi` and `BEM_Phi_qs` outputs and ran with both pinned executables.
At t=0, blade 1 node 27 has quasi-steady BEM phi of -1.141069 rad
in R4 versus 0.001217109 rad in R8, and axial induction of 1.392299
versus 0.9391726. At node 22 the quasi-steady phi is 0.300717 versus
0.3006588 rad. This localizes the node 27 difference to the
quasi-steady BEM solution or its inputs. The root bracket and solver
exit status were not captured.

The overlay ran the same diagnostic deck in R4 and R8. In each
precision, all 246 channels and 70 samples match that precision's
pinned Fortran binary payload, excluding the description string.
This includes axial and tangential induction, phi, and quasi-steady
BEM phi for all 30 nodes on blade 1.

The same four nodal diagnostics were added to a scratch copy of
`ad_BAR_SineMotion_UA4_DBEMT3`. In both R4 and R8, all 246 channels
and 188 samples matched the corresponding pinned Fortran binary
payload after excluding the description string.

A scratch copy of `ad_5MW_GSPotent` added the same diagnostics for
all 19 nodes on blade 1 and exercised the variable-time-constant
DBEMT mode 2. In serial R4 and R8, all 446 channels at 2,400 samples
matched the corresponding pinned Fortran binary payload after
excluding the description string.

### Fresh serial AeroDyn regression across both precisions

The serial pin and overlay ran the same 10 stock standalone AeroDyn
decks in each of R4 and R8. All 14 binary output files per precision
matched the corresponding pin after removing the description string,
including all four combined-case outputs and both multiple-HAWT
outputs. The batch includes the standalone fixed and floating MHK
drivers and the time-series shutdown case. All six R4/R8 BEMT,
Brent and DBEMT L0 test runs also passed.

To compare saved results, pass the same-precision baseline and overlay
`modules/aerodyn` output directories. Each case directory can contain
one or more `ad_driver*.outb` results.

```sh
python tests/bemt/compare_driver_outputs.py /path/to/pin/modules/aerodyn /path/to/overlay/modules/aerodyn
```

The comparator returns a nonzero exit code for missing, unexpected,
malformed, or differing outputs. Reference copies ending in `_ref.outb`
are skipped.

Add `--stock-suite` to require all 14 named output files for the ten
stock decks, including when both directories lack the same output.

## CPU follow-up at `bb8dd05`

The three previously pending four-thread Release R8 AeroDyn cases
passed the upstream comparators on both the pin and overlay. A direct
comparison confirmed all four fresh binary outputs after excluding the
descriptions. Fresh serial Release R8 `MHK_RM1_Fixed` OpenFAST outputs
also matched. The [placement record](../../notes/bemt-dbemt-placement.md#openmp-follow-up-2026-12-11)
documents the clean-output rerun for `ad_MultipleHAWT`.

P2 passed for the independent four-thread Release R8 OpenMP
`ad_5MW_GSPotent` mode-2 sweep on 2026-12-11. The full-suite build
and CTest were idle. The sweep reused the 10 s decks described above,
one OpenBLAS thread and five alternating pairs per size, with pair 0
discarded. Ratios are overlay wall time divided by pin wall time.

| Nodes per blade | Median paired ratio | Range |
| ---: | ---: | ---: |
| 19 | 0.9946 | 0.9072–1.0201 |
| 37 | 0.9723 | 0.8885–0.9972 |
| 73 | 0.9765 | 0.9513–1.0196 |
| 145 | 0.9946 | 0.9745–1.0356 |

All four final binary outputs matched after excluding descriptions.
The local raw data are in `build-bemt-quiet-timing-20261211-155659/timing.csv`.
Stock-case P4 measurements follow below.

R6 serial R8 differential check at `bb8dd05` against `12fa3fc`:
both AeroDyn unit checks passed and all 209 CTest outcomes agreed by
name (185 passed, 24 failed on each build). Targeted Python retries
recovered the same 14 cases on each side. See the
[Phase 3 record](../../notes/bemt-dbemt-placement.md#phase-3-full-suite-follow-up)
for the ten unresolved cases per build and shared-output comparisons.

## CPU closeout on 2026-12-11

These results supersede the earlier pending CPU entries. The production
overlay is still bb8dd05. Release L0 passed against 12fa3fc in GNU
16.2 Serial R4, Serial R8 and OpenMP R8 (four threads). Each build ran
four BEMT/Brent tests. The default seed is 1 and CTest also runs 7.
Each seed adds 200 paired 2D/3D induction inputs and 200 bracketed
Brent steps. The induction oracle is renamed pin code. Brent uses a
local Fortran transcription. Both checks require exact bits and flags.

| Audit item | L0 evidence |
| --- | --- |
| Drag, velocity, loss and tangential flags | Fixed grids in l0_bemt |
| Momentum, reverse flow, rotation, Buhl | test_induction grid, random sweep, k near ±1 and five points around abs(g3) = 1e-6 (pin BEMTUncoupled.f90:570–615) |
| Empirical coefficients and roots | Fixed yaw, load, loss and momentum loops |
| Brent interpolation, fallback, minimum step | l0_brent counters and check_trajectories |

R7 passed for dumped induction and random Brent outputs. Run
`python tests/bemt/check_replay.py <l0_bemt> <l0_brent> <l0_dbemt>`
on each build. Each seed produced identical nonempty MD5 dumps in four
fresh processes (1, 1, 4, 4 OpenMP threads). R8 hashes agreed between
builds. These scalar routines have no internal parallel reduction.

For R2 use a separate Debug R8 tree with --coverage in Fortran, C++
and executable linker flags. Run CTest and gcov -b -c on the renamed
oracle gcno. Whole-file BEMTUnCoupled_ref reached 56.94% of 418 lines,
56.00% of 200 branches executed and 51.00% taken at least once.
This first measurement includes unported routines. Singular paths at
pin lines 581 and 612 were hit. See the follow-up below for the later
residual and empirical root cases.

Run `python tests/bemt/check_mutations.py <serial-r8-pin-build> <fresh-build-dir>`
with the same BLAS prefix and Ninja on PATH. The disposable build
detected 24 selected BEMT/Brent mutations and eight DBEMT mutations
(build-cpu-l0/mut2.log). The first sweep missed the Buhl guard until
the boundary cases were added. Inverting the Prandtl clamp alone
survived because negative factors saturate at min(1, exp(-factor)).
The final suite changes the clamp constant instead. This does not
establish sensitivity to floating-point exception flags.

### P4 stock AeroDyn driver timing

Release R8, four OpenMP threads, one BLAS thread, original decks,
no concurrent builds or regressions. stock_timing.py takes the staged
pin reg_tests/modules/aerodyn directory, pin and overlay driver paths,
and a fresh destination. It alternates process order, discards pair
zero and checks packed output payloads after each pair. The table shows
median overlay/pin wall time for five measured pairs, including startup.

| Deck | Ratio |
| --- | ---: |
| ad_5MW_GSPotent | 1.0583 |
| ad_AWT_GSShadow | 1.0782 |
| ad_BAR_CombinedCases | 1.0050 |
| ad_BAR_RNAMotion | 0.9215 |
| ad_BAR_SineMotion | 1.0950 |
| ad_BAR_SineMotion_UA4_DBEMT3 | 0.9398 |
| ad_MHK_RM1_Fixed | 0.9880 |
| ad_MHK_RM1_Floating | 1.0156 |
| ad_MultipleHAWT | 1.2366 |
| ad_timeseries_shutdown | 1.0347 |

Nine decks met 1.10 on the first run. The sole miss passed at 0.9940
with `--case ad_MultipleHAWT --pairs 30`, balanced launch order and
fresh outputs each invocation. Keep both observations because short
runs were noisy. Local CSVs are build-bemt-p4-2/timing.csv and
build-bemt-p4-2-repeat/timing.csv. P4 here covers the ten driver
decks only.

## CPU boundary checks and replay

R2 follow-up on 12fa3fc. The new BEMT cases exercise rounded unit
induction, near-perpendicular flow and yaw, the zero denominator at
F=1 and k=c2/4, and low and extreme quartic loads. Extreme loads
are numerical stress inputs outside ordinary operating conditions.
Fresh Debug R8 gcov in build-cpu-l0/bemt-final-cov hit the previously
missing BEMTUncoupled.f90:649, 772, 828, 830, 905, 919, 934, 936 and
947 paths. Whole-file line coverage reached 59.09% of 418 lines.
Of 200 branch directions, 56% executed and 55.5% were taken. The only
untaken direction at an executed branch was the unchanged getNewPhi
zero-vector guard at pin line 1274. Uncalled routines remain outside
this result. gcov line numbers after the L0 public declarations are
offset from the pin by two lines.

R3. scripts/literal-kinds.py on both pin sources found eight occurrences.
BEMTUncoupled.f90:111 (0.001 twice), 855 (0.35) and 1060 (0.7635)
remain default-kind Fortran. Added cosine inputs at 49, 50 and 51
double epsilons for the equality check. The Buhl test straddles
1e-6 in ReKi. Serial R4/R8 and OpenMP R8 passed both seeds and the
nonempty replay hashes remained deterministic.

### L0b and P1 reproduction

Use the Windows GNU R8 OpenMP pin build and the corresponding Release
L0 trees named bemt-omp and dbemt-omp under build-cpu-l0. Configure
both with -fopenmp for Fortran and C++, and the pin build as
OPENFAST_PIN_BUILD. Put GNU and OpenBLAS on PATH. Set OMP_NUM_THREADS
and OPENBLAS_NUM_THREADS to 1. These routines are scalar.

```sh
python tests/bemt/capture_cpu.py ../openfast-pin-omp build-cpu-l0 build-bemt-full-resume/pin/reg_tests/modules/aerodyn build-capture-stock ad_BAR_SineMotion ad_BAR_SineMotion_UA4_DBEMT3 ad_5MW_GSPotent
python tests/bemt/capture_cpu.py ../openfast-pin-omp build-cpu-l0 build-bemt-quiet-timing-20261211-155659/pin/modules/aerodyn build-capture-scaled nodes-145 --min-step 6
python tests/bemt/capture_cpu.py ../openfast-pin-omp build-cpu-l0 build-bemt-quiet-timing-20261211-155659/pin/modules/aerodyn build-capture-polar nodes-145 --polar
build-capture-stock/replay/replay.exe --helpers
```

Use a fresh destination each time. Add --min-step 6 to the stock
command for later DBEMT steps. The probe compiles temporary copies of
the two pin modules and links the existing driver object. OFK_CAPTURE_MAX
defaults to 20 per routine. Each stream contains two named R8 vectors
with name length, name, kind, rank, extent and data. Integer fields and
flags use exact R8 representations. The driver runs with one thread.
Both the renamed pin and candidate matched captured induction outputs
and validity bits. BAR and GSPotent use inductionFactors0 (pin line
513). Only the copied 145-node deck with BEM_Mod changed to 2 exercised
inductionFactors2 (714). No OLAF wake calls are claimed.

P1 diagnostic target is parity at the Fortran call boundary. Median
ns/call and median paired overlay/pin ratios use eight alternating
pairs after warmup. Each induction pass uses 3 million calls cycling
20 records. File I/O and allocation are excluded. The helper sweep
uses 256 synthetic inputs checked bitwise first, then 2.56 million
calls per pass (256 thousand for quartic). These include dispatch
and Fortran shim work. They do not isolate individual C++ instructions.

| Boundary | Pin ns | Overlay ns | Paired ratio |
| --- | ---: | ---: | ---: |
| 2D BAR SineMotion | 40.30 | 32.93 | 0.8632 |
| 2D BAR UA4 | 35.63 | 27.99 | 0.8242 |
| 2D GSPotent | 29.90 | 24.69 | 0.9143 |
| 2D 145 nodes | 35.66 | 42.45 | 1.0097 |
| 3D 145 nodes | 47.08 | 59.35 | 1.2127 |
| Lift/drag projection | 5.55 | 6.37 | 1.1086 |
| Relative velocity | 7.27 | 8.46 | 1.1478 |
| Hub/tip loss | 53.53 | 50.90 | 0.9481 |
| Tangential induction | 18.07 | 17.31 | 0.9703 |
| Empirical coefficients | 25.98 | 27.15 | 1.0356 |
| Quadratic thrust | 23.59 | 22.51 | 0.9560 |
| Quartic thrust | 158.55 | 150.22 | 0.9771 |

3D also exceeded parity in the initial 200k-call run (1.2334).
The longer run ranged from 0.9810 to 1.5804. Treat this as a profiling
priority. P2 used a different, 2D deck. No standalone pin Brent API
exists for a like-for-like timing. Local logs are under build-cpu-cap2,
build-cap-polar and build-cap-scale (long.log, replay/helpers.log and
bem0_timing.log). Rerunning the two BAR decks for later DBEMT samples
also repeated the initial 2D timings at 0.8656 and 0.8223.

## Polar induction CPU optimization on 2026-12-11

The Release R8 OpenMP replay isolates inductionFactors2 on 20 saved
inputs from the 145-node polar driver deck. Both sides use GNU 16.2 on
the same Windows host and the 12fa3fc reference. The fixed-affinity
test constrains the scalar process to one logical CPU. Each variant
uses three rounds of eight measured alternating pairs and three million
calls per timed pass. The numbers below are medians of paired ratios.

| Variant | Overlay / pin |
| --- | ---: |
| 5420b5f before changes | 1.1205 |
| Inline load preparation, low-load axial induction and residual in Fortran | 1.0035 |
| Also inline the tangential-ratio calculation (experiment) | 0.9872 |
| Reuse the yaw cosine with the three stages in Fortran (experiment) | 0.9710 |
| Final source, rebuilt and repeated separately | 0.9697 |

In the final repeat, the unchanged overlay measured 1.1210. The final
source reduced the median time from 40.45 to 34.91 ns/call, compared
with 35.99 ns/call for the pin in the final pairs. Individual call
removals were noisy. Combining the three small scalar stages accounted
for most of the improvement. The residual also regains the original
short-circuit between the two singularity checks. The non-momentum
branch reuses the yaw cosine and recomputes it after the pin's near-zero
yaw correction. The momentum branch leaves its own threshold calculation
in the existing Glauert routine. The common critical-induction helper
keeps the original default-kind 0.35 literal.

Both the renamed pin and the final candidate matched all 20 saved
records bitwise. All 15 BEMT CTests passed across Serial R4, Serial R8
and OpenMP R8. The same 145-node polar deck ran in each full AeroDyn
driver with four OpenMP threads and one OpenBLAS thread. Five measured
triplets after warmup gave median times of 5.406 s (pin), 5.493 s
(previous overlay) and 5.720 s (final). Median paired ratios were
0.961 and 1.068 for the previous and final overlays. Timing varied
enough that the driver results establish no end-to-end gain. All
18 binary payloads matched the pin, excluding generated descriptions.
A separate high-precision text run with ES26.17E3 matched all 800
samples, channel headers and units.

Local evidence lives under build-bemt-ablation in pinned.csv,
final-replay.csv and final/driver.csv. The diagnostic driver relinks
the two changed production objects with the saved OpenMP overlay
libraries. This follow-up uses one polar deck and does not replace the
earlier full regression or the 2D P2 sweep.

### 145-node polar driver timing and stage attribution

Repeated the same 800-step Release R8 polar deck against 12fa3fc.
The uninstrumented runs used four OpenMP threads and one OpenBLAS
thread. The build at 5420b5f and the optimized build came from the
preceding experiment. There was one warm-up triplet and 12 measured
triplets. Each of the six launch orders occurred twice.

| Paired comparison | Median wall ratio | 96% median interval | Median process CPU ratio |
| --- | ---: | ---: | ---: |
| Previous overlay / pin | 1.0030 | 0.9540–1.0977 | 1.0002 |
| Optimized overlay / pin | 1.0554 | 0.9312–1.1248 | 1.0600 |
| Optimized / previous overlay | 1.0388 | 0.9596–1.1338 | 1.0378 |

Intervals use the third and tenth order statistics of the 12 paired
ratios (96.1% nominal coverage under independent continuous runs).
Optimized/pin wall ratios ranged from 0.9210 to 1.3542. The corresponding
process CPU interval was 0.9309–1.0971. The medians favor the pin, but
run-to-run variation prevents attributing a stable regression or
speedup to the optimization.

An additional eight alternating pairs used affinity mask 0xF for both
drivers while retaining four OpenMP threads. After discarding one warm-up
pair, the median times were 4.293 s for the pin and 4.281 s for the
optimized overlay. The median paired wall ratio was 0.9994 (range
0.9227–1.0504, 93% nominal median interval 0.9841–1.0139).
The paired process CPU ratio was 0.9963 (interval 0.9705–1.0078).
The unrestricted 5% timing gap did not reproduce under shared
fixed affinity. These data support parity for this deck and host.

Stage instrumentation was built into disposable copies and run in
three rotated triplets. Every invocation checked the output against
the same pin payload. Table entries are the median seconds for a stage.
Nested stages overlap. The per-node probes time one call in 128 and
scale to the call count, including clock overhead (about 15 ns per
back-to-back clock pair). They are useful for attribution and should
not substitute for the uninstrumented comparison.

| Stage | Pin s | Previous overlay s | Optimized s |
| --- | ---: | ---: | ---: |
| Case initialization | 0.333 | 0.318 | 0.281 |
| All driver time steps | 4.562 | 4.661 | 5.221 |
| ADI state updates | 2.997 | 3.058 | 3.362 |
| ADI output calculation | 1.513 | 1.550 | 1.804 |
| BEMT state updates | 2.055 | 2.128 | 2.403 |
| BEMT output calculation | 0.674 | 0.703 | 0.833 |
| Inflow-angle solve (UpdatePhi) | 1.091 | 1.129 | 1.272 |
| BEMT induction outputs | 0.571 | 0.591 | 0.662 |
| UA update and output (separate samples) | 0.419 / 0.397 | 0.457 / 0.429 | 0.490 / 0.508 |
| Airfoil coefficient evaluation (sampled) | 0.426 | 0.422 | 0.478 |
| Polar inductionFactors2 (sampled) | 0.202 | 0.223 | 0.195 |
| DBEMT update (sampled) | 0.058 | 0.055 | 0.061 |

All variants made 2,931,215 polar induction calls and the same number
of airfoil coefficient calls. The polar routine occupies roughly 4%
of step wall time even with probe overhead. Applying the preceding
isolated improvement of about 5.54 ns/call to this count gives about
16 ms per run, or 0.36% of the pin step wall time. This explains why
an improvement at the routine boundary is hard to resolve at driver
level. The largest absolute differences occur inside ADI state
updates and output. Unchanged UA routines also took longer in the
optimized run set, so those differences cannot isolate a causal
regression in the changed kernel. The stage census points to the
inflow-angle solve and airfoil and UA work ahead of further tuning of
the small induction arithmetic.

All 39 unrestricted, 18 fixed-affinity and nine instrumented driver
runs matched the baseline .outb payload byte for byte, excluding its
generated description. There were no production changes in this timing
follow-up. Saved logs and scripts are under build-bemt-ablation.
balanced.py writes balanced/driver.csv, affinity.py writes
affinity/driver.csv and profile.py writes profile/stages.csv.

## OFF critical induction threshold, 2026-12-16

The VTK API audit on 7334d62 exposed a separate BEMT A5 issue. The
private helper ac_from_cos introduced for yaw cosine reuse also entered
the OFF archive. In the overlay BEMTUncoupled.f90, guard the cached
cosine, the moved threshold calculation and that helper with
OPENFAST_KOKKOS. OFF now evaluates the threshold before the momentum
branch and keeps the pin's two assignments with default-kind 0.35
(pin modules/aerodyn/src/BEMTUncoupled.f90:791–793,852–858). ON retains
the measured optimization. There is no DBEMT change.

[check_off_threshold.py](check_off_threshold.py) compares OFF to the
original source and ON to the unmodified 7334d62 file. Use Windows
Python with GNU nm and objdump on PATH and a new output directory.

```sh
python check_off_threshold.py "$BEFORE" "$OUT" "$PIN_R4" "$PIN_R8" "$PIN_OMP"
```

All six comparisons passed on GNU 16.2 x86-64. The checks include
preprocessed statements, global symbols and disassembly with relocations
for inductionFactors2, ac_val and the ON-only ac_from_cos. The first
whole-object comparison detected embedded source line numbers in
parametricStudy. Each of the six full disassemblies differed only at
four I/O line immediates. OFF reference lines 1328/1329/1332/1335 and
ON reference lines 1566/1567/1570/1573 map to 1589/1590/1593/1596
with identical OPEN, WRITE, WRITE and CLOSE statements. The script
checks both the statements and the corresponding instruction bytes.
This diagnostic targets GNU x86-64 code generation.

The fresh Release R8 OFF AeroDyn archive matches all 1,192 global
module definitions from build-bemt-full-resume/pin under the VTK
check_api.py counting rule. The only removal relative to build-vtk/off
is __bemtuncoupled_MOD_ac_from_cos. Local evidence is in build-vtk/a5
(before.f90, threshold, off/make.log and check.log). The archived
ON system runs predate the correction. No previous L0, R5, system
or timing campaign was repeated.

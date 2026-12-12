# BEMT and DBEMT placement

## Review scope

The CPU port moves BEMT sectional arithmetic and Brent trial steps,
plus DBEMT discrete updates and continuous integration arithmetic,
behind the existing AeroDyn Fortran interfaces. The Fortran framework
retains state ownership, initialization, error reporting, and root
solver control. `OPENFAST_KOKKOS=OFF` selects the pinned arithmetic.

Use the [BEMT](../tests/bemt/unit.md) and [DBEMT](../tests/dbemt/unit.md)
test records to reproduce same-precision validation. The standalone
serial AeroDyn matrix passed in R4 and R8. The OpenMP R8 matrix
and fresh coupled MHK comparison passed. The two full serial R8
CTest runs had identical failure sets. See the Phase 3 results below.

The discrete DBEMT Kokkos batch kernel is an optional experiment
exercised by `l0_dbemt_batch`. It has no call site in the AeroDyn
time loop. Device placement and CUDA results remain open.

Static analysis against OpenFAST `12fa3fc`. Source references below are relative to `deps/openfast/modules/aerodyn/src`. Placement is provisional until profiling on a BEMT case.

## Step anatomy and size

- AeroDyn passes the two input samples at t and t+dt to the nonstandard `BEMT_UpdateStates` interface (`AeroDyn.f90:1995–2024`). BEMT solves the inflow angle via `UpdatePhi` at t+dt and also at t on the initialization path (`BEMT.f90:896,920`). Each `UpdatePhi` call can invoke `BEMT_UnCoupledSolve` once per blade node, with a variable number of residual evaluations (`BEMT.f90:1080–1084,2219`).
- The dynamic-inflow update calls `DBEMT_UpdateStates` once per blade node when its enclosing condition is met (`BEMT.f90:940–942`). Discrete modes advance two velocity components analytically. Mode 3 uses ABM4 with RK4 startup (`DBEMT.f90:367–385,770–777,848–860`).
- Output is a separate path: `AeroDyn.f90:2499` calls `BEMT_CalcOutput`, which can invoke `UpdatePhi` (`BEMT.f90:1323`). DBEMT output and continuous derivatives also have separate BEMT call sites (`BEMT.f90:1222,1750`). Counts above are per entry-point invocation. Record actual predictor/corrector and output invocation counts in the profile.
- Node count is `numBlades * numBladeNodes`. For example, three blades with 50 aerodynamic nodes each yield 150 two-component DBEMT updates per eligible invocation. Root solve work scales with node count times residual evaluations.

## Placement and transfer boundary

| Routine group | Initial placement | Reason |
| --- | --- | --- |
| BEMT setup, lifecycle, linearization and framework entry points | Host | Preserve registry-owned types and call semantics. |
| BEMT inflow-angle solver, induction and load evaluation | Host pending profile | Per-node work depends on AirfoilInfo and connects to UA. Keep these dependencies behind their current interfaces. |
| DBEMT time constants, finite-difference step, continuous integrators and output | Host | Blade-node scale fails L1 as written. Per-node calls are too fine-grained to assume L3 without measurement. |

The initial boundary uses host memory only. A future batched device candidate would have to meet L1–L4. Its minimum payload for the discrete step, before time constants, is four quasi-steady input values and four previous-state values per node in, and four updated-state values per node out. State remains in the existing Fortran DBEMT types for the initial port.

## Fusion and audit

Keep update, output and residual calls separate (F4). Treat both discrete state writes as one elementwise operation with the original expression order. Keep global time-constant preparation and element updates separate until their producer/consumer dependencies are checked. The initial plan introduces no kernel fusion.

| Source | Contract to preserve | Proposed L0 case |
| --- | --- | --- |
| DBEMT.f90:303,365 | Initialization precedes first update | first_update |
| DBEMT.f90:374–385 | Both components, current/future input order, in-place state writes and original arithmetic | ramp_axial_and_tangential |
| DBEMT.f90:403,472 | Constant and variable time constants and local-radius dependence | tau_modes_radius |
| DBEMT.f90:572–583 | Derivative call rejects noncontinuous modes and preserves both derivative components | derivative_mode_and_components |
| DBEMT.f90:770–777,848–860 | RK4 startup, ABM history and predictor/corrector | abm_startup_and_history |
| BEMT.f90:1050,2219 | Root-region selection, previous phi and ValidPhi | phi_brackets_and_previous_state |
| AeroDyn.f90:1995–2024 | Time sample ordering survives the interface boundary | bemt_input_time_order |

Before choosing a GPU kernel, profile pinned OpenFAST on an enabled DBEMT case and capture calls and exclusive time for BEMT root solving, AFI/UA, and DBEMT modes. Apply the repository's literal-kind and kernel-inventory scans before freezing the implementation boundary.

## Current GPU validation status

The BEMT and DBEMT C++ sources linked into `ofk_kernels` execute on the
host. The current per-node interfaces pass host data from Fortran and
launch no Kokkos device work. The wake-size criterion in
[criteria.md](criteria.md) targets OLAF, whose work scales with wake
markers. For BEMT and DBEMT, the existing OpenMP sweep varies the
aerodynamic nodes per blade (19, 37, 73 and 145). The recorded timings
predate the latest DBEMT interpolation changes. These wall-clock results
do not provide the exclusive CPU time or transfer cost needed to assess
a batched device implementation.

The current Windows environment exposed neither `nvcc` nor
`nvidia-smi` on PATH, and the standard CUDA toolkit directory was absent.
The display-device query was unavailable. CUDA compilation, device
execution and GPU timing remain unverified.

With `OPENFAST_KOKKOS` undefined, the preprocessed overlays for
`BEMTUncoupled`, `DBEMT` and `mod_root1dim` match the pinned sources
apart from blank lines. All three compiled individually with GNU
Fortran against the matching pinned module files in both R4 and R8.

The generated serial and OpenMP R8 build rules apply
`-ffp-contract=off` to both BEMT and DBEMT C++ sources, as do the R4 unit
test builds. The OpenMP R8 AeroDyn driver rebuilt successfully after
the DBEMT interpolation change. This check covered compilation and linking.

## CPU acceptance at the current revision

Use the pinned Fortran build at the same precision as the comparison
baseline. For test commands and case details, see the [BEMT test
record](../tests/bemt/unit.md) and [DBEMT test record](../tests/dbemt/unit.md).

| Check | Result |
| --- | --- |
| R4 and R8 L0 | Six tests passed across BEMT, Brent, and DBEMT. |
| A1 module symbols | The serial R4, serial R8, and OpenMP R8 overlay AeroDyn archives each retain all 1,284 Fortran module symbols from their matching pin. The private DBEMT interpolation helper adds an archive symbol. |
| A2 change scope | The local diff and new files are limited to the BEMT/DBEMT overlays, C++ sources, tests, notes, and the shared kernel source list. |
| A3 AeroDyn/InflowWind DLL exports | All 12 public C export names and ordinals match the pin in serial R8 and OpenMP R8. |
| A3 OpenFAST DLL exports | Both serial R8 `libopenfastlib.dll` builds export the same 22 C names and ordinals. Both resolved all entries and returned success on allocating and deallocating two turbine instances. |
| OpenFAST DLL time stepping | The pinned pyOpenFAST `FastLibAPI` ran `Fake5MW_AeroLin_B1_UA4_DBEMT3` through both serial R8 DLLs to 1.1 s. Channel names and full-precision time series matched exactly (111 samples, 34 channels plus time). All four generated linearization files matched after excluding generation metadata. |
| A4 inputs and outputs | The serial driver run trees have 220 byte-identical saved input files per precision. All 14 binary output headers and payloads per precision match after excluding the description. For serial R8 BAR SineMotion with initialization VTK output enabled (surfaces and lines), all 20 generated files have matching paths, array schemas, and bytes. |
| A5 OFF fallback | The serial R8 `aerodynlib` archive built with `OPENFAST_KOKKOS=OFF` and matched all 1,284 externally defined Fortran module symbols in the unmodified pin. The three isolated OFF modules also matched all 45 scoped symbols in R4 and R8. |
| A6 multiple instances | The two-turbine `ad_MultipleHAWT` driver ran in one process. Both turbine outputs matched the same-precision pin in serial R4 and R8, excluding descriptions. The migrated C++ sources contain no mutable static or thread-local state. |
| Serial AeroDyn driver | Ten stock decks and 14 matching binary outputs per precision, excluding descriptions. |
| Four-thread OpenMP R8 AeroDyn driver | All ten decks and 14 outputs matched the OpenMP pin, excluding descriptions, across the initial run and follow-up. |
| Blade-node diagnostics | DBEMT modes 1, 2, and 3 matched the corresponding R4 and R8 baselines. |
| R8 AeroDyn/InflowWind C binding | Serial and four-thread OpenMP mode-2 driver runs matched their baselines, including nodal added mass. |
| Serial R8 coupled OpenFAST | AWT and continuous DBEMT mode 3 matched. The mode-3 linearization files also matched, excluding generation metadata. |
| Coupled MHK_RM1_Fixed | Fresh serial R8 outputs matched after excluding descriptions. Both full-suite runs passed this case. |
| Current OpenMP performance | P2 passed for the isolated mode-2 four-size sweep. Stock-deck P4 remains open. |
| CUDA build and device validation | Pending on a CUDA-capable environment. |

For each of the first seven OpenMP decks, the saved binary
payloads also match their serial R8 counterparts for both the pin
and the overlay. The comparison excludes file descriptions.

The serial R4 and R8 driver comparisons also ran one deck per DBEMT
mode with `OutFileFmt=1` and `OutFmt="ES25.17E3"` in scratch copies.
From the channel header through the last sample, text output matched
the same-precision pin exactly (70, 2,400, and 188 samples for modes 1,
2, and 3). These checks do not depend on packed binary rounding.
The same three high-precision text comparisons also passed with
the four-thread OpenMP R8 pin and overlay.
The serial R8 AeroDyn driver with `OPENFAST_KOKKOS=OFF` also built and
matched the pinned high-precision text output for all three decks.

### Reproducing the selected CPU runs

On an execution host with the repository's toolchain and r-test data,
the [build helper](../tools/openfast-build.sh) can configure the four
R8 builds from the pinned source. Run from the repository root.

```sh
mkdir -p build
OFK_TARGETS=aerodyn_driver bash tools/openfast-build.sh pin build/pin-omp -DOPENMP=ON
OFK_TARGETS=aerodyn_driver bash tools/openfast-build.sh fomp build/overlay-omp
OFK_TARGETS=openfast bash tools/openfast-build.sh pin build/pin-serial
OFK_TARGETS=openfast bash tools/openfast-build.sh off build/overlay-serial \
  -DOPENFAST_KOKKOS=ON -DKokkos_ROOT=/path/to/kokkos-serial

for build in build/pin-omp build/overlay-omp; do
  OMP_NUM_THREADS=4 OPENBLAS_NUM_THREADS=1 ctest --test-dir "$build" \
    -R '^(ad_MHK_RM1_Floating|ad_MultipleHAWT|ad_timeseries_shutdown)$' --output-on-failure
done
for build in build/pin-serial build/overlay-serial; do
  OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 ctest --test-dir "$build" \
    -R '^MHK_RM1_Fixed$' --output-on-failure
done
```

CTest compares with the stored r-test reference. For the same-precision
AeroDyn comparison, pass both OpenMP builds' `modules/aerodyn` directories
to `tests/bemt/compare_driver_outputs.py`. For coupled MHK, pass the two
`glue-codes/openfast/MHK_RM1_Fixed/MHK_RM1_Fixed.outb` file paths to that
same script. Use separate, untimed correctness runs and alternate
the pin and overlay in timing repeats with equal thread counts.

### OpenMP follow-up (2026-12-11)

At `bb8dd05`, reused the Windows GNU Fortran 16.2.0 Release R8
`openfast-pin-omp` and `openfast-overlay-omp` builds, with four OpenMP
threads and one OpenBLAS thread. Both variants passed the upstream
comparators for `ad_MHK_RM1_Floating`, `ad_MultipleHAWT`, and
`ad_timeseries_shutdown`. All four binary outputs matched after
excluding their descriptions. The upstream staging step copies a
preexisting `ad_driver.T2.outb` for `ad_MultipleHAWT`. The first run
left 19 bytes beyond the declared payload in both builds. Moving the
staged outputs aside and rerunning both drivers produced valid files
for the direct comparison.

The saved R4 and R8 BEMT, Brent, and DBEMT L0 executables also passed
when rerun directly. Their fixed cases and deterministic sweeps do not
close the seeded-random, coverage, or mutation checks in the L0 audit.

The fresh coupled `MHK_RM1_Fixed` runs from the serial Release R8
`openfast-pin-r8` and `openfast-overlay-r8` executables both completed
normally. Their binary headers and payloads matched after excluding
the descriptions.

The four-thread mode-2 OpenMP timing sweep at 19, 37, 73, and 145
nodes per blade produced matching binary outputs at each size. Median
paired overlay/pin wall-time ratios were 1.3934, 1.1681, 0.9459, and
0.8798, discarding the first of five alternating pairs. The sweep
overlapped the coupled run and full-suite build. Individual ratios
spanned 0.6222–2.8788, so these are diagnostic timings and do not
establish P2 or P4.

### Independent OpenMP retest

With the full-suite process stopped, the four-thread Release R8
mode-2 sweep passed P2 at every measured size. The [BEMT unit card](../tests/bemt/unit.md#cpu-follow-up-at-bb8dd05)
records the paired ratios. All four binary comparisons passed.

### Phase 3 full-suite follow-up

The serial Release R8 pin completed all 209 registered tests with
185 passes and 24 failures. The original log supplies tests 1–84.
After interruption, `ctest -I 85,209,1` in the same tree supplied
the other 125 results. Both AeroDyn unit checks passed.

The pin failed four stored-reference comparisons after normal driver
exits (`5MW_OC4Jckt_DLL_WTurb_WavesIrr_MGrowth`,
`MHK_RM1_Floating_MR_Linear`, `SD_AnsysComp2_Cable` and
`SD_AnsysComp3_PinBeamCable`). Sixteen Python tests failed to import
`pyOpenFAST`. Two others lacked `pytest` or `openfastDrivers`.
The NWTC and version unit tests failed opening `/dev/null` on Windows.
The overlay matched all 209 pin outcomes by name, with 185 passes,
24 shared failures and zero newly failing or missing cases. Both
builds used Release R8 with OPENMP off, one OpenBLAS thread, GNU
16.2.0 and the same isolated copy of OpenFAST 12fa3fc with r-test
dfb039d. The overlay used Kokkos 5.3.0 Serial. The copied tree's
build banner inherits the enclosing repository's Git description.

For the four shared reference failures, the jacket binary matched
after excluding the description. The MHK linearization matched from
`Simulation information` onward, with identical five reported state
differences against the stored reference. Both SubDyn output pairs
differed only on the generation timestamp line. The first-pass reports
are retained under `build-bemt-full-resume` in `test-pin.log`,
`pin-rest.xml` and `overlay.xml`. The combined `pin.xml` reconstructs
the first 84 cases from the console log. Targeted Python retries are
reported separately.

Of the 16 missing-`pyOpenFAST` cases, 14 passed on both sides on
targeted retry. The isolated interpreter used the pinned Python
bindings, VTK 9.7.2, npTDMS 1.14.0 and the GNU runtime DLLs. Eight
OpenFAST, three AeroDyn and one MoorDyn case passed directly. HydroDyn
needed UTF-8 input decoding and the wave tank needed its own build's
LabVIEW and MoorDyn DLLs staged together. For these last two, the
drivers and the upstream comparison-only runs both exited zero.

Counting those retries gives 199 passes and 10 unresolved cases per
build, with no new overlay failures. The InflowWind and SeaState
comparators rejected ragged arrays on both sides. Their generated
`Points.Velocity.dat` and `py_seastate.out` files matched line for
line after the timestamp header. `openfast_driver_stderr` still failed
12 assertions on the pin after fixing imports. The other seven unresolved cases
are the four stored-reference differences, the two Windows unit tests,
and the missing pytest dependency for `openfast_io_library`.

### CPU closeout

The [BEMT card](../tests/bemt/unit.md#cpu-closeout-on-2026-12-11)
records the stock timing sweep, the balanced MultipleHAWT retry,
mutation sensitivity and remaining branch gaps. The
[DBEMT card](../tests/dbemt/unit.md#cpu-closeout-on-2026-12-11)
records state lifetime and diagnostic checks. CPU differential
regression has no new failures. The follow-up
[BEMT](../tests/bemt/unit.md#cpu-boundary-checks-and-replay) and
[DBEMT](../tests/dbemt/unit.md#cpu-boundary-checks-and-replay)
checks include captured R8 calls and scalar timings. All sampled
outputs matched. The polar induction timing missed parity in both
windows. Whole-file branch coverage remains incomplete. The repository has no
tools/gate.sh in this checkout. Evidence comes from CTest, gcov and
the unit scripts. No production paths or placement decisions changed.

The [formal CPU non-performance matrix](../tests/bemt/cpu-acceptance.md)
closes the migrated branch and sentinel checks. The CPU host path
passes the scoped API and regression gates. Device placement remains
ineligible. The matrix records the separate performance exclusion,
CUDA gap and incomplete effort data.

The [polar induction follow-up](../tests/bemt/unit.md#polar-induction-cpu-optimization-on-2026-12-11)
keeps load preparation, low-load axial induction and the residual
in the Fortran caller. It also reuses the yaw cosine when computing
the non-momentum threshold. The saved-input replay cleared local
parity against 12fa3fc with bitwise results. The separate 145-node
driver comparison showed no end-to-end timing gain.

The [balanced timing and stage profile](../tests/bemt/unit.md#145-node-polar-driver-timing-and-stage-attribution)
for the 145-node polar deck found a median wall ratio of 0.9994
against the pin under fixed affinity. The polar induction routine
accounts for roughly 4% of instrumented step time. Most time is in
the surrounding updates and output calculations. All saved binary
payload comparisons passed.

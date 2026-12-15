# AeroDyn Calc_WriteOutput

Analysis at overlay `673acec` against frozen `12fa3fc`
(`AeroDyn_IO.f90:86–604`). Host ordinary-output evaluation with
class B as the proposed equivalence target. The
[contract and L0 case matrix](../../notes/aerodyn-calc-write-output-placement.md)
record dependencies, write boundaries and acceptance criteria.
The overlay implements the common BEMT/FVW arithmetic on the host.
The initial self-check and the port acceptance evidence are recorded
below.

## Original versus renamed original on 2026-12-12

First compiled two copies of the frozen routine, one with the
module renamed, in Serial R8 Debug with bounds checks and coverage.
The harness checks independent expected values as well as the paired
outputs. The Release runs use the original library in each matching
GNU 16.2 build and a renamed oracle at the same precision, with
floating-point contraction disabled in the harness. The OpenMP
build runs with four threads configured. Each L0 invocation itself
is scalar.

| L0 group | Calls per build | Serial R4 | Serial R8 | OpenMP R8 |
| --- | ---: | --- | --- | --- |
| tower_node_gather | 2 | PASS | PASS | PASS |
| blade_gather_and_frames | 3 | PASS | PASS | PASS |
| mhk_nacelle_and_tailfin | 8 | PASS | PASS | PASS |
| clearance_allocation | 4 | PASS | PASS | PASS |
| zero_blades_and_output_limits | 5 | PASS | PASS | PASS |
| hub_and_root_load_transfer | 6 | PASS | PASS | PASS |
| rotor_coefficient_threshold | 8 | PASS | PASS | PASS |
| bemt_samples_and_angles | 6 | PASS | PASS | PASS |
| fvw_wing_map_and_skew | 9 | PASS | PASS | PASS |
| partial_writes_and_repeat | 9 | PASS | PASS | PASS |
| seeded_valid_fixtures (1 and 7) | 400 | PASS | PASS | PASS |
| Total | 460 | 0 differences | 0 differences | 0 differences |

The harness builds independent motion, load and destination meshes
using NWTC APIs, including load-to-motion siblings internal to
each fixture. It compares the full `AllOuts(0:MaxOutPts)` and
`Vind_i` bitwise, alongside initialized hub/root and augmented/lumped
mesh load and displacement fields. It checks mapping indices,
arms and distances for nearest-neighbor maps, interpolation
weights for augmentation maps and seeded displacement scratch.
Allocation, bounds, remap state and complete diagnostics are
checked where appropriate. Input checks cover fixture sentinels
and populated fields, including the blade loads and the untouched
caller `WriteOutput`. Disabled channels and the fourth blade's
untouched induced-velocity array are tested independently.

Separate checks exercise original geometry and time-sample selection,
ULP neighbors of the signed rotor coefficient threshold, the FVW
TSR guard, and analytical integrated force including an extra blade.
Repeated evaluations exercise a movement with map reuse, then a
remap, and an interleaved BEMT/FVW fixture verifies isolated rotor
state. This is not a test of the external ADI/C lifecycle.

## Coverage and limits

| Pinned scope | Executable lines hit | GCC branch directions taken |
| --- | ---: | ---: |
| Radius, speed and skew helpers | 21/21 | 67/116 |
| Entry and dispatch | 18/18 | 20/30 |
| Common output | 173/173 | 905/1728 |
| BEMT output | 48/48 | 439/862 |
| FVW output | 46/46 | 379/746 |

The scoped line result is **306/306**. The GCC directional totals
include generated Fortran bounds, descriptor and array-temporary
paths. Error paths in the externally linked ModMesh implementation
are not measured. The fixtures use valid committed meshes. They do
not inject mapped-load errors or attempt to compare undefined fields
and pointer identities. The checks do not serialize the full
AeroDyn state. The real-run L0b and full Phase 3 results are
recorded below.

All five negative controls were detected in their intended group.
They change the tower node index, transpose the tower rotation,
disable tower-only clearance, make the coefficient guard inclusive,
or force the FVW TSR zero branch. They were compiled as disposable
Serial R8 candidates outside the original and overlay source trees.

## Reproduction

The local launcher uses the GNU pin builds and OpenBLAS. Set
OMP_NUM_THREADS=4 for the OpenMP configuration and use a fresh
destination per run. Saved results are under `build-calc-write-l0`
in `release-check-*.log`, `release-check-coverage` and `mutations`.

```sh
python tests/aerodyn-calc-write-output/run_l0.py ../openfast-pin-r8 build-l0-write-debug --coverage
python tests/aerodyn-calc-write-output/check_coverage.py build-l0-write-debug/AeroDyn_IO_ref.f90.gcov
python tests/aerodyn-calc-write-output/run_l0.py ../openfast-pin-r4 build-l0-write-r4
python tests/aerodyn-calc-write-output/run_l0.py ../openfast-pin-r8 build-l0-write-r8
python tests/aerodyn-calc-write-output/run_l0.py ../openfast-pin-omp build-l0-write-omp
python tests/aerodyn-calc-write-output/check_mutations.py ../openfast-pin-r8 build-l0-write-mutations
```

## Host C++ port on 2026-12-12

`AeroDyn_IO.f90` retains the public `Calc_WriteOutput` signature,
geometry and trigonometry, mesh operations and side effects, load
accumulation order, channel indexing and final writes. With
`OPENFAST_KOKKOS=ON`, it calls three precision-specific internal C
interfaces for flow quantities, section coefficients and loads,
and rotor coefficients. The implementation lives in
`src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp`.
It keeps the BEMT reconstructed coefficients distinct from the FVW
stored coefficients and uses the stored lift coefficient for circulation.
Fortran supplies the `0.04_ReKi` rotor coefficient cutoff. The
C++ expressions preserve the evaluation order, use the corresponding
`ReKi` type, and build with floating-point contraction disabled.
The port adds no persistent state. The whole preprocessed
`AeroDyn_IO.f90` in OFF matches the pin after filtering blank lines.

| Release configuration | Calls per path | ON vs `12fa3fc` | OFF vs `12fa3fc` | Defined symbols per object (pin, ON and OFF) |
| --- | ---: | --- | --- | ---: |
| Serial R4 | 460 | 0 differences | 0 differences | 102 |
| Serial R8 | 460 | 0 differences | 0 differences | 102 |
| OpenMP R8, 4 threads configured | 460 | 0 differences | 0 differences | 103 |

All groups above passed, including both seeds. Comparisons cover
output bits and write state, including sentinels, remap data and
input preservation. Serial R8 Debug ON also passed all 460 calls
with Fortran bounds checks. The pin, ON and OFF have identical
defined symbol lists for each configuration. ON references the
three private `ofk_output_*` symbols and OFF references none.
The SetOutParam L0 launcher links the new object for the shared
Fortran module. Its Serial R8 ON smoke test passed all 13 groups.

The normal CMake Release OpenMP R8 build linked `aerodyn_driver`.
Four-thread paired runs with one OpenBLAS thread matched all six
decoded `.outb` headers (excluding descriptions) and packed payloads
across `ad_BAR_SineMotion`, `ad_5MW_GSPotent`, `ad_MHK_RM1_Fixed`,
`ad_MultipleHAWT`, and `ad_B1n2_OLAF`. Packed payload equality
does not establish bitwise equality of the unquantized time series.
The existing VTK path was exercised as a side effect of these
driver runs. The 20 BAR initialization VTK files matched byte for
byte and the 61 OLAF VTK relative paths matched. The full
Phase 3 suite is recorded below.

Run each configuration twice, with `--overlay on` and
`--overlay off` and a fresh build directory for each mode. The
launcher uses the pin's compiler flags and libraries for the named build.

```sh
python tests/aerodyn-calc-write-output/run_l0.py ../openfast-pin-r4 build-l0-write-r4-on --overlay on
python tests/aerodyn-calc-write-output/run_l0.py ../openfast-pin-r8 build-l0-write-r8-on --overlay on
python tests/aerodyn-calc-write-output/run_l0.py ../openfast-pin-omp build-l0-write-omp-on --overlay on
python tests/aerodyn-calc-write-output/run_l0.py ../openfast-pin-r8 build-l0-write-bounds --overlay on --coverage
```

Local artifacts are under `build-calc-write-l0/` in
`port-{r4,r8,omp}-{on,off}.log`, `port-bounds.log`,
`integration-build.log` and `checks-on/`.

## High-precision driver and API checks on 2026-12-15

Used four-thread OpenMP R8 Release builds with one OpenBLAS thread
and fresh copies of the `dfb039d` driver inputs. Set
`OutFileFmt=1` and `OutFmt="ES26.17E3"`. Compared complete channel
name and unit rows and every rendered sample, excluding the driver
preamble.

| Driver case | Output rows per turbine | Overlay vs pin | OFF vs pin |
| --- | --- | --- | --- |
| `ad_BAR_SineMotion` | 70 | Exact | Exact |
| `ad_BAR_SineMotion_UA4_DBEMT3` | 188 | Exact | Exact |
| `ad_MHK_RM1_Fixed` | 600 | Exact | Exact |
| `ad_MultipleHAWT` | 3 + 3 | Exact | Exact |
| `ad_B1n2_OLAF` | 60 | Existing overlay differences, isolated below | Exact |

The OLAF run has 352 differing rendered values against the pin.
The first difference is `AB1N001Vindx` at 0.1000 s. The maximum
absolute delta is `2.274e-13`, and the maximum
`abs(delta) / max(1, abs(pin))` is `7.164e-16`. A control driver
relinked with only the `AeroDyn_IO.f90` object from `673acec`
reproduced the current overlay's complete OLAF output exactly.
It used the same compiler flags and all other objects from the
current OpenMP overlay. This isolates the observed differences
from the `Calc_WriteOutput` change.

The full Serial R8 pin and overlay builds exported identical names
and ordinals from all ten shared libraries using
`tests/bemt/check_cpu_exports.py`. The normal OpenMP R8 OFF build
also rebuilt `aerodyn_driver` and passed the text checks above.
The normal Serial R4 ON build linked `aerodyn_driver` and matched
all 70 samples and the channel and unit rows in `ad_BAR_SineMotion`
against the Release Serial R4 pin build.
Independent four-thread overlay repeats reproduced all six text
outputs exactly.
Local evidence is under `build-calc-write-phase3/` in
`driver-text-verified.log`, `relink-pre-port.log`, `exports.log`,
`build-off.log`, `build-r4-resumed.log` and `r4-driver-text.log`.

## Gate status for the ordinary-output unit

| Gate | Status | Evidence or remaining scope |
| --- | --- | --- |
| A1 | Pass | Identical defined `AeroDyn_IO` symbol lists in all three L0 configurations. The public Fortran signature is unchanged. |
| A2 | Pass | Production changes are the `Calc_WriteOutput` body in `AeroDyn_IO.f90`, its host C++ source and the kernel build list. Unit tests, the shared-module link update in the SetOutParam test, and the notes and ledger accompany them. |
| A3 | Pass on Windows | Identical export names and ordinals across ten DLLs. |
| A4 | Pass for exercised paths | Exact ordinary-output channel and unit rows. OFF agrees with the pin and existing OLAF overlay differences are reproduced by the pre-port control. BAR initialization VTK bytes and OLAF VTK paths match in the earlier smoke. |
| A5 | Pass | The normal Serial R4 ON and OpenMP R8 OFF driver builds completed and matched their respective pin drivers on the exercised paths. The preprocessed OFF source and defined symbols match the pin. |
| A6 | Pass for exercised paths | Stateless C++ plus interleaved L0 fixtures and both `ad_MultipleHAWT` turbine outputs. |
| A7 | N/A | No device-resident state. |
| A8 | CPU pass | Kokkos 5.3.0 Serial and OpenMP builds ran locally. The CUDA build of the overlay is still unverified. |
| R1 | CPU pass | Zero differences per L0 comparison across Serial R4, Serial R8 and OpenMP R8. The unit has no device kernel. |
| R2 | Partial | Fixed cases cover the application guards in the placement audit and execute 306/306 oracle lines. ModMesh error injection and all generated branch directions remain outside the measured coverage. |
| R3 | Pass | `0.04_ReKi` is passed by the shim and checked on both sides of the cutoff. The moved `0.5` and `1000000` literals are exactly representable in both kinds. The FVW `SiKi` TSR guard stays in Fortran. |
| R4 | Pass | Bitwise comparison of complete output arrays and initialized mesh and map state preserves sentinel regions. |
| R5 | Pass for the CPU ordinary-output path | 180 captured BEMT/OLAF calls each matched the original and overlay bit for bit after restoring recorded mesh siblings. See the L0b results below. |
| R6 | Pass relative to the pin | Full Phase 3 covers all 209 registered tests. Both AeroDyn unit tests pass on both builds. The verified failure sets are identical. |
| R7 | Pass for exercised CPU paths | Independent OpenMP R8 overlay runs gave identical high-precision text for all six files. Only one strict arithmetic implementation is used. |
| R8 | Checked OLAF case matches the pre-port control | The same-overlay pre-port control exactly reproduces the OLAF text. The scaled baseline-envelope study remains pending. |
| P1 | Reported at the routine boundary | The disposable timing probe reports time per `Calc_WriteOutput` call. The 145-node paired median is 1.012× the pin and 0.992× the pre-port control. |
| P2 | Local median pass | All four OpenMP R8 sweep medians satisfy the 0.95 speed threshold. Three timing intervals cross the threshold. |
| P4 | Local median pass | The five small-case median wall ratios are below 1.10. The short OLAF case has the widest variation across the two runs. |
| P3, P5, P6 | N/A for the host unit | No device kernel, GPU crossover or device allocations. |
| L1–L4 | Host placement | Work follows output nodes and host-owned meshes. See the placement note for the caller and data dependencies. |
| F1–F5 | N/A | No framework stages were fused. |

## Full Phase 3 regression on 2026-12-15

Compared `12fa3fc` with the overlay based on `673acec`, including
the `Calc_WriteOutput` port. Both builds used the same prepared
pin source, r-test data `dfb039d`, GNU 16.2.0 Release R8,
Fortran OpenMP OFF and one OpenBLAS thread. The overlay used
Kokkos 5.3.0 Serial. Each build registered 209 tests.

| Evidence | Pin passed / failed | Overlay passed / failed | Overlay-only failures |
| --- | ---: | ---: | ---: |
| First valid result per test, 209 pairs | 185 / 24 | 185 / 24 | 0 |
| With paired dependency follow-ups | 199 / 10 | 199 / 10 | 0 |

The initial six-worker CTest invocations overlapped and were
interrupted by Windows process errors including `0xc000026b`.
Each run retained completed results from before the launch errors.
The remaining inventories ran with four workers per build.
`StC_test_OC4Semi_blade2` was interrupted on both sides in the
first logs and passed on both sides when its registered command
was run again. Its valid retries are included in the table.
`md_VIV` and both AeroDyn unit tests passed on both builds in this round.

Fourteen Python dependency failures recovered on each build.
InflowWind and SeaState still failed in their comparators when
reading ragged arrays. One batch SeaState overlay retry first
returned exit 10. The isolated paired retry reproduced the same
ragged-array error with exit 1 for both builds. The two regenerated
numeric files match after their timestamp lines. Four stored-reference
failures produced matching pin and overlay data after excluding the
binary description, linearization preamble or SubDyn generation
timestamp. The remaining shared failures are `nwtc_library_utest`,
`versioninfo_utest`, `openfast_io_library` and
`openfast_driver_stderr`.

The [209-case results table](phase3-results.csv) records the valid
initial and verified outcomes. Raw logs from the interruption,
resumed CTest JUnit reports, retry logs and paired output checks
are under `build-calc-write-phase3/`. For a fresh full paired run,
use the existing [JUnit comparison tool](../aerodyn-setoutparam/compare_rtest.py).

## R5 real-run capture and replay on 2026-12-15

`run_l0b.py` inserts a probe in a build-directory copy of the
`12fa3fc` Fortran routine. The pinned AeroDyn driver runs the
`dfb039d` cases and captures the first 20 calls to
`Calc_WriteOutput` per case. The stock `ad_B1n2_OLAF` input
requests only all-blade-node outputs. The runner enables two
ordinary blade nodes and adds `RtAeroCp`, `B1N1VRel`, `B1N1Re`,
`B1N1Cl` and `B1N2Fn` in its disposable deck to exercise ordinary
rotor and section output. The BEMT case decks are used as supplied.

The probe writes the actual arguments before the call and the
observable result after it using the pin's Registry stream format.
`MeshPack` omits sibling links (`ModMesh.f90:1512`). The test
records those associations separately and rebuilds them with
`MeshCopy(MESH_SIBLING)`, preserving shared geometry, remap flags
and individual mesh fields. The first call in each case restores
pairs within the argument meshes. The next 19 calls restore the
actual external partners of the time-history meshes. This is eight
pairs per BEMT call and four per OLAF call. Each replay initializes
NWTC constants and calls the public Fortran `Calc_WriteOutput`
with an independent deserialization of the same snapshot.

| Captured case | Calls per configuration | Serial R4 | Serial R8 | OpenMP R8, 4 threads configured |
| --- | ---: | --- | --- | --- |
| `ad_BAR_SineMotion` (BEMT) | 20 | Exact | Exact | Exact |
| `ad_BAR_SineMotion_UA4_DBEMT3` (BEMT) | 20 | Exact | Exact | Exact |
| `ad_B1n2_OLAF` (FVW) | 20 | Exact | Exact | Exact |

Each cell required 20 exact original replays before testing the
overlay. Across all configurations, 180 original and 180 overlay
replays matched the live pin results byte for byte. The compared
records contain status and diagnostics, full `AllOuts` and
`Vind_i` arrays with their bounds, hub/root destination meshes,
both load maps per blade (including work meshes and mapping
scratch), the caller input/output meshes and `WriteOutput`, and
the sibling and remap state. The captures cover sample index 1,
which is what `RotWriteOutputs` passes on this driver path
(`AeroDyn.f90:2547–2561`). The synthetic L0 still supplies the
alternate sample and artificial edge cases.

The GNU/Ninja Release launcher takes the corresponding pin build
and a fresh destination. Use the matching toolchain on `PATH`,
set `OMP_NUM_THREADS=4` for the OpenMP build, and use
`--replay-only` to keep an existing set of captures.

```sh
python tests/aerodyn-calc-write-output/run_l0b.py ../openfast-pin-r4 build-l0b-write-r4
python tests/aerodyn-calc-write-output/run_l0b.py ../openfast-pin-r8 build-l0b-write-r8
OMP_NUM_THREADS=4 python tests/aerodyn-calc-write-output/run_l0b.py ../openfast-pin-omp build-l0b-write-omp
```

The Windows runs used the prepared `dfb039d` data via
`--rtest build-bemt-full-resume/source/reg_tests/r-test`.
The local `build-calc-write-l0b-{r4,r8,omp}/` directories hold
the snapshots, replay logs and per-case `results.csv`. The binary
snapshots stay in the ignored build trees.

## OpenMP CPU timing on 2026-12-15

Compared the unchanged `12fa3fc` Release R8 driver, the current
overlay and a control linked with the `673acec` `AeroDyn_IO`
object and the rest of the current overlay. All three use GNU
16.2.0, four Fortran OpenMP threads, one OpenBLAS thread and the
same Windows CPU affinity mask `0xF`. Every case ran a warm-up
triplet and 12 measured triplets, with all six launch orders
appearing twice. Each driver invocation reproduced the pin's
binary output headers and packed payloads after excluding the
description. Wall time includes driver startup and output I/O.

| Driver case | Median overlay / pin wall | Nominal 96% interval | Median overlay / pre-port control wall |
| --- | ---: | ---: | ---: |
| `ad_BAR_SineMotion` | 1.006 | 0.992–1.047 | 1.006 |
| `ad_BAR_SineMotion_UA4_DBEMT3` | 0.987 | 0.973–1.032 | 0.991 |
| `ad_MHK_RM1_Fixed` | 0.996 | 0.979–1.011 | 0.979 |
| `ad_B1n2_OLAF` | 1.032 | 0.908–1.225 | 1.094 |
| `ad_MultipleHAWT` | 0.950 | 0.746–1.010 | 0.995 |
| 19 nodes per blade | 1.032 | 0.982–1.097 | 1.047 |
| 37 nodes per blade | 1.009 | 0.949–1.065 | 1.005 |
| 73 nodes per blade | 0.965 | 0.954–1.046 | 1.005 |
| 145 nodes per blade | 1.030 | 0.987–1.070 | 1.028 |

Intervals use the third and tenth order statistics of the 12
paired wall ratios. The BEMT sweep uses the staged NREL 5 MW
decks, polar BEM and three selected ordinary blade nodes at
the root, middle and tip, with 800 time steps per run. The OLAF
case uses the ordinary channels added in the L0b input copy.
P2's speed floor of 0.95 corresponds to a wall ratio of 1.0526.
All four sweep medians meet it, with interval crossings at
19, 37 and 145 nodes. All five small-case medians meet P4's
1.10 wall limit.

A second set of 12 balanced triplets gave an overlay/pin median
of 1.017 at 19 nodes and 0.915 for `ad_B1n2_OLAF`. Their
overlay/pre-port medians were 0.995 and 0.983. The apparent
4.7% and 9.4% gaps against the pre-port control in the first
set did not reproduce in these repeats.

Raw wall and process CPU times and summaries are under
`build-calc-write-p2-p4/` in `timings.csv`, `summary.csv` and
`follow-up/`. The uninstrumented runs reached the same packed
driver outputs across all three executables.

### Time inside Calc_WriteOutput

Disposable driver and `AeroDyn_IO` copies timed the full Fortran
entry point, including mesh transfers and writes. The same three
variants ran one warm-up triplet and six measured triplets, one
per launch order. Each instrumented run matched the pin's packed
driver output. Back-to-back clock readings measured 13–170 ns.
Times below include the clock overhead.

| Driver case | Calls per run | Pin median µs/call | Pre-port median µs/call | Overlay median µs/call | Paired median overlay / pin | Paired median overlay / pre-port |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `ad_BAR_SineMotion` | 71 | 197.6 | 169.3 | 125.1 | 0.668 | 0.802 |
| `ad_B1n2_OLAF` | 61 | 32.3 | 36.0 | 36.5 | 1.025 | 0.893 |
| 19 nodes per blade | 801 | 119.1 | 109.9 | 107.3 | 0.904 | 0.981 |
| 145 nodes per blade | 801 | 705.4 | 720.5 | 770.6 | 1.012 | 0.992 |

Paired ratios are computed within triplets before taking the
median. At 145 nodes the paired ratios ranged from 0.935 to 1.253
against the pin and from 0.950 to 1.256 against the pre-port
control. The stage results show substantial run-to-run variance.
They do not isolate the arithmetic helpers or establish a stable
gain or slowdown inside this routine.

The individual timing records are in
`build-calc-write-p2-p4/stage-final/stage.csv`. The local
`build-calc-write-l0/build-calc-write-{perf,perf-followup,stage}.py`
launchers staged, timed and checked the three runs.

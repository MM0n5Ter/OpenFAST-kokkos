# AeroDyn Calc_WriteAllBldNdOutput

Analysis base `eab3880`. Frozen Fortran oracle `12fa3fc`.
Equivalence target B for all numeric output and exact error
and write-state parity. Placement is host C++ behind the existing
Fortran interface, with host-owned mesh and output data.

The [placement and L0 plan](../../notes/aerodyn-calc-write-all-bld-nd-output-placement.md)
records the signature and argument ownership, caller and setup
dependencies, per-output packing formula, branch audit, test matrix
and acceptance criteria.

| Gate | Current evidence |
| --- | --- |
| Placement L1–L4 and fusion F1–F5 | The solver produces the source values. The unit reads host-owned state and writes requested channels in the existing host buffer. The implementation has no fusion or residency change. |
| API A1–A8 | CPU interfaces, symbols, Windows DLL exports, multi-instance driver and fallback checks passed on the paths below. A7 is inapplicable. A8 has CPU evidence only. |
| Regression R1–R7 | CPU L0 and 204 captured calls passed. Phase 3 and both post-sync strict runs had no new failures across 209 tests after retries. The raw repeat had one extra initialization failure. OFF and omp-fast passed R6. The local GNU fomp-strict R6 blocker cleared on targeted retest. The original failure remains in the matrix. R2 has an invalid pin read and residual fixture gaps. CUDA is unverified. |
| Performance P1–P6 | P1 reported below. P2 and P4 pass by paired medians. No device allocations or transfers. |

## Frozen self-differential on 2026-12-15

[Driver](l0_all_blade_node.f90) and [launcher](run_l0.py) compare the stock
module with a renamed copy of the same pin. Both use the same precision,
OpenMP setting, noncontracting arithmetic and pinned libraries in each run.
The checked build instruments the unit and test with GNU bounds checks and
coverage against Serial R8 Release libraries. Release uses O3. OpenMP R8
used four threads. These results validate the harness before a port.

### Results per configuration

| Group | Pairs per build | Checked R8 | Serial R4 | Serial R8 | OpenMP R8 |
| --- | ---: | --- | --- | --- | --- |
| `layout_and_aliases` | 2 | PASS | PASS | PASS | PASS |
| `disabled_and_zero_extent` | 6 | PASS | PASS | PASS | PASS |
| `runtime_unknown_id` | 3 | PASS | PASS | PASS | PASS |
| `nodal_setup_and_headers` | 16 | PASS | PASS | PASS | PASS |
| `public_dispatch_inventory` | 4 | PASS | PASS | PASS | PASS |
| `frames_and_load_projection` | 2 | PASS | PASS | PASS | PASS |
| `bemt_samples_and_angles` | 4 | PASS | PASS | PASS | PASS |
| `fvw_rotor_and_wing_offsets` | 4 | PASS | PASS | PASS | PASS |
| `section_coefficients_and_flow` | 2 | PASS | PASS | PASS | PASS |
| `quasisteady_and_bem_debug` | 3 | PASS | PASS | PASS | PASS |
| `clearance_and_geomphi` | 3 | PASS | PASS | PASS | PASS |
| `ua_weights_and_states` | 5 | PASS | PASS | PASS | PASS |
| `mhk_buoyancy_and_cavitation` | 3 | PASS | PASS | PASS | PASS |
| `seeded_layout_and_state_1` | 200 | PASS | PASS | PASS | PASS |
| `seeded_layout_and_state_7` | 200 | PASS | PASS | PASS | PASS |

Each build ran 441 evaluator pairs (41 fixed and 400 seeded) and 16
separate setup/header checks. The inventory comes from 169 public names.
Each run reached 156 positive dispatch IDs plus ID 0 and injected
unknown IDs. The latter exercise fatal diagnostics, subsequent valid
writes without cursor advance, and untouched slots.

There were zero differences in complete output bits including signed
zero, status, full diagnostic text and checked write ranges. The test
compares pre/post Registry bytes separately on both sides for rotor
parameters, global parameters, input, rotor misc, FVW misc, continuous
and other states, inflow and blade load meshes. It checks ordinary
and acoustic prefixes and spare suffixes via sentinels. Setup and
header fixtures also compare counts, selected nodes and metadata.
Serialization checks cover packed fields only. They cannot establish
raw pointer identity or detect stores of an identical value.

### Isolated pin behavior

- Non-FVW `GeomPhi` without `ValidPhi` ran in two separate processes
  per build. Both checked copies exited 2 at
  `AeroDyn_AllBldNdOuts_IO.f90:1032` on W2B index 1 above bound 0.
  Only FVW associates W2B at line 312. Both copies in all three Release
  configurations returned success, blank diagnostics and exactly two
  ones with intact guards. Exclude this invalid read from deterministic
  equivalence. The initialized and FVW cases stay in the ordinary matrix.
- Serial R8 live `ad_B1n2_OLAF` used two disposable input decks and
  a test copy of `AeroDyn.f90:2560–2609`. Each call seeded all of
  `m%Vind_i` with -987.25 before ordinary dispatch. With nodal output
  alone, all 61 calls preserved it and both nodes returned it through
  `Vindxi`. With one ordinary `RtAeroCp` channel, all 61 replaced the
  sentinel throughout and `Vindxi` matched the producer. In both runs
  `Vindx` matched the independent mapped-wing formula
  `-BN_UrelWind_s(1,node)*BN_AxInd(node)` at each node
  (`AeroDyn_AllBldNdOuts_IO.f90:416–466`). No default value can be
  inferred for uninitialized storage.
- Setup clamped four requested blades to three. With zero channels
  the warning survived. With VUNDXI the subsequent lookup cleared it
  (`AeroDyn_AllBldNdOuts_IO.f90:1332–1348,1414–1418,1540–1543`).

### Sensitivity and remaining coverage

All six disposable R8 mutations failed the complete-buffer comparison.
The first differing slots were 6 for a shifted prefix, 6 for a forced
first rotor row, 942 for a changed polar axis, 930 for reversed VUNDXI
nodes, 6 for advancing the cursor on an unknown ID and 6 for writing
one on ID 0. No mutation was applied to the checkout sources.

Checked oracle gcov reported 676/686 executable lines (98.54%) across
the module and 56.98% of 8622 branch directions taken, including
compiler-generated checks. The evaluator reached 538/542 lines,
headers 16/16, setup 49/53 and lookup 73/75. Missing lines were the
automatic R_pi declaration (299), the loop after the invalid read
(1033–1035), allocation failures (1346–1347 and 1620–1621) and initial
node token read failure (1354–1355). Bad numeric input was tested.

At the self-check stage the remaining work included interleaving two rotors on persistent state,
a fourth blade at caller level, a combined ordinary/AA/nodal caller,
and live BEMT and OLAF differential replay. This run makes no claim
for ON/OFF overlay equivalence, Phase 3, GPU or performance.

### Reproduction

Use fresh destinations, GNU Fortran and gcov on PATH, pinned Release
build trees with OpenBLAS and the pinned r-test data at dfb039d.
Run from this test directory, supplying the paths via shell variables.

```sh
python run_l0.py "$PIN_R8" "$OUT/checked" --debug
python run_l0.py "$PIN_R4" "$OUT/r4"
python run_l0.py "$PIN_R8" "$OUT/r8"
OMP_NUM_THREADS=4 python run_l0.py "$PIN_OMP" "$OUT/omp"
python run_l0.py "$PIN_R8" "$OUT/caller" --caller --rtest "$RTEST"
```

Each direct run writes matrix.log and two geomphi-*.log files. Use
`--probe-only` to isolate the fallback. Caller logs are in nodal-only
and ordinary-control. The user requested the frozen L0 characterization
and resumed the results review. Cost is recorded in the local ledger.

## Host implementation and CPU verification on 2026-12-15

```fortran
Calc_WriteAllBldNdOutput(p, p_AD, u, m, m_AD, x, y, OtherState, RotInflow, Indx, iRot, ErrStat, ErrMsg)
```

The public signature, intents and TARGET attributes at
`AeroDyn_AllBldNdOuts_IO.f90:272–286` remain unchanged. Inputs include
one-based Indx, iRot and selected node IDs. The INOUT y supplies blade
loads. Writes replace only the nodal suffix of y%WriteOutput after the
ordinary and AA prefixes. ErrStat and ErrMsg are OUT. An invalid dispatch
ID contributes a fatal diagnostic without consuming any output slots.

The ON shim resolves Registry, wake and mesh storage per channel and
blade. It retains the pin's mixed-kind polar MATMUL, diagnostic dispatch
and direct access to the five noncontiguous UA state components. The
host [C++ evaluator](../../src/modules/kokkos/src/aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp)
gathers selected nodes, projects vectors and evaluates the numeric
formulas. It uses R4/R8 entry points, a single noncontracting body for
both modes, no global state and no device transfers. All numeric results
have a class B target on defined inputs. No caller or setup edits.

One intentional safety decision applies to the ON path. Absent
non-FVW ValidPhi produces ones without the pin's invalid wing lookup.
The isolated checked pin process exited 2 and checked ON exited 0 with
the expected ones. OFF retains the original path. Nodal Vind_i reads
still consume caller storage as supplied. No producer was added.

### L0 and API

Every group in the frozen table passed again in each column below.
Each entry counts evaluator pairs plus the separate setup/header checks.

| Build | ON | OFF | ON vs pin worst bit difference |
| --- | --- | --- | --- |
| Serial R4 | 441 + 16 | 441 + 16 | 0 |
| Serial R8 | 441 + 16 | 441 + 16 | 0 |
| OpenMP R8, four threads | 441 + 16 | 441 + 16 | 0 |
| Checked Serial R8 | 441 + 16 | See frozen checked run | 0 |

All seven matrix logs have identical contents. Each includes the
156 positive IDs, ID 0, default handling and seeds 1 and 7. Output
bits, packed state, guards and diagnostics all agreed. Separate Release
fallback probes returned ones. The four defined Fortran module procedure
symbols matched the corresponding pin object in every Release ON and OFF
build. Each ON object references only its matching private nodal C entry
point. OFF references neither. The OFF preprocessor output matched the
pin after removing blank lines and trailing whitespace.

### R5 real-input replay

[Capture and replay](run_l0b.py) instruments a disposable copy of the
pin at `AeroDyn.f90:2609` after the caller prepares the tail and local
frames. It reuses the ordinary unit's Registry and mesh sibling graph
helpers. [Replay](l0b_replay.f90) invokes the public nodal interface
using the restored rotor alias. Each cell counts captured states
whose original and ON replays both matched the live pin result bytes,
including output, diagnostic, mesh and recorded write state.

| Driver input | Serial R4 | Serial R8 | OpenMP R8 |
| --- | ---: | ---: | ---: |
| ad_BAR_SineMotion_UA4_DBEMT3 | 20 | 20 | 20 |
| ad_MHK_RM1_Fixed with Fbxi, Mbya, VRel | 20 | 20 | 20 |
| ad_B1n2_OLAF, nodal only | 20 | 20 | 20 |
| ad_MultipleHAWT | 8 | 8 | 8 |
| Total | 68 | 68 | 68 |

The first OpenMP capture collected all eight multi-turbine calls.
The original test expected 20 even for this short run. After correcting
that check, replay reused the same captures. All 204 states used sample
1. Sample 2 coverage comes from synthetic L0. The live MHK deck's
original nodal list was empty, so only disposable copies were extended.

### CMake driver and reproducibility

The normal OpenMP R8 CMake build linked aerodyn_driver with Kokkos
5.3.0. [High-precision comparisons](compare_driver.py) used ES26.17E3,
four OpenMP threads and one OpenBLAS thread. Headers, units and all
data rows matched the pin in strict mode for BAR (188), MHK (600),
OLAF (60) and both MultipleHAWT turbines (3 each). Fast four-thread
repeats and a one-thread run matched the initial fast output exactly.

In default fast mode OLAF had 352 rendered values different from the
pin, starting with AB1N001Vindx on data row 2. Relinking the identical
driver with the pinned AeroDyn_AllBldNdOuts_IO.f90.obj before
libaerodynlib.a reproduced every fast output row and all 352 differences.
The control isolates this pre-existing difference from the new unit.
The remaining three fast cases matched the pin. The driver text evidence
is separate from the direct binary comparisons.

### Reproduction for the port

Run from the unit directory with a matching GNU build for each precision.
Set OMP_NUM_THREADS to 4 for OpenMP and 1 for Serial. The driver command
uses a normal OpenMP R8 overlay build. For the fast control add
`--control "$RELINKED_BUILD"` and use OFK_MODE=fast in a fresh directory.

```sh
python run_l0.py "$PIN" "$OUT/on" --overlay on
python run_l0.py "$PIN" "$OUT/off" --overlay off
python run_l0.py "$PIN_R8" "$OUT/check" --overlay on --debug
python run_l0b.py "$PIN" "$RTEST" "$OUT/live"
OFK_MODE=strict python compare_driver.py "$RTEST" "$PIN_OMP" "$DRIVER" "$OUT/text"
```

Local evidence is under build-nodal-port-*, build-nodal-live-*,
build-nodal-driver, build-nodal-control and build-nodal-text in the
primary workspace. The user requested continued progress after L0.


### Additional CPU checks

The normal Serial R4 ON driver matched all exercised BAR, MHK and
multiple-turbine text. For OLAF the initial fast comparison against
the pin flagged 355 values. The same-driver original nodal object
reproduced all 355, and strict mode matched the pin. The normal OpenMP
R8 OFF driver matched all four decks, including OLAF. All ten Windows
DLL paths in the Serial R8 full builds matched by name and ordinal after
staging the two WaveTank test copies from their respective local builds.
This is eight distinct binaries plus two staged copies.

The unit covers pin lines 272–1302. The host C++ file has 80 lines.
The overlay adds 458 lines including the conditional shim and keeps the
original implementation for OFF. No gate script was used. Manual checks
are listed per phase. Two continuation prompts requested progress and
resumption after interruption. No user-supplied technical correction
was needed. Token counts, USD (API-equivalent), active time and human
minutes are unavailable. No GPU jobs ran.
## Phase 3 regression on 2026-12-15

The new Serial R8 build used the same prepared source, r-test data
and Release settings as the archived 12fa3fc results from the
[ordinary-output unit](../aerodyn-calc-write-output/phase3-results.csv).
GNU 16.2, Fortran OpenMP OFF, one OpenBLAS thread and Kokkos 5.3.0
Serial on the overlay. The nodal source in the prepared baseline
matched the frozen file by SHA-256. CTest registered the same 209
unique names, with no disabled or skipped cases. The original
completed in the prior unit and was reused without rerunning it.
The new overlay suite finished in 910.11 seconds with six workers.

| [Per-test evidence](phase3-results.csv) | Pin passed / failed | ON passed / failed | New failures |
| --- | ---: | ---: | ---: |
| Initial CTest | 185 / 24 | 185 / 24 | 0 |
| Including matching Python dependency retries | 199 / 10 | 199 / 10 | 0 |

Both AeroDyn unit tests, md_VIV and 5MW_MRSemi_DLL_WSt_WavesIrr
passed. The initial failure sets were identical. Fourteen of the 16
targeted Python retries passed. The other two, py_ifw_turbsimff and
py_seastate_1, hit the same ragged-array comparator errors as the pin.
The respective 9015 and 1191 lines after the generation timestamps
matched byte for byte. No failing case was manually promoted to pass.

For 5MW_OC4Jckt_DLL_WTurb_WavesIrr_MGrowth, MHK_RM1_Floating_MR_Linear,
SD_AnsysComp2_Cable and SD_AnsysComp3_PinBeamCable the paired binary
payload, linearization data or SubDyn text matched after excluding the
file description, preamble or generation time. The last four shared
failures were nwtc_library_utest, versioninfo_utest, openfast_io_library
and openfast_driver_stderr. The original CTest exit was 8 on the
new overlay. Local evidence is in build-nodal-full/results.xml,
python-retry-overlay.csv, exports.log and build-nodal-full-ctest.log.

R6 passes relative to the matched baseline. This does not imply an
all-green upstream suite. A8 and R1 still lack CUDA evidence. The
pin exception and synthetic gaps above remain explicit R2 limits.
R7 repeatability evidence covers these driver decks. R8 scaled wake
drift is outside this host-only output change.

## OpenMP R8 performance on 2026-12-15

P2 and P4 compare complete driver wall time at the same step count.
The three executables were the pin, the ON driver relinked with the
original nodal object (control), and ON. Four OpenMP threads used
affinity mask 0xf with one OpenBLAS thread. Each case had one warm-up
triplet and 12 measured triplets, all six orders and their reverse.
Each launch checked the packed output against the pin. The sweep used
BEM_Mod 2, 800 steps, all selected nodes on one blade and 18 nodal
channels. MHK used the same three added nodal channels as the replay.
Other small decks used their original lists.

| Case | Median ON / pin | Paired range, order statistics 3–10 | Median ON / control |
| --- | ---: | ---: | ---: |
| ad_BAR_SineMotion | 1.0043 | 0.9837–1.0341 | 0.9908 |
| ad_BAR_SineMotion_UA4_DBEMT3 | 1.0273 | 1.0088–1.0492 | 1.0078 |
| ad_MHK_RM1_Fixed | 0.9813 | 0.9585–1.0237 | 1.0120 |
| ad_B1n2_OLAF | 0.9296 | 0.8686–1.0127 | 0.9897 |
| ad_MultipleHAWT | 0.9909 | 0.9676–1.0335 | 0.9883 |
| nodes-19 | 0.9997 | 0.9900–1.0263 | 0.9965 |
| nodes-37 | 0.9966 | 0.9862–1.0096 | 1.0041 |
| nodes-73 | 0.9952 | 0.9799–1.0600 | 0.9993 |
| nodes-145 | 0.9985 | 0.9556–1.0226 | 0.9969 |

P2 passes the median speed floor of 0.95 at each size (wall ratio
at most 1.0526). The 73-node interval crosses that limit. P4 passes
the median wall limit of 1.10 in all five small cases. These timings
do not establish an end-to-end speedup.

### P1 time inside the public routine

Disposable instrumented copies used SYSTEM_CLOCK around the evaluator
including transforms, dispatch and stores. After warm-up, six balanced
triplets per case checked payload equality and call counts. Medians
include clock overhead. Ratios are paired before taking the median.

| Case | Calls/run | Pin µs | Control µs | ON µs | ON / pin | ON / control |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| ad_BAR_SineMotion | 71 | 0.724 | 0.680 | 0.726 | 1.0146 | 1.0423 |
| ad_B1n2_OLAF | 61 | 2.934 | 3.436 | 1.748 | 0.5815 | 0.5444 |
| nodes-19 | 801 | 1.605 | 1.474 | 1.282 | 0.8033 | 0.7682 |
| nodes-145 | 801 | 7.051 | 7.341 | 5.194 | 0.7577 | 0.7540 |

The 145-node routine was faster in isolation, but only consumed about
4 ms across 801 ON calls in a driver taking several seconds. The
short BAR routine showed a small increase. P3, P5 and P6 have no
device path in this unit. Local raw evidence is under build-nodal-timing
in timings.csv, summary.csv and stage/stage.csv. The disposable timing
launchers are build-job4-nodal-analysis/perf.py and stage.py.

## Integration on 4a74044, 2026-12-15

Local port 821e74d includes the upstream type views and ad-glue.
The source, tests and pre-sync evidence of the nodal unit were preserved.
The build list includes both the new nodal evaluator and upstream ad_glue.cpp.
A fresh GNU OpenMP R8 Release driver linked with Kokkos 5.3.0. With
four OpenMP threads and one OpenBLAS thread, the four compare_driver.py
decks ran with each combination of OFK_MODE=strict or fast and OFK_ADG
unset or fortran. The latter switch changes the caller only.

All 16 runs matched their same-mode counterpart across the two callers,
including headers, units and ES26.17E3 data. Both strict paths matched
the archived 12fa3fc outputs. Both fast paths matched the prior fast
driver outputs, including the 352 known OLAF differences relative to
the pin. The first was AB1N001Vindx on data row 2. Local evidence is in
build-nodal-sync/smoke.log. The 209-case table, L0b and timings above
refer to the pre-sync build. The full suite was not repeated on 4a74044.

## Post-sync CPU strict regression on f402f20

Local branch `codex/nodal-main` includes upstream `afd8249`. The merge
leaves `src/` unchanged from `c23004f`. Compare the archived Phase 3
`12fa3fc` build with the same r-test revision `dfb039d`, GNU 16.2.0
on Windows, Release R8 and Fortran OpenMP off. The overlay uses Kokkos
5.3.0 OpenMP, `OFK_MODE=strict`, one OpenMP thread, one OpenBLAS thread
and `OMP_PROC_BIND=false`. Run `ctest -j8 -E '^ofk_'` twice on the overlay.
The [case matrix](strict-main-results.csv) retains the raw verdicts
and the verdicts after targeted retries. Counts exclude three overlay-only
tests. No common case was skipped.

| Build | Raw pass | Raw fail | Verified pass | Verified fail |
| --- | ---: | ---: | ---: | ---: |
| Pin, archived | 185 | 24 | 199 | 10 |
| Strict, first | 185 | 24 | 199 | 10 |
| Strict, repeat | 184 | 25 | 199 | 10 |

Both rounds used the pin retry environment for the same 16 Python cases.
Fourteen recovered. In round one, `py_seastate_1` exited 10 in the batch
and 1 in isolation. Its isolated comparison and `py_ifw_turbsimff`
reproduced the pin's comparator errors. Their output text agreed after
timestamp removal. First-round follow-up also matched the pin for the
OC4 jacket channel data, MHK RM1 floating linearization and both SubDyn
cable cases after excluding descriptive headers. `md_VIV` passed.

The repeat had one additional raw failure. `5MW_MRSemi_DLL_WSt_WavesIrr`
hit EOF reading the shared AeroDyn blade file during initialization.
The file's subsequent SHA-256 matched the source. The registered command
with the same executable and an isolated input tree passed. The cause
remains unresolved. R6 has zero additional failures after verification
in either round. The raw repeat still records the transient failure.

For R7, restrict comparison to 113 fresh `.outb` paths from the first
round to exclude pre-existing files. All matched the pin with
`cmp_outb.py`. The repeat produced 104 matching paths directly, eight
from Python retries and one from isolated MRSemi. All 113 matched the
first round at stored channel precision. This check cannot establish
bitwise identity of unquantized working arrays.

### Platform and coverage limits

The unmodified Windows link failed on POSIX setenv and unsetenv in
`ofk_ad_glue_resid_test`. A build-local CMake wrapper includes the overlay
and defers adding a C source to that test executable alone. It implements
setenv via _putenv_s with the overwrite guard and unsetenv via _putenv_s
with an empty value. No library or solver uses this adapter. The isolated
`ad_BAR_SineMotion` check matched 106 channels and 30 x 3 residuals.
The type-view and ad-glue error tests passed under CTest. For the POSIX
regeneration check, a disposable generator copy used the pin's input path
directly. All 36 files matched after newline normalization. This is a
manual equivalent check. DLL export names and ordinals agreed at ten
paths including two staged copies.

Local evidence under `build-nodal-main-omp/` includes `results.xml`,
`repeat.xml`, `isolated.log`, `first-pin.log` and `repeat-verified.log`.
At this point OFF, omp-fast, fomp-strict and CUDA were still open. Check the cluster gate revision before reusing results. Resolve
the Windows test link with the ad-glue owner. Earlier R2 limits remain.

## Remaining CPU system runs on b1bbe7b, 2026-12-16

**Before the test-drive fix**, OFF and omp-fast passed R6 and fomp-strict failed R6.
The [per-case results](cpu-gates.csv) cover the same 209 names with no
skips. The earlier omp-strict runs and standard pin results were reused.
The local source matches f402f20. All runs used the Windows Release R8
toolchain above and r-test dfb039d. CTest used `-j8 --timeout 5400 -E '^ofk_'`
with one OpenMP and one OpenBLAS thread and `OMP_PROC_BIND=false`.
The fomp pin is an additional unmodified 12fa3fc build with Fortran OpenMP
on. The gate script's standard pin has Fortran OpenMP off.

| CSV prefix | Fortran OpenMP | Kokkos | Raw pass / fail | Verified pass / fail | New failures vs standard pin |
| --- | --- | --- | --- | --- | --- |
| pin (archived) | off | off | 185 / 24 | 199 / 10 | — |
| goff (overlay OFF) | off | off | 185 / 24 | 199 / 10 | 0 |
| fast (omp-fast) | off | OpenMP fast | 185 / 24 | 199 / 10 | 0 |
| gpin (fomp pin) | on | off | 185 / 24 | 199 / 10 | 0 |
| gfomp (fomp-strict) | on | OpenMP strict | 184 / 25 | 198 / 11 | 1 |

Each new tree retried only the 16 known Python dependency failures using
the pin's dependency environment. The CSV records retry exits and leaves
unattempted retries blank. OFF WaveTank initially exited 10 due to missing
DLLs. Staging the local WaveTank and MoorDyn static binding DLLs under
`modules/wavetanktesting` as on the pin allowed the isolated retry to pass.
The two OpenMP overlay modes passed both additional CTests for type views
and ad-glue error handling. The earlier generator check still applies.
The fomp build used the same Windows residual-test-only adapter as above.
OLAF cases have no new failures. MRSemi, MHK RM1 Fixed and md_VIV passed
in all three requested configurations.

### fomp-strict failure and controls

Both pins pass `aerodyn_utest`. Both the local overlay and an independent
build of that target from upstream `afd8249` abort with
`Kokkos::OpenMP instances can only be created outside OpenMP regions!`.
The latter build excludes this branch's nodal port. Symbolizing both
backtraces gives the same path from the test-drive OpenMP loop
(pin `unit_tests/test-drive/testdrive.F90:337-338`) through
`Test_BiotSavart_Sgmt` (pin `modules/aerodyn/src/FVW_Tests.f90:234`),
`ui_seg`, `ofk_biotsavart_direct_ui_seg_r8` and `ofk::ensure_initialized`
(overlay `src/modules/kokkos/src/common/ofk_runtime.cpp:48`).
The abort occurs before any nodal output call.

Changing only the test-drive object to omit `-fopenmp` in a separate
diagnostic executable passed with the original OpenMP solver and kernels.
Early Kokkos initialization alone instead hit the nested parallelism
limit. Early initialization together with `OMP_MAX_ACTIVE_LEVELS=2`
passed. These diagnostics do not replace the registered CTest verdict.
The registered retest after the build fix is recorded below.

### Channel comparison

The 113 fresh output paths in each configuration were paired with the
archived pin using `cmp_outb.py`. OFF and fomp-strict each matched all
113 at stored precision. The direct fomp-strict comparison with the
Fortran OpenMP pin also matched 113/113. Fast matched 106/113. The
remaining files are listed below. The metric is maximum absolute
difference divided by the file-wide maximum absolute pin value, including
time. It is neither a per-channel relative bound nor a full-precision
R8 trajectory check.

| Fast case | Files | Max relative difference | Channel at max absolute difference |
| --- | ---: | ---: | --- |
| 5MW_Land_QuadRotor_DLL_WSt_OLAF | 1 | 1.58e-5 | M1N1MKye |
| MHK_RM1_Floating_MR | 1 | 1.07e-6 | M14N4MKye |
| 5MW_MRSemi_DLL_WSt_WavesIrr | 1 | 5.28e-9 | HydroMzi |
| HelicalWake_OLAF (solver and Python) | 2 | 8.32e-15 | RtAeroMzh |
| EllipticalWing_OLAF (solver and Python) | 2 | 2.42e-18 | AB1N039Phi |

QuadRotor and MRSemi disable all-blade node output. For EllipticalWing
the largest absolute difference was 1.42e-14 at 100 s. The system
comparison does not isolate a producer from its output conversion.
The L0 and captured-state tests remain the direct equivalence evidence.

### Team gate status checked on 2026-12-16

The upstream ledger at `7a0232e` lists main1 CPU 2827131, H100 2827132
and comparison 2827133 as submitted with results pending. Upstream main
remained `afd8249`. No completion report was found in the repository,
GitHub issues or push workflows for `4a74044` and `afd8249`. The cluster
result directory and Slurm accounting were unavailable here. Confirm
the tested SHA in the job logs, check both CUDA modes and the comparison
report, then obtain CUDA coverage of this branch. Upstream main lacks
the nodal port. Neither upstream submission nor local CPU results close
CUDA acceptance. The earlier R2 limitations remain.

Local evidence in `build-nodal-gates/` includes per-tree CTest and retry
logs, `pin-first.cmp`, `fast.details`, `fomp-pair.cmp`, `up.log`, `stack.log`,
`serial.log`, `early.log` and `early2.log`.

## GNU fomp-strict targeted retest, 2026-12-16

**Local CPU R6 passes after the test-drive fix.** The original
[campaign matrix](cpu-gates.csv) retains the 198/11 result on 715e591.
Only `aerodyn_utest` differed from the matched pin. Substituting its
one-thread retest gives 199 passes and the same ten failures as the pin.
This combines earlier results with one targeted retest. No full suite
was rerun.

The pin requests serial dispatch at
`modules/aerodyn/tests/aerodyn_utest.F90:24`. The OpenMP loop at
`unit_tests/test-drive/testdrive.F90:337-338` still enters a serialized
region. The overlay appends `-fno-openmp` only to the shared test-drive
runner source when GNU Fortran OpenMP and Kokkos OpenMP are both enabled.
This serializes test-drive dispatch for its consumers. Comparing Ninja
commands confirmed only the preprocessing and compilation of
`testdrive.F90` changed among compile steps. FVW Biot-Savart, the
Kokkos strict kernel and the AeroDyn test driver retain `-fopenmp`.

In the original Release R8 fomp tree, rebuild target `aerodyn_utest` and
run `ctest -R '^aerodyn_utest$' --output-on-failure` with
`OFK_MODE=strict`, `OMP_PROC_BIND=false` and `OPENBLAS_NUM_THREADS=1`.
The registered test passed with `OMP_NUM_THREADS=1` (R6) and 4 (additional
check). Neither run used the early-init diagnostic executable or a
nested-level override. Local evidence is in `build-nodal-gates/fix/`
and `build-nodal-gfomp/fomp-fix{,-t4}.xml`.

The follow-up check found main still at `afd8249` and no published
completion logs for CPU 2827131, H100 2827132 or comparison 2827133.
Slurm and the cluster output directory remain unavailable here. The
team system verdict and branch CUDA validation remain unverified.

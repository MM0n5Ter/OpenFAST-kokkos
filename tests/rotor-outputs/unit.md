# rotor-outputs (aerodyn-step sub-unit S5)

Status: **shim phase (2026-12-12): done.** The five S5 shims are in the AeroDyn overlay (`OFK_RO`), together with S6's; every system gate PASS on the final sources (trees `ov11-fix-*`) after the nacelle-drag allocation fix (audit A-alloc); exceptions stated in "Shim phase". Kernel + L0 phase (2026-12-11/12): done, below. Brief: `notes/agent-briefs/2026-12-12-u5-s5-rotor-outputs-kernel.md`. Analysis: `notes/aerodyn-step-placement.md` §2 (< 0.5% of wall everywhere: this port is for residency, not speed), §9 (#7, #9, #10), §10 (row S5). Worked example of the lane: `tests/mhk-loads/`.

## What it is
The output side of the AeroDyn step (pin `AeroDyn.f90`):
- `AD_CalcOutput` (`:2329-2407`) and `RotCalcOutput` (`:2409-2522`): call sequencing;
- `SetOutputsFromBEMT` (`:4285-4360`), `SetOutputsFromFVW` (`:4365-4509`): blade loads from the BEMT / FVW outputs;
- `ADTwr_CalcOutput` (`:5859-5919`): tower drag; `RotCalcNacelleDrag` (`:8401-8476`): nacelle drag;
- `RotCavtCrit` (`:2617-2669`): cavitation numbers and warnings; `TFin_CalcOutput` (`:5749-5855`): tail fin.

R-tests that reach the ported code (input values grepped): every BEM case (`SetOutputsFromBEMT`; `BEM_Mod` 2 = 3D in `5MW_MRSemi_DLL_WSt_WavesIrr`, `MHK_RM1_Floating_MR`, `MHK_RM1_Floating_MR_Linear`, `5MW_Land_QuadRotor_DLL_WSt_OLAF` (OLAF: unused); BEM_Mod 1 = 2D elsewhere); every OLAF case (`SetOutputsFromFVW`); `TwrAero` on in 31 cases (5MW land/offshore, `MHK_RM1_*`, `ad_MHK_RM1_*`, `MD_Shared`); `NacelleDrag` in `5MW_Land_DLL_WTurb_wNacDrag`, `MHK_RM1_Floating_wNacDrag`; `CavitCheck` in `MHK_RM1_Fixed`, `MHK_RM1_Floating`, `MHK_RM1_Floating_Tank-scaled`, `MHK_RM1_Floating_wNacDrag`, `ad_MHK_RM1_Fixed`, `ad_MHK_RM1_Floating`, `py_ad_MHK_RM1_Fixed`; `TFinAero` in `Tailfin_FreeYaw1DOF_PolarBased`, `SWRT_YFree_VS_EDC01`.

## The cut (proposed before writing code; decision #14: other modules' calls stay Fortran)
| Kernel (C entry, `_r8`/`_r4`) | Pin lines | Writes | Semantics |
|---|---|---|---|
| `ofk_ro_bemt` (one blade per call, both `BEM_Mod` branches) | `:4304-4355` | `m%M, X, Y, Z, Mx, My, Mz(:,k)`; `y%BladeLoad(k)%Force/Moment` | m: overwrite; y: **overwrite** (op SET only) |
| `ofk_ro_fvw` (one wing per call, after the shim's node loop for that blade) | `:4452-4479`, `:4496-4497` | `m%rotors(iR)%X..Mz, M(:,k)`; `BN_Cx, BN_Cy`; `y%rotors(iR)%BladeLoad(k)` (both `MHK` branches) | m: overwrite; y: **overwrite** (op SET only) |
| *stays Fortran*: per node `FVW_AeroOuts`, `AFI_ComputeAirfoilCoefs`, `UA_CalcOutput` (+ the `u_UA` inputs), every `BN_*` they produce, `UA_WriteOutputToFile` | `:4412-4451`, `:4482-4495`, `:4502-4507` | | library calls per node (#14) |
| `ofk_ro_twr` (`TwrAero == TwrAero_noVIV`) | `:5890-5915` | `m%W_Twr, X_Twr, Y_Twr`; `y%TowerLoad%Force/Moment` (moment +0) | **overwrite** (op SET only) |
| `ofk_ro_nacdrag` | `:8426-8472` | `y%NacelleLoad%Force/Moment(:,1)`; `m%NacDragF/M`, `m%NacFi/Mi` | y: **accumulate** (op ADD only); m: overwrite |
| `ofk_ro_cavit` (one blade per call) | node loop `:2642-2663` | `m%SigmaCavit, SigmaCavitCrit(:,j)`; `warn` (CavitWarnSet as integers) | overwrite; stops at the first zero Vrel (return value = node) |
| *stays Fortran*: `RotCavtCrit`'s rotor/blade loops, the `Wake_Mod` source of Vrel/Cpmin, `WrScr` (in node order, after the kernel), the fatal error | `:2631-2640`, `:2651`, `:2657-2660` | | |
| *stays Fortran*: `TFin_CalcOutput` | `:5749-5855` | | one node, an AFI call in the middle, `WrScr`, an error branch: two kernels of ~10 flops each around one library call buy no residency and no speed |
| *stays Fortran*: `AD_CalcOutput`, `RotCalcOutput` | `:2329-2522` | | call sequencing (order contract below) |

**Order contract (audit #9), kept by not touching `RotCalcOutput`/`AD_CalcOutput`:** per rotor `SetInputs` → `BEMT_CalcOutput` → `SetOutputsFromBEMT` (**overwrites** `y%BladeLoad`) → [AA] → `ADTwr_CalcOutput` (**overwrites** `y%TowerLoad`) → `ADGS_CalcOutput` → nacelle load **zeroed** (`:2486-2487`) → `RotCalcBuoyantLoads` (S6: adds into blade/tower, sets hub, adds nacelle) → `RotCalcNacelleDrag` (**adds** into `y%NacelleLoad`, then `NacFi/NacMi = y`) → `RotCalcAddedMassInertiaLoads` (S6: adds) → `TFin_CalcOutput` (sets `y%TFinLoad`); then (all rotors) `SetInputsForFVW` → `FVW_CalcOutput` → `SetOutputsFromFVW` (**overwrites** `y%BladeLoad` with matmul + buoyancy + inertia + added mass, `:4477`) → `RotCavtCrit`. In the FVW case the buoyancy/added-mass loads that `RotCalcOutput` added into `y%BladeLoad` are overwritten and re-added from `m` by `SetOutputsFromFVW`: the port keeps that (`ofk_ro_fvw` reads `m%BladeBuoyLoad`, `BlFI`, `BlFA`, `BlMA`).

**Accumulate vs overwrite is in the interface** (as S6): every entry that writes a `y%*Load` field takes `op` (`OFK_RO_ADD = 1`, `OFK_RO_SET = 2`, in `ofk_rotor_outputs.inc`) and accepts only the pin's (`bemt`, `fvw`, `twr`: SET; `nacdrag`: ADD); any other value returns -2 (fatal in the shim). Every L0 case starts `y` nonzero and `m` at a stale 7.0.

**Why moving the FVW assembly after the node loop is legal:** per node it reads only node-local values (`BN_Cl/Cd/Cm` = `Cl_dyn/Cd_dyn/Cm_dyn`, `BN_phi`, `BN_Vrel`, `chord_LL`, `orientationAnnulus(:,:,j,k)`, the MHK terms) and writes `m%rotors(iR)%X..M(j,k)`, `BN_Cx/Cy(j)`, `y%rotors(iR)%BladeLoad(k)(:,j)`; none of the later library calls of the loop reads those (they read `orientationAnnulus`, `BladeMotion`, `DisturbedInflow`, `u_UA`, UA states), and `Bld2Wings` is injective (one wing per rotor blade, FVW init). No operation or operand changes: class B.

## Contract (frozen, pin `AeroDyn.f90`, all private to module AeroDyn)
```fortran
subroutine RotCavtCrit(u, p, m, errStat, errMsg)                                     ! :2617  (AD_* types)
subroutine SetOutputsFromBEMT( p, u, m, y )                                          ! :4285  (Rot* types)
subroutine SetOutputsFromFVW(t, u, p, OtherState, x, xd, m, y, ErrStat, ErrMsg)      ! :4365  (AD_* types)
SUBROUTINE ADTwr_CalcOutput(p, u, RotInflow, m, y, ErrStat, ErrMsg )                 ! :5859
SUBROUTINE RotCalcNacelleDrag( u, p, m, y, RotInflow, ErrStat, ErrMsg )              ! :8401
```
- Kinds (audit #7): every coefficient, `Position`, `TranslationVel`, `Force`, `Moment`, `InflowVel`, `m` arrays: ReKi; `Orientation`, `orientationAnnulus`, `TranslationDisp`: R8Ki. Reproduced: `matmul(ReKi vector, R8 DCM)` in double from +0 in k order, rounded once (BEMT, FVW, tower); FVW MHK branch `((matmul + BuoyF) + BlFI) + BlFA` in double, rounded once (`:4477-4478`); nacelle `y + matmul(transpose(O), f)` in double, rounded once, `NacDragF = real(matmul)`; tower `xTower/yTower = Orientation(1:2,:,j)` **stored to ReKi** (rounded in SP) and `DOT_PRODUCT`s in ReKi from +0; `TwoNorm` = `sqrt((0 + a*a) + b*b)`; cavitation numerator in double (`Position + TranslationDisp` is R8), denominator `(0.5*airDens)*Vrel**2` in ReKi, quotient rounded once; nacelle `yawAngle`/`tiltAngle` = `atan2` of R8 entries stored to ReKi.
- **libgfortran (audit M1 of S6, checked per routine with `objdump -dr` of the oracle object):** gfortran calls `_gfortran_matmul_r8` for every `matmul` here: 4 in `SetOutputsFromBEMT`, 4 in `SetOutputsFromFVW`, 1 in `ADTwr_CalcOutput` (vector × matrix section), 4 in `RotCalcNacelleDrag` (`matmul(transpose(O), v)`). The vector×matrix calls are **not fused** on either CPU (plain chain from +0, bitwise on Intel and AMD, see gates); the transposed calls **are fused on Intel** (FMA), as S6 found: `ofk_ro_nacdrag` takes `libFma` and the shim probes the process's libgfortran per call (`ro_matmul_t_fma`, S6's probe). `sin`/`cos` of one argument become one `sincos` call in the oracle (gcc) and in the port (same libm results).
- NWTC helpers reproduced: `MPi2Pi_R4/_R8` (`NWTC_Num.f90:4451-4496`) with gfortran's real `MODULO` as the pin's `libnwtclibs.a` disassembles it (`r = fmod(a,p)`; `r == 0` → `copysign(0,p)`; else `r += p` if `(a<0) /= (p<0)`; then `- TwoPi` if `> Pi`), with **NWTC's run-time `Pi_R8/TwoPi_R8` (DP) or `Pi_R4/TwoPi_R4` (SP) passed from the shim**; `EqualRealNos4/8` (`Tol = 100*EPSILON/2`, exact); `Cross_ProductR4/R8`; `SIGN(a,b)` = `copysign` (gfortran); `-1 * x` folded to `-x` by both compilers.
- Pin facts kept: `forceAirfoil(3)`, `momentAirfoil(1:2)`, `force(3)`, `moment(1:2)`, `tmp(3)` are 0 and still enter the `matmul` (0·Inf = NaN); `SetOutputsFromFVW` passes `ErrStat, ErrMsg` **directly** to `AFI_ComputeAirfoilCoefs` (overwrites the accumulated status, `:4423`): kept, it is Fortran in the shim; `m%M` is `momentAirfoil(3)` in BEMT and `moment(3)` in FVW; `ADTwr_CalcOutput` does nothing for `TwrAero == 2` (VIV); `RotCavtCrit` returns at the first zero Vrel (fatal is always ≥ `AbortErrLev`) with the earlier nodes written and their warnings printed.
- Unreachable in the pin, kept out of the port: `Wake_Mod` other than 0/1/3 in `RotCavtCrit` (Vreltemp uninitialised): the overlay keeps the pin's body for it.

## C API (`src/modules/kokkos/src/rotor-outputs/rotor_outputs.hpp`)
Arrays are the registry/mesh fields themselves (column-major, `(3,n)`, `(3,3,n)`, columns `(:,k)` of `(NumBlNds, NumBlades)` arrays), passed without a copy (explicit-shape dummies). Return: 0; `> 0` (cavitation) = 1-based node with zero Vrel; -2 = invalid size or `op`; -1 = internal error (exception caught). `SetOutputsFromBEMT` has no `ErrStat`: its shim returns `.false.` on an error and the overlay then runs the pin's body (which overwrites every output).

## Placement (decision #16) and dispatch
Host, serial, no Kokkos and no handle on the default path (≤ 300 blade nodes, ≤ 50 tower nodes per call; < 0.5% of wall, placement note §2). A `parallel_for` path on `Kokkos::DefaultExecutionSpace` exists for the three elementwise kernels (`bemt`, `fvw`, `twr`) behind `OFK_RO_NMIN=<nodes>` (off by default) as the CUDA L0's correctness path; `nacdrag` (one node) and `cavit` (first-failure semantics, warnings) are host only. Switches: `OFK_RO=fortran` (shim off), `OFK_RO_MODE=strict|fast` (else `OFK_MODE`), `OFK_RO_NMIN`.

## Files
| Path | Role |
|---|---|
| `src/modules/kokkos/src/rotor-outputs/rotor_outputs.hpp` | C API and its contract (`OFK_RO_ADD/SET`) |
| `…/rotor_outputs_common.hpp` | `BemtArgs`/`FvwArgs`/`TwrArgs` call views, declarations per mode namespace |
| `…/rotor_outputs_body.hpp` | the one body: node functions, device functors, `nacdrag`, `cavit`, `mpi2pi`, `equal_real`, `vec_mat`, `tvec_mat` |
| `…/rotor_outputs_strict.cpp`, `…_fast.cpp` | the two mode TUs (namespaces `ofk_ro::strict`, `ofk_ro::fast`) |
| `…/rotor_outputs.cpp` | C entry points, argument checks, mode selection, serial path, device path (staging scratch, finalize hook) |
| `…/ofk_rotor_outputs.inc` | Fortran `bind(C)` interface block + `OFK_RO_ADD/SET`, `#include`d by the shim |
| `src/modules/kokkos/ofk_kernels.cmake` | the unit's appended block: 3 sources, both TUs FMA-free (`-ffp-contract=off`) |
| `tests/rotor-outputs/extract_oracle.py` | oracle: the pin's five routines verbatim by line range (first/last lines asserted), renamed `*_ref` outside strings and comments |
| `tests/rotor-outputs/ro_types.f90` | reduced registry types (pin names, kinds, ranks; meshes reduced to their fields) + `ro_standins` (FVW_AeroOuts, AFI, UA stand-ins with warnings) |
| `tests/rotor-outputs/ro_shim_l0.f90` | the PORT side: the five shim routines designed for the overlay + `ro_matmul_t_fma` |
| `tests/rotor-outputs/l0_ro.f90`, `wrscr_capture.c` | L0 driver (fixed and random cases; timing with `OFK_L0_PERF=1`); WrScr capture (`-Wl,--wrap=__nwtc_io_MOD_wrscr`) |
| `tests/rotor-outputs/mutate.py`, `mut.sbatch`, `r7.sh`, `timing.sbatch`, `gpu_mig.sbatch`, `CMakeLists.txt` | mutations, R7, timing job, CUDA job, test tree |
| `tests/rotor-outputs/matmul_diag.f90` | which summation the CPU's libgfortran uses for `matmul(transpose(A), x)` and `matmul(v, A)` (job 2723115 on the AMD host; `u12-jobs/diag/`) |

Build trees (`opt/build/`, standalone test trees, none is an OpenFAST build): `u12-ro-omp` (DP), `u12-ro-omp-sp` (SP, pin `openfast-pin-sp` NWTC library), `u12-ro-cuda-a100`: **safe**. `u12-ro-mut`, `u12-ro-mut-sp`, copy `u12-ro-mut-root`: **unsafe** (mutants; restored after each mutation). Logs and job binaries: `opt/build/u12-jobs/`.

## Audit list → L0 cases (all pass, DP and SP, Intel and AMD; `l0_ro.f90`, `fixed_cases`)
| # | Trap | L0 case(s) |
|---|---|---|
| 7 | mixed kinds: R8 sums rounded to ReKi once; ReKi copies of R8 rows | every case on the SP tree; `l0_ro_mixed_kind` (FVW, MHK, UA), `_mixed_kind_bemt` (DCMs scaled by 1 ± 1e-7, Vrel × 1234.567, Position + 1234.567, fractional TranslationDisp, BlFI × 1e4); `l0_ro_matmul_order` (products 1, -1, 2^-60: the k order decides 2^-60 vs 0); `l0_ro_fvw_mhk_cancel` (buoyancy +2^30, inertia -2^30: the double sum order decides) |
| 9 | accumulate vs overwrite, one per target | every case starts `y` nonzero and `m` at 7.0; `l0_ro_order` (MHK, BEMT 2D: blade SET over stale loads, nacelle ADD onto nonzero loads, FVW MHK re-add from `m`); op checked in the kernels (-2) |
| 10 | branches | `BEM_Mod`: `l0_ro_bemt_2d_5mw`, `_bemt_other_5mw`, `_bemt_2d_rm1`; `Wake_Mod` 0/1/3 in `RotCavtCrit`: `_cavit_wake0`, `_cavit_bemt`, `_cavit_fvw`; `TwrAero` 0/1/2: `_twr_none`, every random case, `_twr_viv`; MHK 0/1/2 in FVW: `_fvw_mhk0`, `_fvw_mhk1`, `_fvw_mhk2_ua`; `UA_Flag`: `_fvw_ua`; `CavitCheck` per rotor: `_cavit_off_rotor1`; nacelle drag on (every case; off = `RotCalcOutput`'s branch, not ported) |
| – | cavitation: fatal and partial outputs, EqualRealNos boundary, warnings | `_cavit_vrel0_mid` (rotor 2, blade 2, node 5 = -0: earlier nodes written, their warnings printed, return), `_cavit_vrel0_fvw`, `_cavit_tol_in` (`|Vrel| = Tol`: fatal), `_cavit_tol_neg`, `_cavit_tol_out` (next float above Tol: no error), `_cavit_equal` (`SigmaCavitCrit == SigmaCavit` exactly: no warning), `_cavit_all_warn`; WrScr text and order compared (hash + length) |
| – | FVW library-call sequencing | `_fvw_errors` (AFI warning **overwrites** ErrStat, UA and FVW_AeroOuts warnings through SetErrStat, in different nodes) |
| – | tower edges | `_twr_zero_wind` (V_rel = 0: W = 0, q = 0; a node with xTower = yTower = 0; a node with an all-negative row: DOT_PRODUCT's +0 start; Cd = 0, Diam = -0), `_twr_one_node` |
| – | nacelle angles (MPi2Pi, SIGN) | `_nac_angles` (yaw = π, tilt from +0), `_nac_neg_angles` (O(1,2) = O(1,3) = -0, wind y = -0), `_nac_zero_wind` (forceMag = 0), `_nac_wrap` (totalAngle near ±π) |
| – | non-finite, signed zeros | `_nonfinite` (FVW + MHK), `_nonfinite_bemt` (Inf AOA/Vrel, NaN cl/Cmz/Cpmin, Inf/NaN DCM entries, NaN tower inflow, Inf nacelle wind); `_signed_zero`, `_signed_zero_fvw` (±0/±1 DCMs, -0 coefficients and loads, phi = -0) |
| – | sizes | `_empty` (no blades, no tower: ad_Sphere_OLAF-like), `_empty_bemt`, `_two_rotors_fvw`, `_twr_one_node` |
| M1 | libgfortran `matmul(transpose(O), v)` by CPU | every nacelle call (Intel: probe 1, AMD: probe 2); mutations 27, 50, 53-55 |

Random cases (`OFK_L0_SEED`, `OFK_L0_CASES`, default 300): 1/4 at 5MW sizes (3 × 19, 11 tower nodes), 1/4 AWT27 (2 × 12, 9), 1/4 MHK_RM1 (2 × 32, 13, MHK 1, water density: cavitation warnings in ~80 of 300), 1/4 random (1-2 rotors, 1-4 blades, 1-40 nodes, 0-20 tower nodes, MHK 0/1/2); `Wake_Mod` 1 or 3 (8% 0), `BEM_Mod` 1/2, `TwrAero` 0/1/2, UA on/off, AFI warnings, `CavitCheck` 70%. Each case: every routine on copies of one state: the pin twice (**ref vs ref: 0 differences in every run**), then 4 port variants (strict/fast × serial/device path), every output field of every rotor and wing compared (339 cases per run: 39 fixed + 300 random).

## Classes (declared and measured)
| Output | strict | fast | CUDA device path (`bemt`, `fvw`, `twr`; off by default) |
|---|---|---|---|
| every output, ErrStat, ErrMsg, WrScr text | **B** vs the pin, DP and SP, Intel and AMD: 0 differing values | **B**: arithmetic-identical (FMA-free TUs; the fused forms are explicit `fma`) | ≤ 1e-12 declared relative to each array's max \|value\|; **measured worst 7.968e-16** (job 2723170, incl. the non-finite cases); deterministic (two runs, same md5) |

- **NaN sign/payload is not part of claim 1** (S6 Q2 rule): in the non-finite cases pin and port give NaN in the same positions; 10 NaN values carry other sign/payload bits on the OpenMP trees (counted by L0, `NaN-vs-NaN with other bits`); every non-NaN value is bitwise.
- **Audit M1 extended (new, found by the CUDA job's AMD host):** the first AMD run (job 2723059) failed the nacelle drag on 241/268 cases (host variants, `matmul_t_fma 0`), everything else bitwise. `matmul_diag.f90` (job 2723115, 200 000 random products) showed libgfortran's `matmul(transpose(O), v)` on the EPYC 7443 is neither plain nor a fused chain but `fma(O(3,i), v(3), O(1,i)v(1) + O(2,i)v(2))` (all 200 000 match; Intel: the fused chain, all 200 000); `matmul(v, O)` is plain on both. S6's probe cannot see this (its inexact product is in k = 2; S6's own operands always have a zero there or in k = 3, so S6 is unaffected); `ro_matmul_t_fma` adds a second probe (inexact product in k = 3) and returns 0/1/2; `tvec_mat_d` has the three forms. After the fix: AMD host variants bitwise, DP and SP (job 2723170, probe 2).

## Gates of this phase
| Gate | Result | Evidence |
|---|---|---|
| Ref vs ref | **PASS**: 0 in every run | all L0 runs |
| L0 claim 1, DP, Intel (strict = pin bitwise: every output incl. ErrStat/ErrMsg/WrScr, untouched outputs, NaN positions) | **PASS**: 339 cases × 5 routines × 4 variants, 0 differing values; seeds 1, 3, 7 (500), 5 (R7), 11 | `u12-ro-omp` ctest 5/5 on the final sources (`u12-jobs/ctest-u12-ro-omp.final.log`); job 2722849 (med, seed 11, 337 cases) |
| L0 claim 1, SP, Intel | **PASS**: 339 cases, 0 differing values; ctest 5/5 | `u12-ro-omp-sp` ctest 5/5 (`u12-jobs/ctest-u12-ro-omp-sp.final.log`) |
| L0 claim 1 on the AMD EPYC 7443 host, DP and SP | **PASS** after the M1 fix: DP host variants of the CUDA build seeds 1 and 7 (339 cases), SP OpenMP tree seeds 1 and 7 (339 cases), probe 2 | job 2723170 (`u12-jobs/cuda-2723170/`; binaries from before the last test-data change of `l0_ro_fvw_mhk_cancel`, kernels final); first run job 2723059: FAIL in the nacelle drag only (M1, fixed) |
| fast vs strict (claim 3) | **B**, arithmetic-identical: 0 differing values | as above |
| R7 at L0 | **PASS**: port dumps (all 4 variants, seed 5, 150 cases) bitwise across OMP_NUM_THREADS 1/4/8 and two processes: DP md5 `e9b651aad837…` (55 798 144 bytes), SP `3a7e6f37c261…` (27 987 824 bytes) | ctest `l0_ro_r7` (`*.final.log`; dumps in `u12-ro-omp*/r7/`) |
| Serial path | **PASS**: serial variants never reach the device path (`ofk_ro_stats` unchanged, counted by L0: 0); banner: Kokkos not started by rotor-outputs | every L0 run |
| A3 | **PASS**: new C symbols `ofk_ro_*` only (13); everything else in namespace `ofk_ro` or Kokkos/std instantiations | `nm` of the 3 objects in `u12-ro-omp/ofk_kernels` |
| A8 | **PASS**: builds against Kokkos 5.3.0 `-omp` and `-cuda-a100`; 0 compiler warnings | `u12-jobs/build-omp.log`, `rebuild3-*.log`, `build-cuda-a100.2.log` |
| CUDA L0 ≤ 1e-12 | **PASS**, also on the non-finite cases: worst 7.968e-16 (seed 1), 5.371e-16 (seed 7); determinism md5 `2183c9b7…` both runs (A100 MIG 3g.40gb) | job 2723170 |
| Mutations | **PASS with stated exceptions**: 57 mutations × DP/SP trees, 89 of 114 runs caught in job 2723171, plus mutation 11 SP caught in job 2723271 after `l0_ro_fvw_mhk_cancel` got a zero last term: 90 of 114; every remaining miss is argued equivalent (ReKi = R8Ki in DP; exact IEEE identities; Intel-equivalent probe modes) or an SP-only rounding miss (27, 50: Q6) | jobs 2722848 (first list), 2723171 (final kernels, 57 mutations), 2723271 (mutation 11 after the case fix) |
| Timing vs the pin | **PASS**: not slower anywhere (table) | job 2722849 |

### Mutations (`mutate.py`, copy `u12-ro-mut-root`, 100 random + all fixed cases, DP and SP trees, job 2723171)
| # | Mutation | DP | SP | Note |
|---|---|---|---|---|
| 0, 2 | `matmul(v,O)` from the first product; k order 2,1,0 | caught | caught | 2 in SP: by `l0_ro_matmul_order` (missed in job 2722848 before it) |
| 1 | `matmul(v,O)` product in ReKi | equivalent (ReKi = R8Ki) | caught | |
| 3 | `Cya = Cd*cos - Cl*sin` | missed | missed | **equivalent**: `(-a) + b == b - a` in IEEE (also for signed zeros) |
| 4-7, 9 | BEMT: `q` regrouped, `c**2` regrouped, force(2) sign, `BEM_Mod` inverted, `m%M` source | caught | caught | |
| 8 | `forceAirfoil(3) = -0` | missed | missed | **equivalent**: the third term is added to a sum started at +0 (gfortran) and `+0 + ±0 = +0`, `x + ±0 = x`; 0·Inf = NaN either sign |
| 10, 13-15 | FVW: Cy sign, MHK branch inverted, `Mx`, `BN_Cx` | caught | caught | |
| 11 | FVW MHK sum regrouped `(bF + FI)` first | caught | caught | `l0_ro_fvw_mhk_cancel` (job 2723271; missed in 2723171 while the case's last term FA was ±500 and absorbed the difference in float) |
| 12 | FVW MHK matmul rounded to ReKi before the sum | equivalent (DP) | caught | |
| 16 | tower DOT_PRODUCT with the R8 rows (SP: xTower not rounded) | equivalent (DP) | caught | |
| 17 | tower DOT_PRODUCT from the first product | caught | caught | `l0_ro_twr_zero_wind` node 6 (missed in job 2722848 before it) |
| 18-20 | tower `q` regrouped, moment(2) not zeroed, xTower from the column | caught | caught | |
| 21 | MPi2Pi: MODULO's zero result keeps its sign | missed | missed | **equivalent on these nodes**: a ±0 angle changes only the sign of a zero force component (SIGN with sin(±0)); zero components enter only `matmul` sums started at +0 (plain, fused) and the cross product, whose results are absorbed the same way. On the AMD mode 2 a sum of two -0 lanes is avoided by the +0 lane start, so also equivalent there (argued, not run) |
| 22-25, 29-31 | MPi2Pi shift, SIGN source, tilt sign, forceMag regrouped, cross product, yaw source, NacFi source | caught | caught | |
| 26 | nacelle `y + matmul` in ReKi | equivalent (DP) | caught | |
| 27 | transposed matmul never fused | caught | **missed** | SP: fused vs plain double sums rarely survive the rounding to float (S6 Q4); Q6 |
| 28 | transposed matmul always fused | missed | missed | **equivalent on Intel** (probe 1); on AMD it differs (job 2723059 shows the plain/other forms fail there) |
| 32, 35-38 | EqualRealNos `<`, warning on `<=` (`l0_ro_cavit_equal`), failing node skipped, `SigmaCavit = Cpmin`, abs dropped | caught | caught | |
| 33, 34 | cavitation numerator in ReKi; denominator in double | equivalent (DP) | caught | |
| 39, 40 | device staging (bemt O ← oA, fvw bF ← bM) | caught | caught | |
| 41-47, 51, 52, 56 | shim: WrScr for old warnings; no warnings before a failure; FVW Cpmin source; `c` order; BEM_Mod test; `BN_Cl` static; MHK 2 as none; VIV computed; AFI status through SetErrStat; nacelle op SET | caught | caught | |
| 48 | shim: Pi/TwoPi swapped in the DP branch | caught | equivalent (not compiled in SP) | |
| 49 | shim: SP branch with `real(Pi_R8/TwoPi_R8, 4)` | not compiled in DP | missed | **equivalent**: NWTC's `Pi_R4 = acos(-1._SiKi)` is the float nearest to π, as is `real(Pi_R8, 4)`; same for 2π |
| 50 | shim: probe forced 0 | caught | **missed** | as 27 |
| 53, 55 | AMD mode 2 computed as plain / probe 2 never reported | missed | missed | **equivalent on Intel** (mode 1 there); on AMD this is exactly the code of job 2723059, which failed the nacelle drag in 241/268 cases (seed 1/7) |
| 54 | AMD mode 2 lanes without the +0 start | missed | missed | **equivalent on Intel**; on AMD it changes only the sign of an all-zero lane sum (argued; not run on AMD) |

## Timing: `med`, Xeon 8480+ (job 2722849, `Cpus_allowed_list 77-84`), µs per call, best of 5 × 2 000 calls, run 2 (run 1 within 4%)
"pin" = the oracle (pin routines, pin flags); "strict"/"fast" = shim + kernels, serial host path (default). Per call = all blades/rotor (BEMT), the tower, the nacelle, all wings (FVW, **including the stand-in library calls**, which both sides make), all blades (cavitation, BEMT source). Binary from before the M1 fix (the Intel nacelle path, mode 1, is the same code).

| case | BEMT pin | strict | fast | tower pin | strict | fast | nacelle pin | strict | fast | FVW pin | strict | fast | cavit. pin | strict | fast |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 5MW (3 × 19, 11 twr) | 2.871 | 0.640 | 0.643 | 0.276 | 0.144 | 0.141 | 0.285 | 0.208 | 0.197 | 14.730 | 12.684 | 12.660 | 0.564 | 0.354 | 0.317 |
| AWT27 (2 × 12, 9 twr) | 1.208 | 0.291 | 0.294 | 0.246 | 0.132 | 0.128 | 0.284 | 0.211 | 0.197 | 6.297 | 5.394 | 5.319 | 0.273 | 0.180 | 0.185 |
| RM1 (2 × 32, 13 twr, MHK) | 3.202 | 0.677 | 0.686 | 0.326 | 0.154 | 0.154 | 0.283 | 0.208 | 0.194 | 17.396 | 14.287 | 14.243 | 0.709 | 0.412 | 0.358 |
| 3 × 100, 50 twr | 15.372 | 3.099 | 3.128 | 1.038 | 0.371 | 0.361 | 0.283 | 0.211 | 0.196 | 77.921 | 67.050 | 67.022 | 2.735 | 1.486 | 1.419 |

- BEMT 4.5-5× faster: the pin pays 4 libgfortran `matmul` calls per node, the port inline chains. FVW 1.16×: the stand-in AFI/UA/FVW_AeroOuts calls dominate both sides (real ones are heavier still). L1 fails (≤ 300 nodes per call): no device case; the device path is a correctness path only.

## Shim design (next phase; text only, nothing in `AeroDyn.f90` is changed in this phase)
`tests/rotor-outputs/ro_shim_l0.f90` holds the exact bodies. In the overlay `src/modules/aerodyn/src/AeroDyn.f90` (lines `:2617-2669`, `:4285-4509`, `:5859-5919`, `:8401-8476` are S5's alone; `AD_CalcOutput`/`RotCalcOutput` are not edited):
1. **Specification part**: after the other units' blocks, `#ifdef OPENFAST_KOKKOS` / `#include "rotor-outputs/ofk_rotor_outputs.inc"` and one `#define` per entry (`OFK_RO_BEMT/FVW/TWR/NACDRAG/CAVIT` → `_r8`/`_r4` by `OPENFAST_DOUBLE_PRECISION`). The `iso_c_binding` `use` is S2's.
2. **At the top of each pin routine's executable part**, behind `#ifdef OPENFAST_KOKKOS` and `if (ofk_ro_enabled() /= 0)`:
   - `RotCavtCrit`: `if (p%Wake_Mod == WakeMod_none .or. p%Wake_Mod == WakeMod_BEMT .or. p%Wake_Mod == WakeMod_FVW) then; call RotCavtCrit_ofk(u, p, m, errStat, errMsg); return; end if` (other values: the pin's body);
   - `SetOutputsFromBEMT` (no ErrStat): `if (SetOutputsFromBEMT_ofk(p, u, m, y)) return` (on an internal error the pin's body runs and overwrites every output);
   - `SetOutputsFromFVW`, `ADTwr_CalcOutput`, `RotCalcNacelleDrag`: `call <routine>_ofk(<same arguments>); return`.
3. **New private routines** after `RotCalcNacelleDrag` (or next to S6's): the five `_ofk` routines and `ro_matmul_t_fma`, verbatim from `ro_shim_l0.f90` (inserted by script from the file's text, as S3/S6). `ro_matmul_t_fma` supersedes S6's `matmul_t_fma` (same first probe; S6 may call it: it returns 1 exactly when S6's returns 1). They pass registry columns and mesh fields directly (no copies); the only locals are `c(5)`, the integer warn copies of `CavitWarnSet(:,j)` and a 3×1 placeholder.
4. **Order contract** (above) untouched: `RotCalcOutput:2462, 2476, 2497, 2509`, `AD_CalcOutput:2384, 2389` stay.
5. **No handle, no lifetime hook.** Switches: `OFK_RO=fortran`, `OFK_RO_MODE=strict|fast` (else `OFK_MODE`), `OFK_RO_NMIN` (device path, off).
6. **Gates for the shim phase**: A1 (`_MOD_` list unchanged: the routines are private), A2, A5 (OFF and SP builds), R6 on the r-tests above (BEM 2D/3D, OLAF, TwrAero, NacelleDrag, CavitCheck: `MHK_RM1_*`, `ad_MHK_RM1_*`, `py_ad_MHK_RM1_Fixed`, `5MW_Land_DLL_WTurb_wNacDrag`), R7, P2 (Intel `med` and the AMD cuda-a100 host: the probe differs there), the cavitation screen messages compared on `MHK_RM1_Fixed` (stdout), and the L0 again.

## Shim phase (2026-12-12; S6 then S5, one phase; brief `notes/agent-briefs/2026-12-12-u5-s6-s5-shims.md`)
**Orchestrator decisions (recorded as such; they still need the user's confirmation):** shims as designed, bodies verbatim from `mhk_shim_l0.f90` / `ro_shim_l0.f90`; `OFK_MHK=fortran` / `OFK_RO=fortran` run the pin's bodies in the same binary; host, serial, no Kokkos start, no handle, device paths off; S6 switches to S5's three-mode probe before its shim; NaN sign/payload bits outside claim 1 (positions must match); CUDA paths claim finite inputs only; the fatal return for `NumBlNds < 2` is accepted; `TFin_CalcOutput`, `AD_CalcOutput`, `RotCalcOutput` stay Fortran; not in this phase: bemt-inputs K3/K4, the `AD_CalcOutput` wake slice.

**Shared probe.** `src/modules/kokkos/src/common/ofk_matmul_t_fma.inc` (Fortran text, function `ofk_matmul_t_fma`: 0 plain, 1 fused chain, 2 AMD `fma(a3,x3,a1x1+a2x2)`; S5's two probes) is `#include`d by both L0 shims and once by the overlay; `matmul_t_fma` / `ro_matmul_t_fma` are gone. S6's kernel `tvec_mat` got mode 2 and `ofk_mhk_am_*` reject `libFma` outside 0..2 (-2). **Every S6 transposed product has a literal 0 term** (`BlFItmp(3)`, `BlFAtmp(3)`, `BlMAtmp(1:2)`, `TwrFItmp(3)`, `TwrFAtmp(3)`, pin `:3134-3153`, `:3175-3188`), so mode 2 gives mode 0's bits for every input: the brief's "S6 case whose operands have no zero term" cannot be built from the pin's inputs (mutations 49, 50 below are the evidence, Intel and AMD).

**Overlay change** (`src/modules/aerodyn/src/AeroDyn.f90`, +493 lines, 0 removed; `OFK_ADW/WW/TWR/GS/BI` blocks untouched): the two interface includes + `OFK_MHK_*`/`OFK_RO_*` macros after S4's block; at the top of `RotCalcBuoyantLoads`, `RotCalcAddedMassInertiaLoads`, `RotCavtCrit` (Wake_Mod none/BEMT/FVW only), `SetOutputsFromBEMT` (`.false.` → pin body), `SetOutputsFromFVW`, `ADTwr_CalcOutput`, `RotCalcNacelleDrag` the `if (ofk_mhk_enabled()/ofk_ro_enabled() /= 0)` switch; the S6 `_ofk` routines after `RotCalcAddedMassInertiaLoads`, the S5 `_ofk` routines and the probe include after `RotCalcNacelleDrag`, verbatim from the L0 shim files (checked by script: both bodies are substrings of the overlay). Call sites (`RotCalcOutput`, `AD_CalcOutput`) not edited. No CMake change (both units' blocks were already in `ofk_kernels.cmake`).

### Audit A-alloc (new, shim phase): allocatable/pointer arguments of the `_ofk` routines (both units)
Found at R6 by the orchestrator (S5): `m%NacDragF/NacDragM/NacFi/NacMi` are `ReKi {:}` allocatables (`AeroDyn_Registry.txt:551-554`) that the pin never allocates: its whole-array assignments `AeroDyn.f90:8469-8472` allocate them on assignment. `RotCalcNacelleDrag_ofk` passed them unallocated to the kernel: SIGSEGV in `5MW_Land_DLL_WTurb_wNacDrag` and `MHK_RM1_Floating_wNacDrag` (job 2735295). The L0 did not see it: its driver allocated them (`tests/rotor-outputs/ro_types.f90:127`, `l0_ro.f90:248`). Fix: the shim reproduces assignment semantics (`alloc3`: allocate to 3 if unallocated, reallocate if the size is not 3) before the call; L0 cases `l0_ro_nac_unalloc`, `l0_ro_nac_badsize`; L0 mutations 57 (no allocation: crash, caught DP/SP) and 58 (no reallocation: caught DP/SP by `_badsize`), job 2735613. Every other argument checked by reading the pin (pin `AeroDyn.f90` lines):
| Argument(s) | Pin use | Shim | Verdict |
|---|---|---|---|
| S6 `m%HubFB/HubMB` (`:2980-2981`, `:3021-3022`), `m%NacFB/NacMB` (`:3033-3034`, `:3069-3070`), `m%NacFi/NacMi` (`:3079-3080`); all `{:}` (Registry `:547-554`) | whole-array assignment (allocate on assignment) | kept as Fortran whole-array assignments in `RotCalcBuoyantLoads_ofk`, never passed to a kernel | safe (same semantics) |
| S6 `m%BlFI/BlFA/BlMA(:,:,k)` (`:3138`, `:3152-3153`), `m%TwrFI/TwrFA(:,j)` (`:3178`, `:3188`) | element/section assignment: must be allocated (init, MHK only) | passed only from the added-mass routine, which the pin calls only when `MHK /= MHK_None` | safe |
| S6 mesh fields `BladeBuoyLoadPoint/TwrBuoyLoadPoint/BladeMotion/TowerMotion/HubMotion/NacelleMotion`, `y%*Load` | created in `AD_Init` (MHK) | tower only under `p%NumTwrNds > 0` (as the pin) | safe |
| S5 `m%X/Y/Z/Mx/My/Mz/M(:,k)` (`:4334-4339`), `m%BEMT_y%*` | element assignment / read | passed per blade, `NumBlNds >= 1` | safe |
| S5 `m%FVW%W(iW)%BN_*`, `BN_Cx/Cy` (`:4496`), `m%rotors(iR)%X..M` | element assignment | MHK-only arrays (`BladeBuoyLoad`, `BlFI/BlFA/BlMA`) passed only when `MHK /= MHK_None`, else the 3x1 placeholder `z3` (not read by the kernel) | safe |
| S5 `m%W_Twr/X_Twr/Y_Twr` (`:5899-5915`), `RotInflow%Tower%InflowVel` | element assignment / read, `TwrAero_noVIV` only | kernel called only for `TwrAero == TwrAero_noVIV .and. NumTwrNds > 0` | safe |
| S5 `m%SigmaCavit/SigmaCavitCrit/CavitWarnSet(:,j)` (`:2642-2663`) | element assignment, `CavitCheck` rotors | same branch; integer copies are shim locals | safe |
| S5 `RotInflow%InflowOnNacelle(:,1)` (`:8426`) | read | fixed size `{3}{1}` (Registry `:334`) | safe |
| S5 `m%NacDragF/NacDragM/NacFi/NacMi` (`:8469-8472`) | **allocate on assignment** | **was passed unallocated: fixed (above)** | fixed |

### Gates (shim phase, both units in one system run; final sources = trees `ov11-fix-*`)
| Gate | Result | Evidence |
|---|---|---|
| Build | **PASS** ov11-fix-omp/fomp/off/sp/cuda-a100, 0 warnings in our sources | `u11-jobs/build_chain_fix.out` |
| Unit L0 after the probe switch (DP, SP, Intel) | **PASS** ctest 5/5 on u11-mhk-omp(-sp), u12-ro-omp(-sp) | `u11-jobs/ctest-u11-mhk-omp*.resume.log`, `u12-jobs/ctest-u12-ro-omp*.alloc.log` |
| Unit L0 on the AMD EPYC 7443 host (probe 2) | **PASS**: S6 DP host variants bitwise (343 cases, seeds 1, 7), S6 SP 343 cases; S5 DP 340 + SP, device worst 7.968e-16, md5 equal; S6 CUDA finite inputs worst 2.446e-14 / 2.808e-14, `l0_mhk_nonfinite` device 12 values (known Q3) | job 2723933; re-run after the S5 allocation fix, same results (S5 342 cases incl. the new ones, worst 7.968e-16 / 5.080e-16, md5 equal; SP seeds 1, 7 PASS): job 2737189 (`u11-jobs/ofk-rotor-outputs-amdl0.2737189.log`) |
| Sibling harnesses | **PASS** tower, gs, bemt L0 5/5 each (fresh trees `u11-sib-*`); `sys_twr.sh` 14/14, `sys_gs.sh` 7/7, `sys_bi.sh` 11/11, `l0_adw.sh` 19/19, `l0_ww.sh` 11/11 | job 2735688 |
| R6 (63 tests) | **PASS**: 61/63 in all ten runs (default, `OFK_MHK=fortran`, `OFK_RO=fortran`, both, × strict/fast; all pin paths strict; default strict 8 threads), same set; failures are the pin's own (`5MW_Land_BD_Linear`, `MHK_RM1_Floating_MR_Linear`). Before the fix: the two `wNacDrag` r-tests crashed with `OFK_RO` on (job 2735295, audit A-alloc) | job 2735688 |
| Class B/A system (R6 outputs, 561 files per run) | **PASS**: default vs `OFK_MHK=fortran`, vs `OFK_RO=fortran`, vs both, vs all pin paths, strict and fast, and strict 1 vs 8 threads: **2 files differ in every pair** (the two `.ModeShapeVTK.chkp`, known volatile); every other file bitwise | job 2735688 (`u11-sys-2735688/cmp.*.log`) |
| `sys_mhk_ro.sh` (12 cases × 4 paths: admhk, admhkflt, mhkpolar, mhkcav0, mhkseabed, mhkcavwarn, mhkfix, mhkflt, nacdrag, tailfin, quad, kite) | **PASS** 36/36 (strict 1 thread, strict 8 threads, fast 1 thread): 0 differing files incl. stdout; `mhkcav0` "Vrel cannot be zero" and `mhkseabed` "Blades cannot go beneath the seabed" on all 4 paths (same rc 1, same stdout, so the same abort step); `mhkcavwarn` 62 cavitation warnings, same text and order | job 2735688 |
| R7 | **PASS**: R6 1 vs 8 threads (above); `sys_mhk_ro.sh` default 1 vs 8 threads 0 differing files in 12/12 cases; every perf run 1 = run 2 | jobs 2735688, 2735796, 2736129 |
| Fast vs strict (gate 3) | **B for these units**: `sys_mhk_ro.sh` fast = strict bitwise in 11 of 12 cases; `quad` differs (worst `M2N2RDZe` 2.5e-4) and R6 default fast vs strict worst `HelicalWake_OLAF` `RtAeroMzh` 1.055e-2 with 71 of 77 files identical, **the same with both switches fortran** (other units' OLAF fast modes, S4 recorded the same) | job 2735688 (`fvs.r6.log`, `fvs.r6.both.log`) |
| A1 | **PASS**: `_MOD_` of `libaerodynlib.a` ov-pin 787 = ov11-fix-off 787 (same set); ov10-omp 790 = ov11-fix-omp 790 (the new routines are private) | `u11-jobs/after_fix.out`, `a1.*.txt` |
| A2 | **PASS**: AeroDyn.f90 preprocesses to the pin without `OPENFAST_KOKKOS` (1346 lines under `#ifdef`) | `tests/circulation-solve/a2.sh` |
| A5 | **PASS**: 76 `.mod` identical; `AeroDyn.f90.o` 3 differing lines (source-line immediates of runtime I/O calls, as S1-S4); FVW objects as before (4b) | `u11-jobs/a5.fix.log` |
| A6 | **PASS**: `quad` (4 rotors) and the R6 multi-rotor cases bitwise on all paths; no per-instance state | job 2735688 |
| SP build (audit #7) | **PASS**: `sys_mhk_ro.sh` admhk, admhkflt, mhkpolar, mhkcav0, mhkseabed, kite and `sys_bi.sh` 7 cases on ov11-fix-sp: 0 differing files, all paths | job 2736048 |
| P2/P4 | **PASS** (table): no case slower outside the noise; R6 ctest sums default vs both-fortran 1579.7 vs 1564.3 s strict, 1875.1 vs 1902.4 s fast (`-j 8`, node load ~105; the >1.10x tests are short `py_ad_*`/OLAF/Linear tests, noise) | jobs 2735796, 2736129, 2735688 |
| Shim mutations (system, full-precision text output) | **10 of 14 caught**; 3, 5, 9, 10 equivalent or unobservable at system level, each covered at L0 (table below) | jobs 2736128, 2737157 |

### Timing (P2): interleaved, 5 repetitions, `OFK_MODE=fast`, wall s, median [min-max]; default vs `OFK_MHK=fortran OFK_RO=fortran`
| Case | med `omp` 1 thr | med `fomp` 8 thr | cuda-a100 host (AMD EPYC 7443), 2 thr |
|---|---|---|---|
| `ad_MHK_RM1_Fixed` | 5.423 [5.396-5.451] -1.1% n.d. | 5.457 [5.432-5.492] +0.1% n.d. | 4.425 [4.409-4.427] -0.4% n.d. |
| `MHK_RM1_Floating` | 50.242 [49.742-50.420] **-1.2% sep.** | 50.963 [50.629-51.477] -0.3% n.d. | 38.307 [38.258-38.480] -0.4% n.d. |
| `5MW_Land_DLL_WTurb` | 18.925 [18.889-19.005] -0.7% n.d. | 19.354 [19.284-19.368] -0.0% n.d. | 17.448 [17.338-17.468] +0.5% n.d. |
| `5MW_Land_DLL_WTurb_wNacDrag` | 19.921 [19.850-20.023] +0.0% n.d. | 20.363 [20.172-20.386] +0.0% n.d. | 18.259 [18.179-18.288] +0.0% n.d. |
| `AWT_YFix_WSt` | 7.173 [7.142-7.182] +0.5% n.d. | 7.191 [7.107-7.231] +0.1% n.d. | 6.588 [6.584-6.625] -0.3% n.d. |
| `5MW_Land_QuadRotor_DLL_WSt_OLAF` | 90.730 [90.055-91.422] -0.4% n.d. | 49.695 [49.313-50.576] +0.6% n.d. | 31.253 [30.223-31.587] +0.1% n.d. |

Jobs 2735796 (med, csr nodes, 8 physical cores, node load ~105) and 2736129 (interactive_gpu, ga130, AMD EPYC 7443, load ~12), binaries `ov11-fix-*`. Every default run bitwise = its both-fortran run (A, also on the AMD host, probe 2) and run 1 = run 2. "n.d." = ranges overlap: **not distinguishable**; the routines are < 1% of wall (placement note §2): this port is for residency, not speed. Superseded jobs (binaries before the nacelle fix, results not used): 2735295 (sys), 2735406 (perfmed), 2735549 (perfgpu); their R6 runs with `OFK_RO=fortran` were already 61/63.

### System mutations (`tests/mhk-loads/mutate_sys.py`, copy `u11-mutsys-root`, tree `u11-mutsys`, `OFK_SYS_FULLPREC=1`: text output ES25.16E3; the shipped ES15.8E2 text and the compressed `.outb` hid last-bit changes in the first run, job 2735143)
| # | Mutation | Result |
|---|---|---|
| 0 | S6 ADD vs SET: blade buoyancy SET | caught (admhk admhkflt) |
| 1 | S6 tower rule inverted (TwrAero on: SET) | caught (mhkfix) |
| 2 | S6 hub ADD | caught (mhkfix) |
| 3 | S6 nacelle SET | missed: **equivalent at system level** by the audit #9 order (nacelle load zeroed `:2486-2487` just before buoyancy, drag added after), L0 mutation 40 caught |
| 4 | S6 blade index: positions of blade 1 for every blade | caught (admhk) |
| 5 | S6 error sequencing: no return after a blade fails the seabed check | missed: **unobservable at system level** (the fatal error aborts and discards the partial outputs; same message, same step); observable at L0 only (`l0_mhk_err_blade2_mid` and the other check cases compare the partial outputs; not run as an L0 mutation) |
| 6 | S6 probe forced 0 (Intel probe 1) | caught (admhk mhkfix mhkflt) |
| 7 | S5 `BEM_Mod` branch swapped | caught (admhk mhkpolar mhkfix) |
| 8 | S5 blade index: `cl` of blade 1 for every blade | caught (mhkpolar; equivalent for BEM_Mod 1, where `cl` does not enter the loads) |
| 9 | S5 cavitation: failing node counted as checked | missed: **equivalent by construction** (the kernel never sets the warning of the zero-Vrel node, so its `iwn` equals `iw0`) |
| 10 | S5 cavitation: old warnings printed again every step | missed in `mhkcavwarn` (every node warns at the first step only, so no old warning is set again later in this case); L0 mutation 41 caught |
| 11 | S5 tower drag: Cd and diameter swapped | caught (mhkfix; job 2737157; missed in job 2736128 on admhk/nacdrag: no output reads the tower drag in the AD driver case, and `5MW_Land_DLL_WTurb_wNacDrag` has `TwrAero` off) |
| 12 | S5 probe forced 0 in the nacelle drag | caught (nacdrag) |
| 13 | S5 FVW blade index (MHK none) | caught (quad) |

### S5 L0 changes in this phase
- Probe: `ro_matmul_t_fma` moved to `common/ofk_matmul_t_fma.inc` as `ofk_matmul_t_fma` (same two probes); `RotCalcNacelleDrag_ofk` calls it.
- **Allocation fix** (audit A-alloc): `RotCalcNacelleDrag_ofk` allocates `m%NacDragF/NacDragM/NacFi/NacMi` as assignment would (`alloc3`); new cases `l0_ro_nac_unalloc` (unallocated, as after `AD_Init`) and `l0_ro_nac_badsize` (sizes 5, 1, 0, 2); `cmpa` compares allocatable fields by allocation status and size first. ctest 5/5 DP and SP after the fix (`u12-jobs/ctest-u12-ro-omp*.alloc.log`).
- New fixed case `l0_ro_sp_nac_fused` (yaw = tilt = 0, `O(2,1) ~ -f0/f1` so `NacDragF(1)` cancels; operands from a float emulation with glibc `atan2f/cosf/sinf` via `ctypes`): **closes the SP misses of mutations 27 and 50** (Q6).
| # | Mutation | Intel DP | Intel SP | AMD DP |
|---|---|---|---|---|
| 21 | MODULO zero keeps its sign | missed | missed | missed (argued equivalent, now also run on AMD) |
| 27, 50 | never fused; probe forced 0 | caught | **caught** (`_sp_nac_fused`) | - |
| 28 | always fused | missed (equivalent, probe 1) | missed | **caught** |
| 53, 55 | mode 2 as plain; probe 2 never reported | missed (equivalent on Intel) | missed | **caught** |
| 54 | mode 2 lanes without the +0 start | missed | missed | **caught** (`l0_ro_nac_zero_wind`, 4 values: the argument "sign of an all-zero lane only" was right, and that sign is observable) |
| 57 | shim: no allocation before the kernel | **caught** (crash) | **caught** (crash) | - |
| 58 | shim: allocation kept when the size is not 3 | caught (`_nac_badsize`) | caught | - |
Jobs 2723929, 2735613 (Intel), 2735144 (AMD).

## Open issues (questions)
- **Q1 (audit M1, extended):** the pin's nacelle drag (and every `matmul(transpose(.), .)` in OpenFAST with three nonzero terms) depends on the CPU through libgfortran: Intel fused chain, AMD EPYC `fma(a3, x3, a1x1 + a2x2)`. The port follows the process's libgfortran by a two-product probe per call. Accept the 3-mode probe? Should S6 switch to `ro_matmul_t_fma` (no change in S6's results: its operands make the AMD form equal to the plain one)? Report upstream?
- **Q2:** NaN sign/payload excluded from claim 1 (S6 Q2). 10 values in the non-finite cases.
- **Q3:** the probe modes are known for two CPUs (Sapphire Rapids, EPYC 7443). Another CPU kind may select another libgfortran kernel and sum otherwise; `matmul_diag.f90` is the check. Run it on each new CPU kind before trusting P2/R6 there?
- **Q4:** `TFin_CalcOutput` stays Fortran (one node, an AFI call in the middle; reached by `Tailfin_FreeYaw1DOF_PolarBased`, `SWRT_YFree_VS_EDC01`). Agree that it is not worth an entry?
- **Q5:** the FVW L0 runs against stand-ins of `FVW_AeroOuts`/AFI/UA (deterministic, with warnings), not the real modules; the real calls are reached only at R6 (OLAF r-tests) in the shim phase. Sufficient?
- **Q6:** mutations missed in SP only or argued equivalent (table): accept, or search for SP cases (S6 Q4)?

- **Q7 (new):** system mutation 10 (old cavitation warnings printed again) and 9 are not observable in the system cases (argued above); L0 covers them. Add a system case where a node stops and restarts cavitating?
- **Q8 (new):** audit A-alloc: the L0's reduced types and driver allocated fields that `AD_Init` never allocates. Rule for the lane: start every L0 state from the init's allocation state, and grep the pin for whole-array assignments to `allocatable` fields of every `_ofk` argument.
- Q1 answered by decision (shared probe; S6 switched). Q6: 27/50 closed in SP.

## Resume
Shim phase done (both units). Left: Q7/Q8 (the AMD-host L0 after the allocation fix is done, job 2737189).

## Cost / status
Jobs: 2722848, 2723171, 2723271 (med, mutations), 2722849 (med, timing + L0 seed 11), 2723059 (interactive_gpu, CUDA L0: found M1-AMD), 2723115 (interactive_gpu, `matmul_diag`), 2723170 (interactive_gpu, CUDA L0 + AMD host DP/SP after the fix). Login-node runs: builds of the four trees, ctest DP/SP, L0 runs. No commits, no ledger row (orchestrator).

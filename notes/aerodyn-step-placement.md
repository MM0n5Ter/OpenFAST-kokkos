# AeroDyn per-step physics (unit 5, "aerodyn-step"): profile, placement, fusion, split

2026-12-11, analysis phase (brief `notes/agent-briefs/2026-12-11-u5-aerodyn-step-analysis.md`, skill `ofk-analyze-unit`). Source: `modules/aerodyn/src/AeroDyn.f90` on the pin `12fa3fc` (8479 lines; the job's routines are 3767 of them). All `file:line` are on the pin unless marked "overlay". Measured numbers come from `scripts/aerodyn-step/` (section 2.4); everything else is marked *estimate*.

## 0. Summary

Findings that change the plan (measured: pin Release `openfast-pin-fomp`, 1 thread unless noted, wsamp at 1 kHz, job 2713710):
1. **AeroDyn's own arithmetic is small; its calls into other modules are not.** Across the BEM cases, the code in `AeroDyn.f90` itself takes 2.4–5.7% of wall. The AD step as a whole takes 26% (5MW glue) to 87% (`ad_5MW_GSPotent` driver) of wall, and most of that is BEMT/UA (11–37%) and the wind evaluation: IfW 1.6–15%, WaveField **43%** in `ad_MHK_RM1_Fixed`.
2. **Most of the wind evaluations are dead** (§3 D1, D2). With BEM, `AD_UpdateStates` calls `AD_CalcWind` `size(u) + 2` times, but only the `u(1)` result is read: 4 of 5 calls per step are dead in the driver, 4 of 6 in the glue. Removing them is pure Fortran, class B, and saves (*estimate*, cost per call taken equal) ≈ 0.8–1.1% of wall on 5MW glue, 6–9% on `ad_5MW_GSPotent`, and **17–26% on `ad_MHK_RM1_Fixed`**. The same pattern as unit 4b's H2, extended to BEM. So sub-unit S1 is Fortran and comes first.
3. **Nothing in the step passes L1 on the GPU.** Blade and tower node sets have N_b ≤ 300. The only wake-scale input is `TwrInflArray` on the OLAF wind points (3.9–4.8% of wall on `bar-r8`), and its input `V_wind` is produced on the host by IfW. The port runs on the Kokkos **host** space, with a device path for tower influence only once IfW is resident (§5, Q1).
4. Smaller host wins, all measured: allocating mesh copies `AD_CopyInput(MESH_NEWCOPY)` 1.0–3.7%; blade orientations via `EulerExtract` + 3×3 `LAPACK_dgemm` per node 1.4–5.6%; sector averaging's per-node IfW calls 8.3% (`AWT_YFix_WSt`); `TwrInflArray` called once per node, each opening an OpenMP region, 2.6% (`AWT_YFix_WSt`, 1 thread).
5. Split: six sub-units S1–S6 (§10), order S1 → S2 → S4 → S3 → S6 → S5. The `AeroDyn.f90` overlay and the Kokkos CMake list get one owner and a change-request protocol (§11), because S1 and S4 share lines with unit 4b.

## 1. Scope and routine inventory

In scope (brief): the per-step code of `AeroDyn.f90`. Out of scope: `AD_Init`/input handling, linearization (`AD_Jacobian*`, `AD_CalcConstrStateResidual`, `RotCalcContStateDeriv`), output channels (`RotWriteOutputs`, `AeroDyn_IO`), and the callee modules (BEMT, UA, DBEMT, AFI, FVW, InflowWind/SeaState, ModMesh, AA): decision #14, library calls.

`scripts/kernel-inventory.py` got a `--wake-re` option. For AeroDyn the large loop bounds are `NumBlNds|NumTwrNds|NumNodes|Nnodes|NumBlades|size(·,1|2)|SA_nPerSec|NumElements|NumJoints|NumMembers` (command in §13). None of them is wake-scale: they are the blade span, the tower and the support-structure members, O(10–100). The only wake-scale data in the file is `m%FVW%r_wind` passed to `TwrInflArray` (`:4229`).

Calls per step are for one rotor and `NumCrctn = 0`. `u` = AeroDyn inputs per `AD_UpdateStates` call: `size(u) = 2` in the AeroDyn driver (`AeroDyn_Inflow.f90:248`), `InterpOrder + 1 = 3` in the glue (`FAST_Funcs.f90:465`, `T%AD%Input(1:)`). With `NumCrctn = c` the glue calls `AD_UpdateStates` and `AD_CalcOutput` `1 + c` times (`FAST_Solver.f90:1352-1423`; gprof counts in Resume). "US" = per `AD_UpdateStates`, "CO" = per `AD_CalcOutput`. Measured counts in §2.2.

| Routine | Pin lines | Lines | Called from | Calls / step (BEM) | Reads | Writes |
|---|---|---|---|---|---|---|
| `AD_UpdateStates` | 1942-2054 | 113 | glue `FAST_Funcs.f90:465`, ADI `AeroDyn_Inflow.f90:248` | 1 | `u(:)`, `utimes`, `p`, `m%Inflow` | `x,xd,z,OtherState` (via BEMT/FVW/AA), `m%Inflow(1:size(u))`, `m%rotors(:)%BEMT_u(1:2)` |
| `AD_CalcWind` | 2056-2128 | 73 | `AD_UpdateStates:1977` (× size(u)), `:1996` (× 2), `AD_CalcOutput:2365` | size(u)+2 per US, +1 per CO: **5 (driver), 6 (glue)** | `u%rotors(:)` meshes (Position, TranslationDisp), `o%WakeLocationPoints`, `p%FlowField` | `Inflow%RotInflow(:)`, `Inflow%GSInflow`, `Inflow%InflowWakeVel` |
| `AD_CalcWind_Rotor` | 2130-2269 | 140 | `AD_CalcWind`, **glue `FAST_Funcs.f90:1084`** (public), Jacobians | = `AD_CalcWind` × rotors | Hub/Blade/Tower/Nacelle/TFin motion meshes | `RotInflow%{InflowOnHub, Blade(k)%InflowVel/Acc, Tower%InflowVel/Acc, InflowOnNacelle, InflowOnTailFin}` |
| `AD_CalcWind_GS` | 2271-2322 | 52 | `AD_CalcWind`, **glue `FAST_Funcs.f90:1089`** (public) | = `AD_CalcWind`; returns at once without GS | `u%GSMotion` | `GSInflow%InflowVel` |
| `AD_CalcOutput` | 2329-2407 | 79 | glue `FAST_Funcs.f90:754`, ADI `:311` | 1 (+ c corrections) | `u`, states | `y`, `m` |
| `RotCalcOutput` | 2409-2522 | 114 | `AD_CalcOutput:2370` (with `NeedWriteOutput=.false.`) | 1 per rotor | | `y%rotors(iR)` meshes, `m%rotors(iR)` |
| `RotCavtCrit` | 2617-2669 | 53 | `AD_CalcOutput:2389` | 1 (loop only if `CavitCheck`) | `BEMT_y%Vrel/Cpmin` or `FVW%W(:)%BN_*` | error status only |
| `RotCalcBuoyantLoads` | 2672-3083 | 412 | `RotCalcOutput:2491` (`MHK /= 0`) | 1 | Blade/Tower/Hub/Nacelle motion, `p%Bl*`/`Twr*` buoyancy params | `y%NacelleLoad`, `y%HubLoad`, `m%BladeBuoyLoad(k)`, `m%TwrBuoyLoad`, ... via `Transfer_Point_to_Line2` (ModMesh) |
| `RotCalcAddedMassInertiaLoads` | 3086-3198 | 113 | `RotCalcOutput:2503` (`MHK /= 0`) | 1 | Blade/Tower Orientation, TranslationAcc, `RotInflow%*%InflowAcc` | `m%BlFI/BlFA/BlMA`, `m%TwrFI/TwrFA`, `y%BladeLoad`, `y%TowerLoad` (accumulates) |
| `SetInputs` | 3323-3354 | 32 | `AD_UpdateStates:2000` (×2), `RotCalcOutput:2452` | **3** per rotor | | `m%DisturbedInflow`, `m%SectAvgInflow`, `m%BEMT_u(indx)` |
| `SetDisturbedInflow` | 3358-3400 | 43 | `SetInputs`, `SetInputsForFVW:4239` | 3 (BEM); 3 (FVW, from SetInputsForFVW) | `RotInflow%Blade(:)%InflowVel`, `GSInflow` | `m%DisturbedInflow` |
| `SetSectAvgInflow` | 3404-3542 | 139 | `SetInputs` (`SectAvg`) | 3 if `SectAvg`, else 0 | hub/blade meshes, **IfW at `NumBlNds·NumBl·SA_nPerSec` points** | `m%SectAvgInflow` |
| `SetInputsForBEMT` | 3548-3865 | 318 | `SetInputs` | 3 | everything blade-side | `m%BEMT_u(indx)` (all fields), `m%orientationAnnulus`, `m%Toe/Cant`, `m%hub_theta_x_root`, `m%AllOuts`-side misc |
| `DiskAvgValues` | 3867-3945 | 79 | `SetInputsForBEMT:3592`, `SetInputsForFVW:4170` | 3 | `m%DisturbedInflow`, `RotInflow`, Blade TranslationVel | `m%AvgDiskVel(Dist)`, `m%V_diskAvg`, `m%V_dot_x` (serial sums) |
| `StorePitchAndAzimuth` | 3947-3978 | 32 | `SetInputsForBEMT`, `SetInputsForFVW:4189` | 3 | root/hub orientation | `m%AllOuts` pitch/azimuth, via `LAPACK_gemm` |
| `TwistToeCant_FromLocalPolar` | 3982-3998 | 17 | `SetInputsForBEMT:3749`, `SetInputsForFVW:4181` | 3 × NumBl (APM polar only) | | `theta, toe, cant` |
| `Calculate_MeshOrientation_Rel2Hub` | 4001-4049 | 49 | `SetInputsForBEMT`, `SetInputsForFVW`, `RotWriteOutputs` | 3 × NumBl (+ root call) | Blade/Hub orientation | `orientationAnnulus`, positions |
| `Calculate_MeshOrientation_NoSweepPitchTwist` | 4052-4106 | 55 | `SetInputsForBEMT:3730`, `SetInputsForFVW:4176` | 3 (APM 1) | | `orientationAnnulus` via `LAPACK_gemm` **per node** (`:4092`) |
| `Calculate_MeshOrientation_LiftingLine` | 4108-4141 | 34 | same (APM 3) | 3 (APM 3) | | `orientationAnnulus` |
| `SetInputsForFVW` | 4144-4247 | 104 | `AD_UpdateStates:2027` (× size(u)), `AD_CalcOutput:2378` | FVW only: size(u)+1 | `u(i)`, `m%Inflow(i)` | `m%FVW_u(i)` (all), `m%FVW_u(i)%V_wind` via `TwrInflArray` |
| `SetInputsForAA` | 4250-4282 | 33 | `AD_UpdateStates:2016`, `RotCalcOutput:2467` | `CompAA` only | | `m%AA_u` |
| `SetOutputsFromBEMT` | 4285-4360 | 76 | `RotCalcOutput:2462` | 1 | `m%BEMT_y`, `m%orientationAnnulus` | `y%BladeLoad(k)%Force/Moment`, `m%X/Y/Z/M` |
| `SetOutputsFromFVW` | 4365-4509 | 145 | `AD_CalcOutput:2384` | FVW only: 1 | `m%FVW%W(:)`, UA | `y%rotors(:)%BladeLoad`, `m%FVW%W(:)%BN_*`, calls `AFI_ComputeAirfoilCoefs`, `UA_CalcOutput` per node |
| `TFin_CalcOutput` | 5749-5855 | 107 | `RotCalcOutput:2509` | `TFinAero` only | | `y%TFinLoad` |
| `ADTwr_CalcOutput` | 5859-5919 | 61 | `RotCalcOutput:2476` | `TwrAero` only: 1 | Tower motion, `RotInflow%Tower` | `y%TowerLoad`, `m%W_Twr`, `m%X_Twr`, `m%Y_Twr` |
| `ADGS_CalcOutput` | 5922-5978 | 57 | `RotCalcOutput:2481` | `GSAero` only | | `y%GSLoad` |
| `CheckTwrInfl` | 5981-6012 | 32 | `TwrInfl`, `TwrInflArray` | 3 (+1 per `TwrInflArray`) | tower mesh | status |
| `TwrInfl` | 6015-6081 | 67 | `SetDisturbedInflow` | 3 (if `TwrPotent`/`TwrShadow`) | | `m%DisturbedInflow`, `m%TwrClrnc` |
| `TwrInflArray` | 6086-6140 | 55 | `SetInputsForFVW:4229`, `SetSectAvgInflow:3520` | FVW: size(u)+1 over **all `r_wind`**; SectAvg: 3 × N_b (one point each) | | `Inflow(:, :)` (accumulates) |
| `CalculateTowerInfluence` (function) | 6142-6215 | 74 | `TwrInfl:6071`, `TwrInflArray:6133` | per point | | |
| `getLocalTowerProps` | 6219-6291 | 73 | `TwrInfl`, `TwrInflArray` | per point | | (warning flag) |
| `TwrInfl_NearestLine2Element` | 6298-6431 | 134 | `getLocalTowerProps` | per point, O(NumTwrNds) | | |
| `TwrInfl_NearestPoint` | 6437-6556 | 120 | `getLocalTowerProps` (not found on an element) | rare | | |
| `CheckGSInfl` | 6562-6600 | 39 | `GSInfl` | GS only | | |
| `GSInfl` | 6605-6738 | 134 | `SetDisturbedInflow` (`hasGSMod`) | GS only: 3 | | `m%DisturbedInflow` (adds), `m%GSClrnc` |
| `CalculateGSInfluence` | 6744-6828 | 85 | `GSInfl` | per point × member | | |
| `getLocalGSProps` | 6832-6901 | 70 | `GSInfl` | per point × member | | |
| `GSInfl_NearestLine2Element` | 6907-7043 | 137 | `getLocalGSProps` | per point × member, O(NElements) | | |
| `GSInfl_NearestPoint` | 7052-7192 | 141 | `getLocalGSProps` | rare | | |
| `RotCalcNacelleDrag` | 8401-8476 | 76 | `RotCalcOutput:2497` | `NacelleDrag` only | | `y%NacelleLoad` (accumulates), `m%NacDragF/M` |

Overlay (`src/modules/aerodyn/src/AeroDyn.f90`, unit 4b phase 1) `#ifdef OPENFAST_KOKKOS` blocks, mapped to the pin: module `use` (after pin `:33`); `AD_UpdateStates` (after `:1970`, `:1974`, `:1995-1996`, `:2026-2029`, `:2035`); `AD_CalcWind` (after `:2055-2056`, `:2092`, optional `ofkSkipWake`); `SetInputsForFVW` (after `:4143-4144`, `:4228-4229`, optional `ofkStep`, sliced `TwrInflArray`); 109 new lines after `:4247` (`ofk_ww_*` helpers). 12 blocks, 167 lines. Every sub-unit below that touches `AD_UpdateStates`, `AD_CalcWind` or `SetInputsForFVW` shares lines with unit 4b (§11).

## 2. Measured profile

### 2.1 Method
- wsamp (`scripts/wsamp/wsamp.c`, main thread, wall clock, 1 kHz) on the **pin** Release build `openfast-pin-fomp`, `OMP_NUM_THREADS=1` (OLAF also 8). Same method as olaf-unit4 §1.1. Per-routine attribution: `scripts/aerodyn-step/ad_report.py`:
  - **incl**: the routine is anywhere on the stack;
  - **own**: the routine is the deepest `AeroDyn.f90` frame, so own counts its callees in other modules;
  - the callee split shows which module that time is in.
- gfortran -O3 inlines `SetInputsForBEMT`, `DiskAvgValues`, `GSInfl`, `CalculateTowerInfluence` and others into their callers, so their time shows under the caller. Calls per step come from the static call graph (§1, §3); the gprof counts are in Resume.
- Cases. `5MW_Land_DLL_WSt` does not exist on the pin: `5MW_Land_DLL_WTurb` (glue, 9600 steps) replaces it. The others: `AWT_YFix_WSt` (glue, `SectAvg` + `TwrShadow`, 5000 steps); `ad_5MW_GSPotent` (driver, GS influence, TMax lengthened to 120 s = 9600 steps); `ad_MHK_RM1_Fixed` (driver, MHK with SeaState: buoyancy, added mass, WaveField; 600 s = 6000 steps); `bar-r8-tree` (OLAF, 300 steps). `MHK_RM1_Fixed` (glue) crashed **under the sampler only** (libgcc unwinder in `matmul_r8_avx512f`, rc 139); Q7.

### 2.2 Share of wall time (%; measured)
| Routine (own, unless "incl") | 5MW glue | AWT glue (SectAvg) | ad GSPotent | ad MHK | OLAF 1 thr | OLAF 8 thr |
|---|---|---|---|---|---|---|
| wall (s) | 19.5 | 7.6 | 8.7 | 18.8 | 98.2 | 44.8 |
| AD step total (incl `AD_UpdateStates` + `AD_CalcOutput`) | 26.0 | 35.5 | 86.8 | 75.4 | 99.6 | 99.1 |
| BEMT/FVW callee (`BEMT_UpdateStates` + `BEMT_CalcOutput` / `FVW_*`) | 16.2 | 10.7 | 37.3 | 14.0 | 84.7 | 72.8 |
| `AD_CalcWind` (incl; IfW/WaveField inside) | 1.65 | 3.97 | 15.0 (+GS 2.5) | **43.5** | 9.84 | 21.7 |
| `SetInputs` own → IfW of `SetSectAvgInflow` | 0.33 | **9.30** (IfW 8.31) | 0.57 | 0.15 | – | – |
| `AD_CopyInput` + `AD_Input_ExtrapInterp` (in `AD_UpdateStates`) | 1.7 + 0.3 | 1.7 + 0.3 | 3.7 + 1.x | 1.0 + 0.x | <0.1 | <0.1 |
| tower: `TwrInfl_Nearest*` + `CheckTwrInfl` + `SetDisturbedInflow` own | 2.5 | 3.6 + 3.1 `TwrInflArray`/node (OpenMP 2.6) | – | 2.0 | 4.8 (`TwrInflArray`, incl) | 3.9 (OpenMP 2.0) |
| GS: `SetDisturbedInflow` own (`GSInfl` inlined) | – | – | **6.86** | – | – | – |
| orientations: `Calculate_MeshOrientation_NoSweepPitchTwist` (EulerExtract + `LAPACK_dgemm`) + `StorePitchAndAzimuth` | 2.65 | 1.5 | 5.6 | 1.9 | – | – |
| `RotCalcBuoyantLoads` (ModMesh `Transfer_Point_to_Line2` 5.74) | – | – | – | 6.09 | – | – |
| `RotCalcAddedMassInertiaLoads`, `SetOutputsFromBEMT`, `ADTwr_CalcOutput`, `RotCavtCrit`, nacelle drag, tail fin | < 0.2 each | < 0.2 | 0.43 (`SetOutputsFromBEMT`) | < 0.2 (inlined into `RotCalcOutput`, 0.20 self) | – | – |
| `SetInputsForFVW` own | – | – | – | – | 0.05 | 0.15 |
| (out of scope) `RotWriteOutputs` → `AeroDyn_IO` | < 0.1 | – | 14.96 | 5.02 | 0.07 | 0.18 |

Below 1% on every case: `RotCalcAddedMassInertiaLoads`, `SetOutputsFromBEMT`/`FVW` own, `ADTwr_CalcOutput`, `ADGS_CalcOutput`, `RotCavtCrit`, `RotCalcNacelleDrag`, `TFin_CalcOutput` (not active in any case), `AD_CalcWind_GS` outside GS cases. The port order follows these numbers (§10).

### 2.3 Wind calls per step (static, §3) and the D1/D2 saving (estimate from 2.2)
| Case | `size(u)` | `AD_CalcWind` / step now | after S1 (Q6: keep i=1 at `:1996`) | wall saved (equal cost per call) |
|---|---|---|---|---|
| 5MW glue | 3 (InterpOrder 2) | 6 | 2 (3) | 1.1% (0.8%) |
| AWT glue | 2 (InterpOrder 1) | 5 | 2 (3) | 2.4% (1.6%) |
| ad GSPotent | 2 | 5 | 2 (3) | 10.5% (7.0%) incl. GS |
| ad MHK | 2 | 5 | 2 (3) | 26% (17%) |
| OLAF | 2 | 5 (4b H2 already skips the wake slice at `:1996`) | unchanged (FVW reads `m%Inflow(i)`) | 0 |

### 2.4 Scripts
`scripts/aerodyn-step/{setup_cases.sh, prof.sbatch, ad_report.py, calls.py}` (§13).

### 2.5 Measured calls per step (gprof, job 2713710; added by the orchestrator 2026-12-11)

`scripts/aerodyn-step/calls.py opt/build/ov6-ads-prof/run-2713710`:

```
calls per step (gprof count / steps); - = not seen (inlined or not called)
routine                                        glue5mw   gluemhk   glueawt      adgs     admhk      olaf
(steps)                                           9600      6000      5000      9600      6000       300
ad_updatestates                                   1.00      1.01      1.00      1.00      1.00      1.00
ad_calcoutput                                     1.00      2.74      1.00      1.00      1.00      1.00
ad_calcwind_rotor                                 6.00     12.56      5.00      5.00      5.00      5.00
ad_calcwind_gs                                    6.00     12.56      5.00      5.00      5.00      5.00
rotcalcoutput                                     1.00      7.53      1.00      1.00      1.00      1.00
setinputs                                         3.00     14.33      3.00      3.00      3.00      3.00
setdisturbedinflow                                3.00     14.33      3.00      3.00      3.00      6.01
calculate_meshorientation_rel2hub                 9.00     28.67      6.00      9.00      6.00         -
setinputsforfvw                                      -     33.59         -         -         -      3.00
setoutputsfrombemt                              354.01   1907.99    371.03      8.00    397.03  92512.53
ad_copyinput                                      4.00      4.01      3.00      4.00      4.00      4.01
ad_destroyinput                                   1.00      1.01      1.00      3.00      3.00      3.02
ad_input_extrapinterp                             3.00      3.01      3.00      2.00      2.00      2.00
ad_copyinflowtype                                 1.00      1.01      1.00      1.00      1.00      1.01
bemt_updatestates                                 1.00      1.01      1.00      1.00      1.00         -
bemt_calcoutput                                   1.00      7.53      1.00      1.00      1.00         -
fvw_updatestates                                     -         -         -         -         -      1.00
fvw_calcoutput                                       -         -         -         -         -      1.00
ifw_flowfield_getvelacc                          40.00     68.85    101.01     30.00     31.00     35.03
wavefield_getwavevelacc_ad                           -     62.81         -         -     25.00         -
transfer_point_to_line2                              -     22.59         -      3.00      6.00      4.03
lapack_dgemm                                    189.01    974.77     84.01    189.01    204.01    288.32
```

- The counts confirm the call-graph reading: `AD_CalcWind` 5 per step in the driver and 6 in the glue; `SetInputs` 3; `BEMT_UpdateStates` and `BEMT_CalcOutput` 1 each.
- Not yet explained: the `setoutputsfrombemt` row (8 to 92,513 per step, also in the OLAF case, which has no BEMT) is probably a gprof symbol mix-up; and the `gluemhk` column (`AD_CalcOutput` 2.74, `RotCalcOutput` 7.53 per step) probably reflects several rotors and corrections or a wrong step count. Check both before using these two for sizing.

## 3. Step anatomy (who calls what, how often)

```
AD_UpdateStates (1 + NumCrctn per glue step; 1 per driver step)
├─ AD_CalcWind(u(i))            × size(u)        :1977   → m%Inflow(i)        [IfW/WaveField at all rotor nodes]
├─ AD_CopyInput(u(1)→uInterp, MESH_NEWCOPY), AD_CopyInflowType(m%Inflow(1)→InflowInterp)   :1981-1984
├─ do i = 2, 1, -1                                :1991
│   ├─ AD_Input_ExtrapInterp(u → uInterp at t+(i-1)dt)
│   ├─ AD_CalcWind(uInterp) → m%Inflow(1)          :1996   [result read only by SetInputsForAA / SetInputsForFVW]
│   └─ SetInputs(uInterp, InflowInterp) per rotor  :2000   [InflowInterp = wind at u(1), utimes(1), for both i]
│       ├─ SetDisturbedInflow → TwrInfl (N_b points × NumTwrNds) | GSInfl | Skew_Mod orthogonal projection
│       ├─ SetSectAvgInflow (SectAvg: IfW at N_b × SA_nPerSec points, TwrInflArray per node)
│       └─ SetInputsForBEMT → DiskAvgValues, StorePitchAndAzimuth (LAPACK_gemm), mesh orientation (LAPACK_gemm/node)
├─ BEM:  BEMT_UpdateStates (library), [SetInputsForAA, AA_UpdateStates]
└─ FVW:  SetInputsForFVW × size(u) → TwrInflArray over all r_wind; FVW_UpdateStates; WakeLocationPoints = r_wind
AD_CalcOutput (1 + c per glue step; 1 per driver step)
├─ AD_CalcWind(u) → m%Inflow(1)                   :2365
├─ RotCalcOutput per rotor: SetInputs(indx=1); BEMT_CalcOutput; SetOutputsFromBEMT; [AA]; ADTwr_CalcOutput;
│     ADGS_CalcOutput; RotCalcBuoyantLoads (MHK); RotCalcNacelleDrag; RotCalcAddedMassInertiaLoads (MHK); TFin_CalcOutput
├─ FVW: SetInputsForFVW(u,1) → TwrInflArray; FVW_CalcOutput; SetOutputsFromFVW (AFI + UA per node)
├─ RotCavtCrit
└─ RotWriteOutputs (CalcWriteOutput; out of scope)
```

What each call rebuilds from scratch: every `SetInputs` recomputes the tower influence, the disk averages, the azimuth/pitch and the full blade orientation set for its `indx`; `AD_CalcWind` re-evaluates IfW at every rotor node. Nothing is cached between the three `SetInputs` calls of one step, although `indx = 1` is computed twice per step at the same time `t` (once in `AD_UpdateStates` on `uInterp(t)`, once in `RotCalcOutput` on `u` at `t`; the inputs differ only by the extrapolation the glue applies).

**Dead or redundant work found while reading** (each is a class-B candidate, like unit 4b's H2–H4):
- D1. `AD_CalcWind` at `:1996` (× 2 per US) writes `m%Inflow(1)`, but `SetInputs` at `:2000` reads `InflowInterp`, the copy made at `:1983` *before* the loop. With `Wake_Mod /= FVW` and `CompAA = .false.`, the only readers of that `m%Inflow(1)` are `AD_CalcConstrStateResidual` (`:3230`, no caller outside AeroDyn on the pin) and the next `AD_CalcOutput`, which overwrites it at `:2365` first. So both calls are dead for plain BEM.
- D2. `AD_CalcWind` at `:1977` for `i ≥ 2` writes `m%Inflow(2:size(u))`. Readers: `SetInputsForFVW(u(i), i)` (FVW only, `:2027`) and the glue at `FAST_Funcs.f90:1086`, which recomputes `m%Inflow(iInput)` itself first (`:1084-1093`). Dead for BEM.
- With D1+D2, BEM needs **1 + 1** wind evaluations per step instead of **4 + 1** (driver) or **5 + 1** (glue).
- D3. `AD_CopyInput(…, MESH_NEWCOPY)` + `AD_CopyInflowType` + their destroys, per US (`:1981-1984`, `:2046-2047`): every mesh of every rotor is allocated, copied and freed each step.
- D4. `InflowInterp` is the wind at `utimes(1)`, used for both `BEMT_u(2)` (t+dt) and `BEMT_u(1)` (t): not a bug for the port to fix (it is the pin's answer), but it means the `t+dt` BEMT input is built on wind at the newest input time, not at t+dt. Record, do not change.

## 4. Sizes

- Blade nodes per rotor: N_b = NumBlades × NumBlNds. r-tests: 5MW 3 × 19 = 57; MHK RM1 2 × 30 = 60; BAR (OLAF) 3 × 30. Realistic upper end: IEA-22MW with 3 × 100 = 300 nodes; a 4-rotor case (`ad_QuadRotor_OLAF`) multiplies by the rotor count.
- Tower nodes: NumTwrNds = 9–13 in the r-tests, up to ~50 realistic. `TwrInfl` cost is O(N_b × NumTwrNds) per call (nearest element search, `:6340`).
- GS: O(N_b × Σ members × elements) per call.
- Sector averaging: N_b × SA_nPerSec IfW points per `SetInputs` (default `SA_nPerSec` = 5, `AeroDyn_IO.f90:954`).
- OLAF wind points: `size(m%FVW%r_wind, 2)` = LL + NW + FW at maximum size + grid (olaf-unit4 §1.2; 93 k points per step in `bar-r8`). The only wake-scale input in the file.
- Per-step totals, 5MW glue (estimate from the static counts): 6 × (57 blade + 12 tower + 3) ≈ 430 IfW points; 3 × 57 tower-influence point evaluations × 11 elements; 3 × 57 orientation builds (each with one 3×3 `dgemm` through LAPACK).

## 5. Placement (L1–L4)

L1 (work scales with the wake), L2 (per step), L3 (inputs already on the device, or transfer < 25% of own CPU time), L4 (no host-only callee). "Host" means the Kokkos **host** execution space (Serial/OpenMP) when the routine is ported, so one source still compiles for CUDA; "Fortran" means leave it in the overlay as Fortran.

| Routine group | L1 | L2 | L3 | L4 | Decision | Why |
|---|---|---|---|---|---|---|
| `AD_UpdateStates`, `AD_CalcOutput`, `RotCalcOutput`, `SetInputs` (orchestration) | – | ✓ | – | ✗ (BEMT, FVW, AA, ModMesh copies) | **Fortran** (S1 removes dead work) | glue, framework types, library calls |
| `AD_CalcWind*` | ✗ (O(N_b) points) | ✓ | ✗ | ✗ (IfW/WaveField, decision #14) | **Fortran**; S1 cuts the call count | only the call count is ours |
| `TwrInfl` (blade nodes) | ✗ (N_b × NumTwrNds) | ✓ ×3 | ✗ | ✓ | **host** kernel (S2) | 1.8–2.2% of the 5MW glue wall (§2); too small for a device |
| `TwrInflArray` on `r_wind` (OLAF) | **✓** (wake points) | ✓ size(u)+1 | ✗ until IfW is on the device (`V_wind` is produced by IfW on host) | ✓ | **host now; device in phase 2** (with the IfW lane) | olaf-unit4 §2.2: it was one of the two big host terms of the GPU run; host threads first fix W5 |
| `GSInfl` family | ✗ | ✓ ×3 (GS only) | ✗ | ✓ | **host** kernel (S3) | GS cases only |
| `SetInputsForBEMT`, orientations, `DiskAvgValues`, `StorePitchAndAzimuth` | ✗ | ✓ ×3 | ✗ | ✗ today (`LAPACK_gemm`, `EulerExtract`): fixable with inline 3×3 and a device `EulerExtract` | **host** (S4) | orientation alone is 2.5% of the 5MW glue wall, 80% of it in `EulerExtract` + `LAPACK_dgemm` |
| `SetSectAvgInflow` | ✗ (N_b × 5) | ✓ ×3 (SectAvg) | ✗ | ✗ (IfW per node) | **Fortran**, batch the IfW calls (F-A5) | the cost is IfW call overhead |
| `SetInputsForFVW` | ✗ except the `TwrInflArray` part | ✓ | ✗ | ✗ | **Fortran** (unit 4b already slices it) | |
| `SetOutputsFromBEMT`, `ADTwr_CalcOutput`, `RotCalcNacelleDrag`, `RotCavtCrit` | ✗ | ✓ ×1 | ✗ | ✓ | **host** (S5) or leave | < 0.2% each |
| `SetOutputsFromFVW`, `TFin_CalcOutput` | ✗ | ✓ | ✗ | ✗ (AFI, UA per node) | **Fortran** | library calls per node |
| `RotCalcBuoyantLoads` | ✗ | ✓ (MHK) | ✗ | ✗ (`Transfer_Point_to_Line2`) | **Fortran** / host for the node loops (S6) | ModMesh mapping inside |
| `RotCalcAddedMassInertiaLoads` | ✗ | ✓ (MHK) | ✗ | ✓ | **host** (S6) | |

No routine passes L1 on the blade/tower node sets: N_b ≤ 300 per rotor even for the largest turbines, against the ~10⁴–10⁵ points where earlier units found the GPU crossover. The device only makes sense for the step as a whole, once BEMT/UA (not ours) and IfW are device-resident; then these sub-units must already be in Kokkos so the step does not bounce to the host. That is the reason to port them in one source, and the reason to port them **last**, after the measured host wins.

## 6. The data problem: how a kernel sees registry types and meshes

The routines read meshes (`MeshType` in ModMesh: `Position` ReKi 3×n, `TranslationDisp` R8Ki 3×n, `Orientation` R8Ki 3×3×n, `TranslationVel/Acc`, `RotationVel` ReKi 3×n; the kinds are why the code writes `real(TranslationDisp + Position, ReKi)`), nested registry types (`RotInflowType%Blade(k)%InflowVel`, `m%BEMT_u(indx)%…` 20+ fields), and per-rotor parameters (`p%rotors(iR)%…`, tower tables `TwrDiam/TwrCd/TwrTI`, buoyancy coefficients). A C++ kernel can read none of these directly. The three options from the brief:

| | (a) Flat pack per call | (b) Persistent per-instance handle, content-validated (unit 2) | (c) Wait for the registry retarget (decision #4.5, long-term phase 1) |
|---|---|---|---|
| What happens per call | the Fortran shim copies the fields the kernel reads into contiguous arrays (`real(c_double)`, SoA by component), calls `ofk_*`, and copies the outputs back into the registry fields | as (a) for the time-varying inputs. Parameters (tower geometry, `p%BEMT%chord`, buoyancy coefficients, AF indices) are mirrored once and compared byte for byte against a host shadow on every call (architecture.md §5) | the registry generates `bind(C)`-compatible flat storage; kernels take views on it, with no copy |
| Bytes per call, host (5MW, N_b = 57, NumTwrNds = 12) | inputs ≈ N_b × (3 pos + 3 disp + 9 orient + 3 vel + 3 inflow) + tower 12 × 9 ≈ 57 × 21 × 8 + 864 ≈ **10.4 kB**; outputs ≈ N_b × 3 × 8 = 1.4 kB (tower influence) up to N_b × 25 × 8 = 11 kB (`BEMT_u`) | the same, minus parameters (≈ 1–2 kB); plus the compare (memcmp of the parameter block) | 0 |
| Cost per call, host (*estimate*: 20 kB at ~10 GB/s effective with strided mesh reads) | ≈ 2–4 µs | ≈ 2–4 µs (the compare costs about what the copy of parameters saved) | 0 |
| Cost per call if the kernel ran on the GPU | + 2 H→D + 1 D→H transfers: ≈ 3 × 10 µs latency (PCIe/NVLink small-message floor, measured in units 2–3: see units 2–3 GPU logs) | the same minus the parameter H→D | still a transfer unless the whole step is resident |
| Per step (§2.2 call counts: 3 `SetInputs`, 6 wind calls) | see below | see below | 0 |
| Risk | lowest; one source of truth stays in Fortran; checkpoints, `*_CopyMisc`, glue copies need nothing | handle keyed by an address all entry points receive (`m%rotors(iR)` is in every routine's arguments), LRU map, A6/A7 tests | blocks on a project-wide change; not scheduled |

Measured scale: the 5MW glue step takes 2.03 ms (19.5 s / 9600 steps). The tower influence's own time is 2.5% of that, ≈ 51 µs per step for 3 calls, so ≈ 17 µs per call. A 2–4 µs pack per call is 12–24% of that kernel's single-thread time, recovered by any parallel speed-up on host. On a GPU, ≈ 30 µs of transfer latency per call exceeds the whole host cost: L3 fails, as §5 says.

**Recommendation: (a) flat pack per call**, with (b) only for the parameter tables that are large and constant (tower `TwrDiam/TwrCd/TwrTI` and element table in S2, the GS members in S3), keyed per instance by the address of `p%rotors(iR)` and checked by content (A6/A7). Do not wait for (c). Inputs are packed **by value every call** (mesh `Position` is a pointer, audit #22b).

## 7. Kernel shapes

Every loop in scope is **elementwise over nodes or points**: no node reads another node's result, except the three disk sums. There is no square or tree shape. The patterns:

| Kernel | Index space | Shape | Kokkos pattern | Order vs Fortran |
|---|---|---|---|---|
| tower influence (`TwrInfl`, `TwrInflArray`, `getLocalTowerProps`, `TwrInfl_Nearest*`, `CalculateTowerInfluence`) | points (N_b, or `r_wind`) × a sequential O(NumTwrNds) nearest-element search | elementwise, inner serial min-search | `parallel_for(RangePolicy(npts))`, with the element loop serial inside | class **B**: per-point arithmetic is unchanged, and the min-search keeps `jElem` order (`<` keeps the first minimum, `:6384`) |
| GS influence (`GSInfl` …) | N_b × members × elements | elementwise per node; per member: an RSS and a weighted sum **in member order** (`:6698-6722`) | `parallel_for` over nodes, member loop serial | **B** |
| blade orientation and BEMT inputs (`SetInputsForBEMT` node loops, `Calculate_MeshOrientation_*`, `TwistToeCant`) | N_b | elementwise | `parallel_for(MDRange(NumBlNds, NumBl))` | B, except the `LAPACK_gemm` product (audit #6) |
| disk averages (`DiskAvgValues`) | N_b → 3 + 3 + 3 scalars | reduction | serial in both modes (audit #4) | B |
| sector average (`SetSectAvgInflow`) | N_b × SA_nPerSec IfW points | elementwise + a 5-point weighted sum per node | build all sector points, **one** IfW call, then `parallel_for` over nodes | B, if the IfW call is pointwise (it is, for the uniform and grid fields), see §8 F3 |
| outputs (`SetOutputsFromBEMT`, `ADTwr_CalcOutput`, added mass) | N_b, NumTwrNds | elementwise | `parallel_for` | B |
| buoyancy | N_b, NumTwrNds + hub/nacelle point sums + ModMesh `Transfer_Point_to_Line2` | elementwise + library mapping | host | — |

None of these is large enough for the GPU on its own (§5): the Kokkos patterns are for one source that compiles everywhere, and the default execution space for them is the **host** space, except tower influence on `r_wind`.

## 8. Fusion candidates

Legality per `notes/criteria.md` F1–F5. "Gain" is from the profile in §2 where measured, else marked *estimate*.

| ID | What is fused or removed | Where | Gain | Legality | Phase |
|---|---|---|---|---|---|
| F-A1 | **Drop the dead wind evaluations** D1 + D2 (BEM, no AA): 4→1 (driver) or 5→1 (glue) `AD_CalcWind` per `AD_UpdateStates` | `:1976-1979` (i ≥ 2), `:1996` | measured base: `AD_CalcWind` 1.65–43.5% of wall; saving 0.8–26% (§2.3) | Not a fusion: removal of work no caller reads. F1 holds if `m%Inflow(2:)` and the `:1996` `m%Inflow(1)` are unread (§3 D1/D2; audit #16). Class **B** on every output | S1 |
| F-A2 | `SetInputs(indx=1)` in `AD_UpdateStates` (on `uInterp` at `t`) and in `RotCalcOutput` (on `u` at `t`) → one | `:2000` (i = 1), `:2452` | *estimate* ⅓ of `SetInputs` | **Illegal (F4)**: they straddle `UpdateStates` ↔ `CalcOutput`, and their inputs differ (`uInterp` is extrapolated, `u` is the glue's) | — |
| F-A3 | `SetDisturbedInflow` → `DiskAvgValues` → the `SetInputsForBEMT` node loop: one pass over nodes that computes tower influence, accumulates the disk sums, and then (second pass) the orientations and `BEMT_u` fields | `:3342`, `:3592`, `:3726-3845` | removes 2 of ~5 node sweeps; *estimate* small at N_b ≤ 300 | F1: `m%DisturbedInflow` is an intermediate, but it is **read later** by `SetOutputsFromFVW` (`:4415`) and by the output writers (`AeroDyn_IO.f90:263`, `:526`; `AeroDyn_AllBldNdOuts_IO.f90:369-388`), so it stays written. The disk sums are a reduction between the two passes: one kernel with two phases. Class **B** (the sum stays sequential) | S4, after S2 |
| F-A4 | `AD_CalcWind_Rotor`: the five IfW calls per rotor (hub, blades × NumBl, tower, nacelle, tail fin) → one call on one packed point list | `:2213-2261` | *estimate* fewer IfW call overheads (IfW `GetVelAcc` has a per-call setup) | F1: per-mesh outputs are API-visible (`RotInflow%Blade(k)%InflowVel`): unpack afterwards. B if IfW is pointwise **and** `StartNode` semantics are kept (only the external-wind path uses it, audit #15). Changes how AD calls IfW, allowed by decision #14 | S1 (optional) |
| F-A5 | `SetSectAvgInflow`: N_b IfW calls of SA_nPerSec points each → one IfW call of N_b × SA_nPerSec points, and the `TwrInflArray` per node → one `TwrInflArray` call over N_b points | `:3502`, `:3520` | 8.3% of wall is IfW inside `SetSectAvgInflow` on `AWT_YFix_WSt`, plus 2.6% OpenMP region overhead of the per-node `TwrInflArray` (only `SectAvg=True`) | as F-A4; `TwrInflArray` per point is independent (audit #1). B | S4 |
| F-A6 | `SetOutputsFromBEMT` + added mass + nacelle drag + buoyancy into one output kernel | `:2462-2505` | small | F2 holds, F1 fails for buoyancy (ModMesh mapping inside, host). The accumulate order must be kept (audit #9) | not planned |
| F-A7 | Tower influence on `r_wind` (FVW) fused with the IfW evaluation at the same points into one device pass | `AD_CalcWind:2113` → `SetInputsForFVW:4229` | olaf-unit4 §2.2: wind + tower ≈ 12 s of a 34–46 s GPU run before 4b | Crosses into InflowWind (not owned: decision #14) → wait for the IfW lane; F4 holds (both inside `AD_UpdateStates`) | phase 2, with IfW |

**Do not fuse:**
- anything across `AD_UpdateStates` ↔ `AD_CalcOutput` (F4): the glue calls them in any order and any number of times (`FAST_Solver.f90:1352-1423`, correction loop), and calls `AD_CalcWind_Rotor`/`AD_CalcWind_GS`/`RotCalcContStateDeriv` directly (`FAST_Funcs.f90:1084-1096`);
- `SetInputs` with `BEMT_UpdateStates`/`BEMT_CalcOutput`: BEMT is a library call owned elsewhere (decision #14). `m%BEMT_u` is the boundary, and BEMT reads every field of it;
- the copy `uInterp`/`InflowInterp` (D3) with anything: removing it changes who owns the meshes. A non-allocating update copy (`MESH_UPDATECOPY` into a persistent misc) is a class-B **rewrite** (S1 candidate), not a fusion.

## 9. Audit list

Each trap has an action and an L0 case name (S# = sub-unit of §10). Scans run: `scripts/literal-kinds.py` (6 hits, 4 in scope), `grep '^\s*!OMP'` (none), `grep '!\$OMP'` (one region).

| # | Trap | Where | Action | L0 case |
|---|---|---|---|---|
| 1 | The only OpenMP region in the file: `TwrInflArray`'s point loop has `schedule(runtime)` and `firstprivate(FirstWarn_TowerStrike)`. Each point is independent (no reduction), so the result does not depend on thread count. In every CUDA build (`OPENMP=OFF`) it runs serial (4b W5) | `:6123-6139` | elementwise kernel, class B. `getLocalTowerProps`' error status is discarded per point (`ErrStat2` private, never merged): the port must also discard it | S2 `l0_twr_array_threads` (1 vs 8 threads, bitwise) |
| 2 | Default-kind literals `0.1` (Bak offset), class B only with `-fdefault-real-8`. OpenFAST's double build has that flag (`openfast-pin-fomp` `flags.make`), so the literal is exactly 0.1d0 there and 0.1 in single precision | `:6177`, `:6184` (tower), `:6780`, `:6787` (GS) | pass the constant from Fortran or use `ReKi(0.1)` matched to the build | S2 `l0_twr_bak`, S3 `l0_gs_bak` |
| 3 | Single precision inside a double build: `elem_position_SiKi = REAL(elem_position, SiKi)` then `EqualRealNos(·, 1.0_SiKi)`, where SiKi = 4 bytes. Whether a point "is on the element at a node" is decided in single precision | `:6362-6368` (tower), `:6973-6979` (GS) | reproduce the float cast and the `EqualRealNos` tolerance exactly | S2 `l0_twr_node_snap` (points at elem_position = 1 ± 1e-8, 0 ± 1e-8) |
| 4 | Order-dependent sums: disk averages over blades and nodes are sequential (`k` outer, `j` inner) | `DiskAvgValues:3890-3906` | strict: sequential loop (class B). fast: a tree reduction is R1, but N_b ≤ 300 makes it pointless: keep it sequential in both modes | S4 `l0_diskavg_order` |
| 5 | `sum(SectVel(1,:)*SectWgt)`: gfortran's `sum` intrinsic order | `SetSectAvgInflow:3513-3515` | strict: left-to-right loop, checked against gfortran's `sum` on random data | S4 `l0_sectavg_sum` |
| 6 | 3×3 rotations through `LAPACK_gemm` (OpenBLAS `dgemm`), per blade (`:3967`) and **per blade node** (`:4076`, `:4092`). OpenBLAS's micro-kernel picks its own summation order and FMA use, so a hand-written 3×3 product is not bitwise equal to it | `StorePitchAndAzimuth`, `Calculate_MeshOrientation_NoSweepPitchTwist` | strict mode on host calls the same BLAS (or the L0 shows a fixed loop order that matches OpenBLAS on this CPU, recorded with the OpenBLAS version). Fast mode: an inline 3×3 product, class R1 (≤1e-15 relative on unit-norm DCMs). **Decision Q4** | S4 `l0_orient_gemm` |
| 7 | `matmul` on mixed kinds: `force(ReKi) × Orientation(R8Ki)` promotes to R8 and stores to ReKi. Identical in a double build, different rounding in a single-precision build | `SetOutputsFromBEMT:4348-4354`, `SetOutputsFromFVW:4474-4478`, buoyancy `:2778-2779`, added mass `:3131-3188`, nacelle drag `:8465-8470` | C++ does the products in `double`, then casts to `ReKi` | S5 `l0_bemt_out_sp` (SP build only) |
| 8 | `dot_product(m%DisturbedInflow(ReKi), x_hat_disk(R8Ki))`: mixed kind | `SetDisturbedInflow:3395` (Skew_Mod orthogonal) | as #7 | S2 `l0_disturbed_skew` |
| 9 | Accumulate vs overwrite on `y%BladeLoad`: `SetOutputsFromBEMT`/`FVW` **overwrite**, then `RotCalcAddedMassInertiaLoads` **adds** `BlFI+BlFA`/`BlMA` (`:3159-3165`). The nacelle load is zeroed at `:2486-2487`, set by buoyancy, then **added to** by nacelle drag (`:8465-8466`). `TwrInflArray` adds to `Inflow` (`:6134`) | as listed | keep the order: overwrite → buoyancy → drag → added mass → tail fin (`RotCalcOutput:2462-2511`). Fusing must not reorder (§8) | S5 `l0_rotout_order` (MHK + NacelleDrag on), S6 `l0_mhk_accum` |
| 10 | Branches that change the data flow: `Wake_Mod` (0/1/3 (FVW); `RotCavtCrit` returns for 0), `TwrPotent` (0/1/2 Bak), `TwrShadow` (0/1 Powles/2 Eames), `hasGSMod`/`GSPotent`/`GSShadow`, `Skew_Mod` (orthogonal projection), `SectAvg`, `AeroProjMod` (1 NoSweepPitchTwist / 2 polar / 3 lifting line), `BEM_Mod` (2D vs other in `SetOutputsFromBEMT`), `MHK` (0/1/2) × `CompSeaSt` (WaveField instead of IfW), `TwrAero`, `NacelleDrag`, `TFinAero`, `CavitCheck`, `CompAA` | `:3375`, `:3385`, `:3390`, `:3346`, `:3597`, `:4345`, `:2160`, `:2490`, `:2502` | every value in the L0 matrix (R2) | per S#: `l0_<s>_branches` |
| 11 | MHK z offset: wind positions get `PosOffset = [0,0,WtrDpth]` for IfW but **not** for WaveField; buoyancy uses `MSL2SWL` | `:2154-2158`, `:2160` | pass the offset in the contract, test both MHK types | S1 `l0_wind_mhk` |
| 12 | Optional arguments: `AD_CalcOutput(NeedWriteOutput)`, `RotCalcOutput(NeedWriteOutput)` (always `.false.` from `AD_CalcOutput`), `Calculate_MeshOrientation_*(…, ErrStat=, ErrMsg=)`, `Calculate_MeshOrientation_Rel2Hub(elemPosRelToHub_save=, elemPosRotorProj_save=)`, `present(cant/twist/toe)` (`:4096-4098`), overlay `ofkSkipWake`/`ofkStep` | | keep every optional and its `present()` semantics in the shim | per S#: `l0_<s>_optional` |
| 13 | Aliasing between `u`, `m` and `Inflow`: `AD_CalcWind(utimes(i), uInterp, …, m, …, m%Inflow(1))` passes `m` and its own component `m%Inflow(1)` as two dummies, both `intent(inout)` (`:1996`, `:2365`). That is legal only because `AD_CalcWind` never touches `m%Inflow` through `m`; a C++ port that keeps a handle on `m` must also never touch it. `SetInputs(…, InflowInterp%RotInflow(iR), …, m%rotors(iR))` is clean | `:1977`, `:1996`, `:2365`, `FAST_Funcs.f90:1086` | the shim takes the inflow as an explicit output buffer | S1 `l0_wind_alias` |
| 14 | Temporaries on every IfW call: `real(u%…%TranslationDisp + u%…%Position, ReKi)` builds a 3×n temporary per mesh per call (R8Ki → ReKi rounding of the **sum**), and `NoAcc` is an unallocated allocatable | `:2164-2256`, `:2302`, `:2309` | the packed position array must round the R8 sum to ReKi exactly like this (sum in R8, then cast) | S1 `l0_wind_pos_round` |
| 15 | Rotor loops: `AD_CalcWind` loops rotors with one running `StartNode`, then the GS from rotor 1 only (comment `:2088-2089`). `StartNode` is meaningful only for the OpenFOAM/external-wind path | `:2083-2091` | keep `StartNode` arithmetic (it is an `intent(inout)` of the public `AD_CalcWind_Rotor`) | S1 `l0_wind_multirotor` (`ad_QuadRotor_OLAF` inputs) |
| 16 | Dead-looking but read: `m%Inflow(1)` after `AD_UpdateStates` is read by `AD_CalcConstrStateResidual` (`:3230`) without a new `AD_CalcWind`. No caller outside AeroDyn on the pin, but it is `public` | `:3230` | D1 must keep `m%Inflow(1)` valid when that API could be called next: compute it lazily, or keep the last `:1996` pass (the i = 1 pass, at `t`) | S1 `l0_wind_constr_resid` |
| 17 | `InflowInterp` is the wind at `utimes(1)` for both BEMT time levels (D4) | `:1983`, `:2000` | reproduce, do not fix | S4 `l0_setinputs_inflowinterp` |
| 18 | Sentinels and guards: `HUGE(min_dist)` start of the nearest search (`:6338`, `:6473`, `:6948`, `:7093`), `m%GSClrnc = HUGE(1.0_ReKi)` (`:6676`), `EqualRealNos(denom, 0)` guards (`:3608`, `:3619`, `:3649`, `:6005`, `:6401`, …), `TwrClrnc` sign convention | as listed | same sentinel values. `EqualRealNos` is the NWTC tolerance test, not `==` | S2 `l0_twr_guards`, S3 `l0_gs_guards` |
| 19 | Tower strike: `TwrInfl` turns `FirstWarn_TowerStrike` into a **fatal** error (`:6067`); `TwrInflArray` starts with it `.false.` so it never fires (`:6117`). `getLocalTowerProps` prints a warning with `WrScr` (`:6267`) | | the kernel returns a per-point flag; the host raises the error or warning, in point order | S2 `l0_twr_strike` |
| 20 | `NWTC_VerboseLevel` prints inside the nearest-point search (`:6498`, `:7122`) | | host-side, after the kernel | — (no numeric effect) |
| 21 | Library calls inside the per-node loops: `EulerExtract`/`EulerConstruct` (NWTC_Num), `LAPACK_gemm`, `MPi2Pi`, `Transfer_Point_to_Line2` (ModMesh, buoyancy `:2864`, `:2959`), `AFI_ComputeAirfoilCoefs` + `UA_CalcOutput` per node (`SetOutputsFromFVW:4417-4445`, `TFin_CalcOutput:5815`) | | NWTC pure math may be re-implemented as device helpers with its own L0 (class B on host); ModMesh, AFI and UA stay host calls (decision #14). This keeps buoyancy and `SetOutputsFromFVW` on host (L4) | S4 `l0_euler_extract` |
| 22 | Allocation inside the step: `SetSectAvgInflow` allocates and frees `SectPos/SectVel/SectWgt` on every call (`:3445-3448`, `:3532-3535`), `SetInputsForFVW` allocates `thetaBladeNds` (`:4167`), `AD_UpdateStates` copies `u(1)` with `MESH_NEWCOPY` (D3) | | the port allocates once per instance (P6) | P6 check, no L0 |
| 22b | `MeshType%Position` is a Fortran **pointer** (`ModMesh_Types.f90:122`): sibling meshes share it. A shim that packs `Position` reads through the pointer; it must never cache it by address across calls | ModMesh | pack by value every call (or content-validate, option (b) in §6) | S1 `l0_wind_sibling_mesh` |
| 23 | Comments that call r-tests sensitive: `:1975` ("inefficient since the previous input value resides at m%Inflow(2)"); `:1988` (BEMT_u order differs from the glue); `AD_CalcWind` GS comment `:2088` | | read before changing call counts (S1) | — |

## 10. Split into sub-units

Six sub-units, 378–892 lines each, 3767 in total. Every routine of §1 is in exactly one. Contracts are the pin signatures (all private to module `AeroDyn` except where marked public), so each port is a shim inside the overlay plus, for S2–S6, a C++ file under `src/modules/kokkos/src/<sub-unit>/`.

| ID | Sub-unit (tests/ dir) | Pin routines (lines) | Lines | Contract boundary (what it reads → writes) | Class per output | Depends on | Pin lines touched in the overlay |
|---|---|---|---|---|---|---|---|
| S1 | `ad-wind` | `AD_UpdateStates` 1942-2054, `AD_CalcWind` 2056-2128, `AD_CalcWind_Rotor` 2130-2269 (**public**), `AD_CalcWind_GS` 2271-2322 (**public**) | 378 | `u` meshes, `p%FlowField` → `m%Inflow(:)`; call structure of the step | B (removal of unread work, non-allocating copies) | 4b phase 2 merged | `:1975-2048`, `:2083-2121` (**overlaps 4b**) |
| S2 | `tower-influence` | `SetDisturbedInflow` 3358-3400, `CheckTwrInfl`, `TwrInfl`, `TwrInflArray`, `CalculateTowerInfluence`, `getLocalTowerProps`, `TwrInfl_NearestLine2Element`, `TwrInfl_NearestPoint` 5981-6556 | 598 | tower mesh + params + points → `m%DisturbedInflow`, `m%TwrClrnc`, `Inflow` (accumulate) | B (host), ≤1e-12 CUDA | — | `:3358-3400`, `:5981-6556` |
| S3 | `gs-influence` | `CheckGSInfl`, `GSInfl`, `CalculateGSInfluence`, `getLocalGSProps`, `GSInfl_NearestLine2Element`, `GSInfl_NearestPoint` 6562-7192, `ADGS_CalcOutput` 5922-5978 | 663 | GS members + `GSInflow` → `m%DisturbedInflow` (adds), `m%GSClrnc`, `y%GSLoad` | B | S2 (shares the kernel pattern and `SetDisturbedInflow`'s call site) | `:5922-5978`, `:6562-7192` |
| S4 | `bemt-inputs` | `SetInputs` 3323-3354, `SetSectAvgInflow` 3404-3542, `SetInputsForBEMT` 3548-3865, `DiskAvgValues`, `StorePitchAndAzimuth`, `TwistToeCant_FromLocalPolar`, `Calculate_MeshOrientation_{Rel2Hub,NoSweepPitchTwist,LiftingLine}` 3867-4141, `SetInputsForFVW` 4144-4247, `SetInputsForAA` 4250-4282 | 892 | meshes, `m%DisturbedInflow` → `m%BEMT_u(indx)` (all fields), `m%orientationAnnulus`, `m%FVW_u(i)`, `m%AA_u` | B (strict), R1 for the 3×3 products in fast (Q4) | S2 (calls it), S1 for the SectAvg IfW batching | `:3323-3354`, `:3404-4282` (**overlaps 4b** in `SetInputsForFVW` `:4144-4247`) |
| S5 | `rotor-outputs` | `AD_CalcOutput` 2329-2407, `RotCalcOutput` 2409-2522, `RotCavtCrit` 2617-2669, `SetOutputsFromBEMT` 4285-4360, `SetOutputsFromFVW` 4365-4509, `TFin_CalcOutput` 5749-5855, `ADTwr_CalcOutput` 5859-5919, `RotCalcNacelleDrag` 8401-8476 | 711 | `m%BEMT_y`, FVW outputs, meshes → `y%rotors(:)` loads, `m` output misc | B | S4 (`orientationAnnulus`) | `:2329-2669`, `:4285-4509`, `:5749-5919`, `:8401-8476` |
| S6 | `mhk-loads` | `RotCalcBuoyantLoads` 2672-3083, `RotCalcAddedMassInertiaLoads` 3086-3198 | 525 | meshes, buoyancy/added-mass params → `y%{Blade,Tower,Hub,Nacelle}Load` (accumulate), misc | B | S5 (call order inside `RotCalcOutput`) | `:2672-3198` |

**Parallelism (who can work at the same time without touching the same lines):** S2, S3, S5, S6 have disjoint line ranges and can run in parallel. S4 calls S2's routine but does not edit its lines, so it can run in parallel once S2's shim signature is fixed. S1 and the `SetInputsForFVW` part of S4 overlap unit 4b: they wait for 4b phase 2 to merge (§11). The CMake list is one shared line range: every C++ sub-unit appends one block in `ofk_kernels.cmake` through the owner (§11).

**Order** (by measured gain and risk; §2): 
1. **S1 `ad-wind`** (Fortran, B): largest measured saving (§2.3: 0.8–26%), plus non-allocating copies (1.0–3.7%), lowest risk. Waits only for 4b phase 2 to merge. Card: `tests/ad-wind/unit.md`.
2. **S2 `tower-influence`** (first Kokkos sub-unit, host space): 2.0–3.6% on BEM cases, 3.9–4.8% on OLAF, plus the per-call OpenMP overhead (2.6% AWT, 2.0% OLAF 8 threads). It is the only device candidate (phase 2). Card: `tests/tower-influence/unit.md`.
3. **S4 `bemt-inputs`**: orientation 1.4–5.6% (EulerExtract + 3×3 dgemm), SectAvg batching F-A5 (8.3% on AWT). Needs Q4.
4. **S3 `gs-influence`**: 6.9% but only on GS cases.
5. **S6 `mhk-loads`**: 6.1% on MHK, but 5.7 points of it are the ModMesh mapping (not ours); the node loops are < 0.5%.
6. **S5 `rotor-outputs`**: < 0.5% everywhere; port last, only for device residency.
S2, S3, S5 and S6 can run in parallel (disjoint lines). S1 and the `SetInputsForFVW` part of S4 serialize behind 4b.

## 11. Ownership of `AeroDyn.f90` (overlay) and the Kokkos CMake list; merge protocol

This lane (aerodyn-step) owns two shared files from the first aerodyn-step port on:
- the overlay `src/modules/aerodyn/src/AeroDyn.f90` (today 12 `#ifdef OPENFAST_KOKKOS` blocks, 167 lines, all from unit 4b, §1);
- the Kokkos build list: `src/modules/kokkos/ofk_kernels.cmake` (the `add_library(ofk_kernels …)` source list `:25-37`, the strict/fast source sets `:56-57`, per-file flags `:89-91`) and `src/modules/kokkos/CMakeLists.txt` (the header map of `src/<unit>/`).

**Who edits.** Only the owner commits to these files. Another lane (unit 4b phase 2, InflowWind on device, BEMT, …) never edits them directly. It hands in a change request, and the owner applies it in a single commit that cites the request.

**What a change request contains** (file `notes/merge-requests/<date>-<lane>-<what>.md`, or a section in the requesting unit's card):
1. a unified diff against the owner's current `HEAD` of the file. For `AeroDyn.f90`, every changed line sits inside an `#ifdef OPENFAST_KOKKOS … #else <pin text> #endif` block, so `-UOPENFAST_KOKKOS` still preprocesses to the pin (A2);
2. the pin anchor of each block (`AeroDyn.f90:<line>` on `12fa3fc`) and the routine it lives in;
3. the requesting unit's L0 executables and the A2/A5 commands it already ran;
4. for the CMake list: the new source files, with their strict/fast flag sets (`OFK_STRICT_SOURCES`/`OFK_FAST_SOURCES`, or a `set_source_files_properties` line). A unit adds its own `src/<unit>/` directory. It never edits another unit's lines.

**Granularity rule for `AeroDyn.f90`.** One block per call site or per routine body. No block may span two routines, and new routines go **after** the pin routine they serve, as unit 4b did after `:4247`. Each sub-unit (§10) has its own line ranges, so two lanes touch the same pin lines only where the table in §10 says so. The known overlaps are with 4b, in `AD_UpdateStates` `:1975-2036`, `AD_CalcWind` `:2056-2121` and `SetInputsForFVW` `:4144-4247`.

**What the owner re-runs on every merge** (the merge commit is blocked until all pass; one job, `ofk-aerodyn-step-merge`):
| Check | Command | Why |
|---|---|---|
| A2 | `tests/circulation-solve/a2.sh` (preprocess `AeroDyn.f90` without `OPENFAST_KOKKOS` and diff against the pin) | the OFF path is still the pin, byte for byte |
| A5 | `tests/overlay/a5.sh ov-pin <off-tree>` | the OFF build has the same `.mod` files, flags and `_MOD_` symbol list |
| A1 | `nm` `_MOD_` list of `libaerodynlib.a`, pin vs ON | nothing disappears |
| L0 of every unit with a block in the file | today `tests/wake-wind/l0_ww.sh`, plus each aerodyn-step sub-unit's `l0_*` | a merge must not break another unit's contract |
| L0 of every unit whose sources are in `ofk_kernels` | `ctest -L ofk` (or the per-unit executables) on the omp tree, and the CUDA tree builds | the CMake list only adds: no flag change leaks into another unit |
| R6 subset | `ctest -R 'ad_\|5MW_Land_DLL_WTurb\|MHK_RM1\|OLAF'` with `OMP_NUM_THREADS=1`, strict mode | the AD step is on every path |

**Conflict rule.** If two requests touch the same pin lines (for example 4b phase 2 and sub-unit S1 below, both in `AD_UpdateStates` `:1975-2003`), they are merged one at a time, 4b first, because it is already in flight. The second request is rebased on the merged file and re-runs its own L0 and A2.

## 12. Decision points

- **Q1. Placement.** Accept that the AeroDyn step runs on the Kokkos **host** execution space when ported, with a device path only for tower influence on the OLAF wind points, and only once IfW is device-resident? *Recommendation: yes.* No routine passes L1 on blade or tower nodes (§5).
- **Q2. What to port first.** Start with S1 (`ad-wind`), pure Fortran, class B, before any C++. S2 (`tower-influence`) follows as the first Kokkos sub-unit, and S3–S6 wait until BEMT/UA residency is on the roadmap? *Recommendation: yes.* S1 and S2 are where the measured AeroDyn-owned time is (§2). S3–S6 are each < 0.5% of wall on the measured cases.
- **Q3. Data access.** Flat pack per call (option (a)), plus a content-validated parameter cache only where parameters are large (option (b) for the tower tables in S2), rather than waiting for the registry retarget? *Recommendation: yes* (§6).
- **Q4. `LAPACK_gemm` 3×3 products in strict mode** (audit #6). Option (i): strict keeps calling BLAS on host, so strict cannot run on the device. Option (ii): strict uses a fixed-order inline product, and the class-B claim against the pin is replaced by "B against the pin built with reference BLAS" plus R1 against OpenBLAS. *Recommendation: (i) for now.* S4 is not a device candidate before phase 2.
- **Q5. Ownership.** This lane owns the `AeroDyn.f90` overlay and the Kokkos CMake list from now on. Unit 4b phase 2 merges first, and its later changes come in as change requests (§11)? *Recommendation: yes.*
- **Q6. D1 strictness.** Should S1 also drop the last `:1996` wind pass (the i = 1 pass at `t`), which only the public but never-called `AD_CalcConstrStateResidual` could read (audit #16)? *Recommendation: keep it.* That gives 2 wind calls per `AD_UpdateStates` instead of 1, and the API stays bitwise for every caller. Revisit if the glue ever calls the residual.
- **Q7. The MHK glue case under the sampler.** `MHK_RM1_Fixed` crashed under wsamp, inside libgcc's unwinder while unwinding through `matmul_r8_avx512f` (§2.1). It ran normally without the sampler (gprof run). Accept `ad_MHK_RM1_Fixed` (driver, with SeaState) as the MHK profile? *Recommendation: yes.* The driver case exercises the same buoyancy and added-mass code.

## 13. Reproduce

| What | Command | Output |
|---|---|---|
| Inventory | `scripts/kernel-inventory.py deps/openfast/modules/aerodyn/src/AeroDyn.f90 --md --min-lines 3 --wake-re '\b(NumBlNds\|NumTwrNds\|NumNodes\|nNodes\|NumBlades\|numBl\w*\|size\(\s*\w+(%\w+)*\s*,\s*[12]\s*\)\|SectAvgNPoints\|NumElements\|nWindPoints\|Nnodes\|NumJoints\|NumMembers\|MaxBlNds\|Nodes)'` | table (§1) |
| Literals, OpenMP | `scripts/literal-kinds.py deps/openfast/modules/aerodyn/src/AeroDyn.f90`; `grep -nE '^\s*!(\$)?OMP' …/AeroDyn.f90` | audit #1, #2 |
| gprof tree | `OFK_JOBS=6 OFK_TARGETS="openfast aerodyn_driver regression_test_controllers" tools/openfast-build.sh pin opt/build/ov6-ads-pg -DCMAKE_Fortran_FLAGS=-pg -DCMAKE_C_FLAGS=-pg -DCMAKE_CXX_FLAGS=-pg -DCMAKE_EXE_LINKER_FLAGS=-pg -DCMAKE_SHARED_LINKER_FLAGS=-pg` | `opt/build/ov6-ads-pg` |
| Cases | `scripts/aerodyn-step/setup_cases.sh opt/build/ov6-ads-cases opt/build/ov6-ads-pg` (r-test copies; `ad_5MW_GSPotent` TMax 120 s, `ad_MHK_RM1_Fixed` TMax 600 s; DISCON from the -pg tree) | `opt/build/ov6-ads-cases` |
| Sampler | `gcc -O2 -fPIC -shared -o opt/build/ov6-ads-prof/libwsamp.so scripts/wsamp/wsamp.c -lrt` | |
| Profile + call counts | `sbatch -J ofk-aerodyn-step-prof scripts/aerodyn-step/prof.sbatch all` (job 2713668) | `opt/build/ov6-ads-prof/run-2713668/<case>.{rel1,rel8,pg}/` (`ad_report.txt`, `flat.txt`, `graph.txt`) |
| Report | `scripts/aerodyn-step/ad_report.py <run>/<case>.rel1/prof 1000 [--csv label]`; `scripts/aerodyn-step/calls.py <run>` (gprof call counts per step) | §2 tables |

## 14. Resume (budget reached)
- Job 2713710 was still in its gprof stage at hand-back: exact call counts on the `-pg` pin tree `ov6-ads-pg` for all six cases (including `MHK_RM1_Fixed` glue without the sampler). When it ends, run `scripts/aerodyn-step/calls.py opt/build/ov6-ads-prof/run-2713710`. Then confirm the static counts in §1/§2.3: `AD_CalcWind` = size(u)+2 per US + 1 per CO, `SetInputs` = 3, and `AD_CalcOutput` per glue step (1 + `NumCrctn` assumed). Add the table as §2.5.
- Sampler overhead check: `glue5mw.rel1-nosamp` in the same job (19.6 s sampled).
- Not done: a per-call microbenchmark of the flat pack (§6 uses an estimate), and the gprof-based split of `SetInputsForBEMT`/`DiskAvgValues` (inlined at -O3).

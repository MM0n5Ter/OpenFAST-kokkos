# OLAF, the rest: placement, sub-units, audit (unit `olaf-rest`)

Drafted 2026-12-20 from a read of `deps/openfast` @ `12fa3fc`; every `file:line` without a prefix path is on that pin, in `modules/aerodyn/src/`. Structure of [olaf-convection-placement.md](olaf-convection-placement.md). Card: [tests/olaf-rest/unit.md](../tests/olaf-rest/unit.md).

Scope set by the user: port everything of OLAF that is still Fortran (decision #2: porting, not speed; no profiling). Glue, setup and I/O are **plain C++, no Kokkos**, serial host code (user, 2026-12-13); calls into other modules (UnsteadyAero, AirfoilInfo, ModMesh, NWTC parsing and VTK helpers, LAPACK) stay calls to Fortran (#14); Fortran owns the registry types, C++ uses the generated views (#17). Class B everywhere.

## 0. Summary

**Findings that shape the work:**
1. **Under #17, everything that allocates, copies, destroys or interpolates a registry object stays Fortran, so the C++ reaches it through `bind(C)` thunks** (the `ad-glue` pattern, [tests/ad-glue/unit.md](../tests/ad-glue/unit.md)). For the per-step glue this is a short list (about 25 thunks for S1). For setup (`FVW_Init` and helpers, ~900 lines) and the input file (~500 lines) most statements *are* allocations, `AllocAry`, `Copy*`/`MOVE_ALLOC` or NWTC `ReadVar*` calls: the C++ there would be a sequence of thunk calls with little logic of its own. They are ported last (S6, S7), after the per-step code.
2. **The per-step glue has state the C++ must not hold, and pin quirks to keep.** `FVW_CalcOutput` keeps three `logical, save` notice flags (`FVW.f90:1490-1492`), shared by every FVW instance of the process (FAST.Farm runs several). A C++ copy would be non-const static state (A6) and would also split the flags between the two glue paths of one binary. They stay in a Fortran thunk. Also kept as on the pin: `FakeGroundEffect` and `UA_SetGammaDyn` get `FVW_UpdateStates`' own `ErrStat/ErrMsg` and reset them (`FVW.f90:739, 750`; audit G3, G4); `z_out` of `FVW_CalcConstrStateResidual` is `intent(out)`, so its allocatable parts are freed on entry: the C++ must reach that routine through the Fortran entry (G5).
3. **Two wake-sized loops are still Fortran** and are not glue: the convecting-point pack and the induced-velocity unpack of `WakeInducedVelocities` (`FVW_Subs.f90:1416-1481`, every wake step, ×4 with RK4). They go with the other packers in S3, in the Kokkos host space like the wind-point pack K7 of `wake-convection` (decision Q2).
4. **Branches no r-test reaches** (each needs a modified deck in the in-binary A/B, §1.3): RK4, overcycling in an AeroDyn-driver deck, `DStallOnWake`, `Induction = F`, `InductionAtCP = F`, re-evaluation at the same `t` (glue correction step only), source panels (only the 4b `srcpnl` variant), grid outputs on several grids.

| Sub-unit | Routines (pin) | Lines | Per step? | Decision | Order |
|---|---|---|---|---|---|
| **S1 `fvw-step-glue`** | `FVW_UpdateStates` (`FVW.f90:567-796`), `FVW_CalcConstrStateResidual` (`:1353-1422`), `CalcOutputForAD` (`:1426-1469`), `FVW_CalcOutput` (`:1472-1547`), `CalculateInputsAndOtherStatesForUA` (`:1725-1780`), `UA_UpdateState_Wrapper` (`:1783-1827`), `UA_SetGammaDyn` (`:1831-1871`) | 560 | yes | **plain C++** on the views; every call to a non-glue routine through a thunk; `OFK_FVWG=fortran` selects the pin's body | **1** |
| S2 `fvw-step-host` | `Wings_Panelling` (`FVW_Wings.f90:129-237`), `Map_LL_NW` (`FVW_Subs.f90:191-254`), `Map_NW_FW` (`:257-322`), `PlaceTipRoot`, `GammaTrailed`, `CurvilinearDist` (`FVW_VortexTools.f90:102-185`), `DistributeRequestedWind_LL` (`FVW_Subs.f90:642-665`), `interpextrap_cp2node` (`FVW_VortexTools.f90:528-552`), `AlphaVrel_Generic` (`FVW_Subs.f90:1785-1804`), `FVW_AeroOuts` (`:1719-1782`, called by AeroDyn `AeroDyn.f90:4417`), `Wings_ComputeCirculation` (`FVW_Wings.f90:241-309`), the Fortran left in `Wings_ComputeCirculationPolarData` (`:314-524`) and `CirculationFromPolarData` (`:529-595`), `PackLiftingLinePoints`/`UnPackLiftingLineVelocities` (`FVW_Subs.f90:1601-1654`) | 850 | yes, O(nSpan) | plain C++, serial, `-ffp-contract=off` | 2 |
| S3 `fvw-wake-pack` | `PackConvectingPoints`/`UnPackInducedVelocity` (`FVW_Subs.f90:1416-1481`), `CountCPs`, `CountSegments` (`:860-910`), `PackPanelsToSegments` (`:913-1005`), `LatticeToSegments`, `LatticeToPoints*`, `VecToLattice*`, `FlattenValues`, `DeflateValues`, `SegmentsToPart` (`FVW_VortexTools.f90:189-451`), `SegmentsToPartWrap` (`FVW_Subs.f90:1188-1232`), `DistributeRequestedWind_Grid`/`_Panels` (`:699-768`), the pack/unpack of `InducedVelocitiesAll_OnGrid_Calc` (`:1133-1185`) | 700 | yes, wake-sized | **Kokkos host space** (as K7; Q2) | 3 |
| S4 `fvw-vtk` | `WriteVTKOutputs` (`FVW.f90:1551-1646`), `WrVTK_FVW`, `WrVTK_FVW_Grid`, `WrVTK_Panels`, `WrVTK_Segments`, `WrVTK_Lattice`, `LatticeToPanlConnectivity` (`FVW_IO.f90:501-831`), `curl_regular_grid` (`FVW_VortexTools.f90:2123-2278`) | 560 | at `DTvtk` | plain C++; the NWTC `vtk_*` writers stay Fortran calls, so the file bytes are the library's (A4) | 4 |
| S5 `fvw-srcpnl` | `srcPnl_init`, `_geometry`, `_build_mat`, `_ExtVelocities_OnPanels`, `_solve`, `_calcOutput`, `linalg_*` (`FVW_Subs.f90:1816-2222`) | 400 | init + every `nSrcPnlUpdate` | plain C++; LAPACK stays a call | 5 |
| S6 `fvw-init-end` | `FVW_Init` (`FVW.f90:40-180`), `FVW_InitMiscVars`, `FVW_InitConstraint`, `FVW_Init_U_Y`, `FVW_SetRootName`, `FVW_SetParametersFromInputs`, `FVW_SetParametersFromInputFile` (`:183-494`), `FVW_FinalWrite`, `FVW_End` (`:497-561`), `UA_Init_Wrapper` (`:1653-1719`), `FVW_InitStates`, `FVW_InitMiscVarsPostParam` (`FVW_Subs.f90:772-857`), `FVW_InitRegularization` (`:1008-1130`), `Wings_Panelling_Init`, `Meshing` (`FVW_Wings.f90:17-126`), `ReadAndInterpGamma`, `interpolation_array` (`FVW_Subs.f90:66-181`), `find_equal_points` (`FVW_VortexTools.f90:486-525`) | 1100 | once | plain C++; allocations through thunks (finding 1) | 6 |
| S7 `fvw-input` | `FVW_ReadInputFile`, `Check`, `Get_DTvtk`, `ReadGridOut`, `ResolveGridAxis` (`FVW_IO.f90:12-499`) | 490 | once | plain C++; NWTC parsing stays Fortran calls; screen text compared byte for byte | 7 |
| not ported | `DEV_VERSION`/`OLAF_PROFILING` code (compile-time `.False.`, `FVW_Subs.f90:60-61`): `have_nan`, `print_x_NW_FW`, `find_nan_*`, `print_mean_*`, `tic`/`toc`/`pretty_time`, `print_tree*`; no caller: `Output_Gamma` (`FVW_Subs.f90:92`), `EllipsoidPanels` (`FVW_VortexTools.f90:2281`); `FVW_Tests.f90` (unit-test module, not in a production path) | — | — | stay as on the pin | — |
| separate kernel unit | segment treecode `grow_tree_segment*`, `cut_tree_segment_parallel`, `ui_tree_segment*` (`VelocityMethod=4`, `FVW_VortexTools.f90:947-1306, 1450-1985`; deferred by unit `treecode`); `ui_quad_n1`, `ui_quad_src_nn`, `ui_quad_src_11` (`FVW_BiotSavart.f90:513-712`) | 1100 | wake-sized | Kokkos (a kernel unit, not glue) | after S7 |

Already ported (overlay `src/modules/aerodyn/src/`, `ofk_*` blocks): `ui_seg`, `ui_part_nograd` (unit `biotsavart-direct`, overlay `FVW_BiotSavart.f90:135-450`); the induced-velocity driver and lattice sources (`induced-velocities`, overlay `FVW_Subs.f90:1408-1560`, `ofk_iv_*`); the particle treecode (`treecode`, `ofk_tc_*`); the circulation iteration (`circulation-solve`, overlay `FVW_Wings.f90:473-539, 673-690`, `ofk_cs_*`); wake-wind slices (`wake-wind`, `ofk_ww_slices`, overlay `FVW_Subs.f90:762`); K1–K7 of `wake-convection` (overlay `FVW.f90:864-1420`, `FVW_Subs.f90:438, 704, 844, 2063`, `ofk_wc_*`). Released by `FVW_Kokkos_Release` (overlay `FVW_Subs.f90:1553`). Not in the overlay yet: `FVW_IO.f90`, `FVW_VortexTools.f90`.

## 1. Anatomy

`FVW_UpdateStates` per aero step: see [olaf-convection-placement.md §1](olaf-convection-placement.md#1-anatomy-who-calls-the-convection-and-how-often). The calls S1 makes, with the sub-unit that owns each callee:

```
AD_UpdateStates → FVW_UpdateStates(t,n,u(:),utimes,…,AFInfo,m)     FVW.f90:567      S1
 ├─ FVW_CopyInput(u(2)→uInterp), FVW_Input_ExtrapInterp(t)         :629-630          registry (Fortran)
 ├─ Wings_Panelling ×2, Map_LL_NW ×3–4, Map_NW_FW ×3–4              :631-743          S2
 ├─ [UA] CalculateInputsAndOtherStatesForUA ×2                     :637, :735        S1 (→ LiftingLineInducedVelocities: units 2/3, S2)
 ├─ [wake step] DistributeRequestedWind_NWFW, Euler1/RK4, PropagateWake (+x1), copies  wake-convection
 ├─ [overcycling] FVW_ContStates_Interp                            :706              wake-convection
 ├─ z_guess = copy of z%W(:)%Gamma_LL; FVW_CalcConstrStateResidual :723-727          S1
 │    ├─ DistributeRequestedWind_LL, Wings_ComputeCirculation     :1378, :1390       S2 (circulation-solve inside)
 │    └─ [SrcPnl, every nSrcPnlUpdate] Map_LL_NW, srcPnl_*        :1393-1414         S5
 ├─ [UA] UA_UpdateState_Wrapper → UA_UpdateStates per node        :736, :1810        S1 → UnsteadyAero
 │   [DStallOnWake] UA_SetGammaDyn → UA_CalcOutput per node        :739, :1859        S1 → UnsteadyAero
 ├─ FakeGroundEffect, SetRequestedWindPoints                        :750-753          wake-convection
AD_CalcOutput → FVW_CalcOutput(t,u(1),…)                             :1472             S1
 ├─ CalcOutputForAD → Wings_Panelling, LiftingLineInducedVelocities :1426              S1, S2, units 2/3
 ├─ [SrcPnl] srcPnl_calcOutput                                       :1514             S5
 ├─ milestone notices (save flags, Num2LStr, WrScr)                  :1518-1534        S1 → thunk (G1)
 └─ WriteVTKOutputs                                                  :1537-1542        S4
```

### 1.1 Calls per step

| Routine | Per aero step | Per wake step | Notes |
|---|---|---|---|
| `FVW_UpdateStates` | 1 | — | ×(1+NumCrctn) with glue corrections (re-evaluation at the same `t`) |
| `FVW_CalcConstrStateResidual` | 1 | — | |
| `CalculateInputsAndOtherStatesForUA` | 2 (UA on) | — | each one calls `LiftingLineInducedVelocities` (units 2/3) |
| `UA_UpdateState_Wrapper` | 1 (UA on) | — | `nWings·(nSpan+1)` `UA_UpdateStates` calls |
| `UA_SetGammaDyn` | 1 (UA and `DStallOnWake`, not prescribed) | — | |
| `FVW_CalcOutput`, `CalcOutputForAD` | 1 per AD `CalcOutput` call (1–2 per step in the driver, more in the glue) | — | |
| `Wings_Panelling` | 3 | — | S2 |
| `Map_LL_NW`, `Map_NW_FW` | 3 (+1 DStallOnWake, +1 SrcPnl) | — | S2 |

### 1.2 Options read by S1, defaults

`IntMethod` (`FVW_IO.f90:38`, default Euler; anything but {5, 1} is rejected at `:191`, so the `Invalid time integration method` branch `FVW.f90:661` is dead); `DTfvw` default `DTaero` (`:39`); `Induction`, `InductionAtCP`, `WakeAtTE` default `.true.`, `DStallOnWake` default `.false.` (`FVW_Registry.txt:144-147`), set only from the advanced-options block (`FVW_IO.f90:129-170`); `UA_Flag` from AeroDyn's `UA_Mod > 0`; `p%SrcPnl%n` from the source-panel file; `nGridOut`, `WrVTK`, `DTvtk`.

### 1.3 Coverage of S1's branches

| Branch | Deck (r-test or modified) |
|---|---|
| Euler, no UA, VTK, one grid | `ad_BAR_OLAF`, `ad_Sphere_OLAF` |
| UA on (`UA_Mod=3`) | `ad_Kite_OLAF`; glue `5MW_Land_QuadRotor_DLL_WSt_OLAF` |
| Overcycling (`DTfvw > DTaero`) | glue `5MW_Land_QuadRotor_DLL_WSt_OLAF` (DT 0.025, DTfvw 0.05), `5MW_MRSemi_DLL_WSt_WavesIrr`; **modified**: `ad_BAR_OLAF` with `DTfvw = 2·DT` |
| Re-evaluation at the same `t` (`|t-OldWakeTime| < DTaero/4`) | glue with `NumCrctn = 1` (`5MW_Land_QuadRotor_DLL_WSt_OLAF`) |
| RK4 | **modified** `ad_BAR_OLAF` `IntMethod = 1` |
| `DStallOnWake` | **modified** `ad_Kite_OLAF` + `True DStallOnWake` |
| `Induction = F` / `InductionAtCP = F` | **modified** `ad_BAR_OLAF` + advanced option |
| Prescribed circulation | `ad_HelicalWakeInf_OLAF` |
| Source panels (`SrcPnl%n > 0`, `iStep < 3` and `mod`) | 4b variant `srcpnl` (`tests/wake-wind/l0_ww.sh`) |
| Several grids, grid windows | 4b variants `g2`, `gedge`, `gend` |
| Multiple rotors (`size(u%rotors) > 1` warning only with `VTKCoord` 2/3) | `ad_QuadRotor_OLAF` |
| Far wake alive | 4b variant `fwlive` |
| Milestone notices (full wake, NW full, free NW full) | `ad_B1n2_OLAF` (no FW), `fwlive`, `frozen` deck of `wake-convection` |

## 2. Sizes

S1 touches only O(nWings·nSpan) data itself (copies of `Gamma_LL`, `Vind_LL`, UA inputs); the wake-sized work is in its callees. Per-step S1 work: `nWings·(nSpan+1)` UA nodes, `nWings·nSpan` circulation copies. Realistic: 3 × 50 → 153 UA nodes per call. S3: N wake markers as in olaf-convection-placement §2 (13k–100k).

## 3. Placement (L1–L4) and shapes

- **S1, S2, S4–S7: HOST, plain C++, serial.** O(nSpan) or once, or I/O (L4); no Kokkos (user, 2026-12-13). The script's hints (`GLUE`/`HOST`, §7) agree.
- **S3: Kokkos host space** (`DefaultHostExecutionSpace`, unmanaged views through `FVW_Views.hpp`). Wake-sized, every wake step (L1, L2); device fails L3 for the same reason as `wake-convection` (InflowWind and the circulation solve read the state on the host). Shapes: elementwise reshapes with closed-form offsets (pack/unpack, `LatticeToSegments`), class B (copies). The `iHead` counters of `FlattenValues`, `LatticeToPoints`, `VecToLattice`, `LatticeToSegments` become prefix offsets per wing, computed once per call.
- Nothing crosses host↔device in any sub-unit.

## 4. Owner, handles, state

Owner: Fortran, unchanged (#17). S1 keeps no C++ state between calls: the views are built per call from `ofk_handle` addresses; the locals `uInterp` (`FVW_InputType`) and `z_guess` (`FVW_ConstraintStateType`) are Fortran objects created and destroyed by thunks inside the call (G6). The three notice flags stay Fortran `save` variables in the thunk (G1). A6 and A7 hold by construction. The assumed-shape arguments `u(:)`, `utimes(:)`, `AFInfo(:)` are passed as the address of the first element and a count; the shim checks `is_contiguous` and falls back to the pin's body otherwise (the callers pass allocatable arrays: `AeroDyn.f90:2031`, `m%FVW_u`, `p%AFI`).

## 5. Fusion

None in S1 (no arithmetic of its own). S3: fuse pack and `m%CPs = -999.9` fill into one pass (B; the fill covers the whole allocation, the pack its head), and the two unpack sentinel fills with the copy (B, with the same order of overwrites). Not across sub-units or API boundaries. All optional (porting goal, as `wake-convection` Q4).

## 6. Audit list

| # | Trap | Where | Action | L0 case |
|---|---|---|---|---|
| G1 | `logical, save` notice flags shared by all instances; C++ static would be A6 and split the flags between the two paths of one binary | `FVW.f90:1490-1534` | keep the block in a Fortran thunk (`Num2LStr`, `WrScr` stay too) | `l0_fvwg` decks with notices (`b1n2`, `fwlive`, `frozen`): stdout byte-identical |
| G2 | `iStepFVW = floor(t/DTfvw + 1.0E-6_DbKi)` in DbKi; `floor` to default integer | `FVW.f90:1518` | `std::floor` on double, then `int` | same |
| G3 | `FakeGroundEffect` gets the routine's own `ErrStat/ErrMsg` and resets them (hides an earlier non-fatal error) | `FVW.f90:750` | pass the C++ copy of the routine's status; the thunk overwrites it | `l0_fvwg_dstall` (UA warning path), code review |
| G4 | `UA_SetGammaDyn` is called with the routine's `ErrStat/ErrMsg`, not `ErrStat2`, and starts with `ErrStat = 0`: earlier warnings are lost; no `Failed()` after it | `FVW.f90:739`, `:1851-1852` | same in C++ | `dstall` deck |
| G5 | `z_out` is `intent(out)`: allocatable components freed on entry, then `allocate(z_out%W(nWings))` | `FVW.f90:1362, 1384` | the shim sits inside the Fortran routine (after the entry deallocation); C++ `UpdateStates` calls CCSR through the Fortran entry; allocations by thunk | every deck |
| G6 | Locals `uInterp`, `z_guess` are destroyed by `CleanUp` on every exit, also on failure (`Failed()` calls `CleanUp`) | `FVW.f90:784-794` | RAII guard in C++ calling the destroy thunks | error path test |
| G7 | Re-evaluation test `abs(t-OldWakeTime) < 0.25_ReKi*DTaero` mixes ReKi and DbKi; the wake-step test uses `0.25_DbKi` | `FVW.f90:599, 603` | 0.25 is exact in both kinds; compute in double | `gluequad` (NumCrctn=1) |
| G8 | `OldWakeTime = t` is set *before* the re-evaluation branch forces `ComputeWakeInduced = .TRUE.`; the info line prints once per instance (`m%InfoReEval`) | `FVW.f90:603-616` | same order | `gluequad` |
| G9 | `nP` and `nNWEff`/`nFWEff` are computed but only used in the `DEV_VERSION` print | `FVW.f90:618-625` | drop | — |
| G10 | `OtherState%ShedScale = (t+DTaero-OldWakeTime)/DTfvw` in DbKi, stored as ReKi | `FVW.f90:715` | compute in double, round once to ReKi | `l0_fvwg` SP build |
| G11 | Overcycling: `m%t1 = t`, `m%t2 = t + DTfvw`, `FVW_ContStates_Interp(t+DTaero, (/x1,x2/), (/t1,t2/))` builds two temporary arrays (copies of the states) | `FVW.f90:650, 681, 706` | one thunk makes the pin's call with the array constructors | `dtfvw` deck, `gluequad` |
| G12 | `FVW_Input_ExtrapInterp(u(1:size(utimes)), …)` uses `size(utimes)`, `FVW_RK4` gets all of `u` | `FVW.f90:630, 655, 710` | pass both counts | `rk4` deck |
| G13 | `z_guess%W(iW)%Gamma_LL = z%W(iW)%Gamma_LL` is allocation on assignment | `FVW.f90:723-726` | thunk | every deck |
| G14 | CCSR: `Gamma_LL = -999999_ReKi` (integer literal of kind ReKi, exact) after `AllocAry` (error of AllocAry ignored) | `FVW.f90:1385-1387` | thunk allocates; C++ fills | every deck |
| G15 | CCSR source panels: `mod(iStep, nSrcPnlUpdate) == 0 .or. iStep < 3`; else branch `Sigma = m%SrcPnl%RHS` is allocation on assignment | `FVW.f90:1393-1412` | thunk for the assignment | `srcpnl` |
| G16 | `CalcOutputForAD`: `y%W(iW)%Vind(1:3,:)` copied row by row from `Vind_LL`; set to 0 when `Induction = F` | `FVW.f90:1456-1467` | same | `noinduction` deck |
| G17 | UA inputs: `v_ac(1) = sin(alpha)*U`, `v_ac(2) = cos(alpha)*U`; `UserProp = 0` (integer to ReKi); `Vind_LL` zeroed when `InductionAtCP` and `nNW <= 1` | `FVW.f90:1755-1777` | libm `sin`/`cos` as gfortran (same glibc), no contraction | `kite`, `noinductionatcp` |
| G18 | `UA_UpdateState_Wrapper`: on any non-None status, `SetErrStat` then `WrScr(trim(ErrMsg))` (the accumulated message), return if fatal; final `SetErrStat` with the *last* `ErrStat2` again (a warning of the last node is added twice) | `FVW.f90:1810-1818` | same | code review + UA deck |
| G19 | `NodeText` is `character(25)`: '(nd:… bld:…)' truncated at 25 characters | `FVW.f90:1821-1826` | thunk builds it with `Num2LStr` | code review |
| G20 | `UA_SetGammaDyn`: `Gamma_dyn = 0.5_ReKi*Cl*U*chord` left to right, average `(a+b)*0.5_ReKi`, writes `Gamma_LL(j-1)` for `j = 2..nSpan+1` | `FVW.f90:1859-1868` | same order | `dstall` |
| G21 | `if(.false.) print*,xd%Dummy` lines | many | drop | — |
| G22 | `FVW_CalcOutput`: `WriteVTKOutputs(t, .False., 0 or m%iStep+1, …)` by `m%FirstCall` | `FVW.f90:1537-1541` | same | every deck with VTK |

S2–S7 items (for their phases): default-kind literals in `PlaceTipRoot` (`FVW_VortexTools.f90:152-178`: `1e-6`, `0.15`, `0.85`, `3.14`, `1.3`, `1.7` change value with `-fdefault-real-8`) → pass from Fortran or build-dependent constants, L0 in both precisions; `minloc` first-index ties (`:156-157`); `CoreSpreadAlpha` (`FVW_Subs.f90:56`); `Map_NW_FW` allocates (`FVW_Subs.f90:257`, 2 allocations) → thunk; `FVW_AeroOuts` is called from AeroDyn (`AeroDyn.f90:4417`) → keep its interface; VTK: file names from `VTKstep` with `FINAL_STEP`, `MKDIR` calls, NWTC `vtk_*` routines produce the bytes; input file: `print*` of advanced options (list-directed formatting) and `ReadVarWDefault` echo text → keep in Fortran calls.

No OpenMP directive is in the S1 routines (`grep -n '!$OMP\|^\s*!OMP' FVW.f90` finds none).

## 7. How `scripts/kernel-inventory.py` relates

The script marks `FVW_UpdateStates`, `FVW_CalcConstrStateResidual`, `WriteVTKOutputs`, `InducedVelocitiesAll_*`, `LiftingLineInducedVelocities` GLUE and the rest of S1/S2/S4–S7 HOST, which matches. Its DEVICE hints for `ReadAndInterpGamma` (once, at init), `DistributeRequestedWind_Grid`/`_Panels`, `SegmentsToPart`, `curl_regular_grid` and the `DEVICE*` (iHead) packers are overridden by L3 (host consumers) and frequency (S3 in the host space; `curl_regular_grid` only at `DTvtk`, so S4 plain C++).

## 8. Decision points

Taken conservatively and recorded as questions in the card:

| # | Question | Taken |
|---|---|---|
| Q1 | S1 boundary: also port `WriteVTKOutputs`' control flow now, or with the VTK writers (S4)? | with S4 (its locals `Tree`, `Panl` are module types without views) |
| Q2 | S3 in the Kokkos host space (like K7) or plain C++? | Kokkos host space, like K7 (wake-sized kernel, not glue) |
| Q3 | S6/S7 are mostly thunk calls under #17. Port as plain C++ anyway (#2), or keep Fortran until C++ owns the types? | port (decision #2), last |
| Q4 | The pin's shared `save` notice flags (G1): keep (pin behaviour) or make them per instance (a fix: FAST.Farm prints the notices once per process)? | keep |

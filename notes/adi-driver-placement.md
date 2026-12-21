# AeroDyn_Inflow, its C binding and the AeroDyn driver: placement, boundary and sub-unit order (unit `adi-driver`)

Drafted 2026-12-20 from a read of `deps/openfast` @ `12fa3fc`; every `file:line` is on that pin (`modules/aerodyn/src/` unless a path is given). Structure copied from [olaf-convection-placement.md](olaf-convection-placement.md). Card: [tests/adi-driver/unit.md](../tests/adi-driver/unit.md).

Scope set by the user: **port this code** (decision #2: the goal is porting, not speed; do not profile to decide). Glue, setup, drivers and I/O are **plain C++, no Kokkos** (user, 2026-12-13). Other modules (InflowWind, SeaState) are library calls (#14). Fortran owns the registry types and C++ reads them through the generated views (#17); the NWTC framework (file parsing, `ModMesh`, mesh mapping, `SetErrStat`, `WrScr`, `ProgAbort`) stays Fortran.

## 0. Summary

**Two findings that shape the port:**
1. **Nothing here is wake-scale or device work: every routine is HOST, plain C++ (L1 fails everywhere).** The four files are control flow around library calls (`AD_*`, `InflowWind_*`, mesh mapping, registry copy/destroy) plus element copies of output arrays. `scripts/kernel-inventory.py` hints HOST for all 92 routines except `ClearMeshMapArr2` (`AeroDyn_Inflow_C_Binding.f90:2841`, a destroy loop over mesh maps: HOST, a registry call per element). There is no floating-point arithmetic except the tower re-alignment in `Init_MeshMap_For_ADI` (`AeroDyn_Inflow.f90:561-593`, once per run) and the driver's motion functions (`Set_Mesh_Motion`, `userHubMotion`, `AeroDyn_Driver_Subs.f90:723-938, 2127-2305`). So the declared class is **B** for every output and there is no strict/fast split (as unit `ad-glue`). No fusion candidates (§5).
2. **The C binding keeps singleton module state, and the registry views do not cover it yet.** `AeroDyn_Inflow_C_Binding.f90:60-196` holds the whole simulation in module variables (`ADI`, `InitInp`, `ADI_u`, `Sim`, `WrOutputsData`, `BldStrMotionMesh(:)`, the mesh maps, `StrucPts_2_Bld_Map(:)`, counters). `ADI_Data`, `Dvr_SimData` and `Dvr_Outputs` have views (`AeroDyn_Inflow_Views.hpp`, `AeroDyn_Driver_Views.hpp`), but the types of `AeroDyn_Inflow_C_Binding_Types.f90` (`MeshByBladeType`, `StrucPtsToBladeMapType`, `DiskAvgVelData`) do not (`notes/types-views.md` §6). Porting the C binding's bodies needs either those views (one line in `tools/ofk-registry/regen.sh` `MODS`, which is outside this brief's file list: question Q3) or one Fortran accessor thunk per module variable. The exported `bind(C)` routines must stay exported with the same names and ABI (A3); the conservative shape is a Fortran `bind(C)` entry that keeps its signature and whose body hands the arguments to C++ (the same shim as every other unit), because a C++ definition of the same symbol would collide with the Fortran one in the `OFF` build (A5).

**Placement:** HOST for all; plain C++ (no Kokkos), one translation unit per sub-unit in `src/modules/kokkos/src/adi-driver/`, compiled with `ofk_kernels`' flags (`-ffp-contract=off`). State: none in C++ (A6 holds by construction: every object is a Fortran registry object reached through a handle; no `static` non-const data).

| Sub-unit (port order) | Routines (pin) | Calls per step | Decision |
|---|---|---|---|
| **S1 `adi`** | `AeroDyn_Inflow.f90`: `ADI_Init` (:35-144), `ADI_ReInit` (:147-174), `ADI_End` (:177-216), `ADI_UpdateStates` (:220-267), `ADI_CalcOutput` (:270-351), `Init_MeshMap_For_ADI` (:495-618), `Set_Inputs_For_ADI` (:622-679) | driver: `Set_Inputs_For_ADI` 1, `ADI_CalcOutput` 1, `ADI_UpdateStates` 1 per step (`AeroDyn_Driver_Subs.f90:333,338,365`); C binding: `ADI_CalcOutput` 1 per `ADI_C_CalcOutput` (`AeroDyn_Inflow_C_Binding.f90:1136`), 1+6·nWT per `ADI_C_CalcOutput_and_AddedMass` (:1253,1276), `ADI_UpdateStates` 1 per `ADI_C_UpdateStates` (:1489) | **plain C++ on the views** (this phase) |
| S1, stays Fortran | `ADI_InitInflowWind` (:354-451), `concatOutputHeaders` (:454-488) | once | **Fortran** (boundary, Q1, Q2): the first is InflowWind set-up on IfW types that have no views (field-by-field copies into `InflowWind_InitInputType`, `Steady_InitInputType`, `FlowFieldType`, pointer association); the second reallocates allocatable `character` arrays with `move_alloc`, which a view cannot do (types-views rule 2), and is also used by `UA_Dvr_Subs.f90:928,931` |
| S2 `cbind-step` | `ADI_C_CalcOutput` (:1106-1190), `ADI_C_CalcOutput_and_AddedMass` (:1192-1393), `ADI_C_UpdateStates` (:1396-1527), `ADI_C_SetRotorMotion` (:1977-2153), `ADI_C_GetRotorLoads` (:2155-2247), `ADI_C_GetDiskAvgVel` (:2249-2319), `Set_MotionMesh` (:2321-2348), `AD_SetInputMotion` (:2350-2432), `AD_TransferLoads` (:2435-2474), `Set_OutputLoadArray` (:2477-2490), `SetBladeStrAccel` (:1335-1353), `AD_SetBladeMotion` (:1356-1394), `SetDiskAvgPoints` (:1082-1104) | per Python step: SetRotorMotion nWT×, CalcOutput 1–2×, UpdateStates 1×, GetRotorLoads nWT× | plain C++; needs Q3 |
| S3 `cbind-init` | `ADI_C_PreInit` (:197-450), `ADI_C_Init` (:452-1046 with its contained `ValidateSetInputs`, `ValidateSetVTK`, `SetupFileOutputs`, `SetupMotionLoadsInterfaceMeshes`, `MapLoadsInterfaceMeshes`), `ADI_C_SetupRotor` (:1611-1975, `SetupMotionMesh`), `ADI_C_End` (:1529-1609), `ADI_C_Get/SetFlowFieldPointer` (:2855-2930), `ClearTmpStorage` (:2818-2853), `WrVTK_*` (:2508-2816), `OrientRemap` (:2492-2506) | once (VTK per step when `WrVTK=2`) | plain C++; string marshalling (`c_char` arrays, `c_f_pointer` of input-file strings) through thunks; `ShowPassedData` screen dumps stay Fortran `WrScr` calls |
| S4 `dvr-step` | `Dvr_TimeStep` (`AeroDyn_Driver_Subs.f90:312-375`), `Set_Mesh_Motion` (:723-938), `Shift_ADI_Inputs` (:940-961), `Dvr_CalcOutputDriver` (:1642-1710), `Dvr_WriteOutputs` (:1712-1776), `userHubMotion` (:2127-2305), `setSimpleMotion` (:1364-1388), `WrVTK_Surfaces/Lines/Ground` (:1924-2087) | 1 per step each | plain C++; the motion arithmetic is class B work (Euler-angle DCMs, `SmllRotTrans`, `EulerConstruct` calls stay NWTC) |
| S5 `dvr-init` | `Dvr_Init` (:94-141), `Dvr_InitCase` (:143-310), `Init_ADI_ForDriver` (:447-613), `Init_Meshes` (:615-721), `Dvr_ReadInputFile` (:963-1362), `ValidateInputs` (:1390-1465), `Dvr_InitializeOutputs` (:1467-1551), `Dvr_InitializeDriverOutputs` (:1553-1640), `setVTKParameters` (:1778-1922), `userHubMotion_Init` (:2089-2125), `Dvr_EndCase` (:377-415), `Dvr_CleanUp` (:417-445); `AeroDyn_Driver.f90` (program) | once per run / case | plain C++ for the control flow; `ParseVar`/`ParseAry`/`ReadDelimFile` stay NWTC calls; the `program` stays Fortran (an executable's entry point; Q4) |

## 1. Anatomy: who calls what, and how often

```
aerodyn_driver (AeroDyn_Driver.f90:43-79)
  Dvr_Init ─ Dvr_ReadInputFile, ValidateInputs, Dvr_InitializeOutputs        once
  per case: Dvr_InitCase ─ Init_ADI_ForDriver ─ ADI_Init | ADI_ReInit (combined cases, :582)
                         ─ Init_Meshes, Init_MeshMap_For_ADI (:235), Set_Inputs_For_ADI (:280), ADI_CalcOutput (:283)
    per step nt: Dvr_TimeStep ─ Set_Mesh_Motion, Shift_ADI_Inputs, Set_Inputs_For_ADI (:333),
                                ADI_CalcOutput (:338), SeaSt_CalcOutput, Dvr_WriteOutputs, Dvr_CalcOutputDriver,
                                WrVTK_* (WrVTK=2), ADI_UpdateStates (:365)
    Dvr_EndCase; Dvr_CleanUp ─ ADI_End (:437)
Python (pyOpenFAST aerodyn_inflow.py, ctypes) → libaerodyn_inflow_c_binding.so
  ADI_C_PreInit, ADI_C_SetupRotor ×nWT, ADI_C_Init ─ ADI_Init (:679)
  per step: ADI_C_SetRotorMotion ×nWT, ADI_C_CalcOutput ─ ADI_CalcOutput (:1136),
            ADI_C_GetRotorLoads ×nWT, ADI_C_UpdateStates ─ ADI_UpdateStates (:1489)
  ADI_C_End ─ ADI_End (:1579)
```

`ADI_CalcOutput` → `InflowWind_CalcOutput` (only `CompInflow == 1`, :297-304) → `AD_CalcOutput` (:311; unit `ad-glue` is underneath) → copies of `WriteOutput`, `HHVel`, `PLExp`. `ADI_UpdateStates` makes `size(utimes)` `MESH_NEWCOPY` copies of `u(:)%AD` (:243-245), calls `AD_UpdateStates`, destroys the copies.

### 1.1 Options read here, and r-test coverage

| Branch | Where | Reached by |
|---|---|---|
| `CompInflow` 0 (steady), 1 (InflowWind) | :83-87, :297 | 0: every `ad_*` deck except below; 1: `ad_BAR_SineMotion` variant `grid3d` (tests/ad-glue), `ad_MHK_RM1_*`?, the Python cases (`ifw_primary.dat`) |
| `CompInflow` 2 (external FlowField pointer) | :88-89 | only `ADI_C_SetFlowFieldPointer` (`AeroDyn_Inflow_C_Binding.f90:2889`); **no r-test** |
| invalid `CompInflow` | :90-93 | unreachable (driver validates 0/1, `AeroDyn_Driver_Subs.f90:1409`; C binding sets 1/2, `:653-655`) |
| no rotor (`size(rotors) < 1`) | :100-111, :336-338 | not reachable from the driver (numTurbines ≥ 1); kept |
| `storeHHVel` | :116-121, :330-334 | driver: always `.true.` (`AeroDyn_Driver_Subs.f90:508`); Python: user flag |
| `WrVTK > 0` | :124-126 | decks with `WrVTK` set (r-test `py_ad_*` write VTK refs; driver decks: `WrVTK` edit) |
| `ADI_ReInit` | :147-174 | `ad_BAR_CombinedCases` (AnalysisType 3) |
| TailFin mesh committed | :523, :646 | decks with a tail fin (none in `modules/aerodyn`; `TFinMotion%Committed` false otherwise) |
| non-rigid blades (`print*; STOP`) | :540-543, :660-663 | unreachable: `rigidBlades` is always `.true.` in the driver (`AeroDyn_Driver_Subs.f90` `Init_Meshes`) |
| tower present / `TowerMotion%nNodes > 0` | :545-608, :666-671 | most decks; `ad_Sphere_OLAF`, `ad_Kite_OLAF` have no tower nodes? (empty-extent case) |
| MHK fixed / floating tower height | :549-566, :580-590 | `ad_MHK_RM1_Fixed`, `ad_MHK_RM1_Floating` |
| tower length check fails (> 10 %) | :571-575 | **no r-test**: modified deck `twr10` (tower top moved) |
| first tower node above last (fatal) | :550-558 | **no r-test**: modified deck `twrneg` |

## 2. Sizes

Not relevant to placement (finding 1). For the record: `WriteOutput` copies are `p%NumOuts` = AD `NumOuts + BldNd_TotNumOuts` + IfW `NumOuts` (tens to a few thousand reals per step); `HHVel` is 3 × nWT; `ADI_UpdateStates` copies `size(utimes)` (2 in the driver, `numInp`; 3 in the C binding `InterpOrder+1`) AeroDyn input types per step, which is the largest data movement here (all meshes of all rotors) and stays a registry call.

## 3. Shapes

None are kernels. The only arithmetic of S1 (`Init_MeshMap_For_ADI`): `twrHeightAD` (one subtraction, `+ WtrDpth`, `abs`), `twrHeight = TwoNorm(Nacelle - TwrPt)` (NWTC, called as it is), the 10 % test with the default-kind literal `0.1` (audit A3), and per tower node `zBar = (Position(3,i) [+ WtrDpth]) / twrHeight`, `Position(:,i) = Pbase + zBar * DeltaP` in `ReKi`. One translation unit, `-ffp-contract=off`, no FMA: class B by construction.

## 4. Who owns the state, and who reads it

Fortran owns every object (registry types of `AeroDyn_Inflow_Types.f90`, `AeroDyn_Types.f90`, `AeroDyn_Driver_Types.f90`; the C binding's module variables). C++ holds no state between calls (A6, A7 N/A: no device-resident state). Readers of what S1 writes: the driver (`y%WriteOutput`, `y%HHVel`, `y%PLExp` in `Dvr_WriteOutputs`/`Dvr_CalcOutputDriver`), the C binding (`ADI%y%WriteOutput` → `OutputChannelValues_C`, `:1150`), `AD_*` (inputs written by `Set_Inputs_For_ADI` through the mesh-mapping library).

## 5. Fusion candidates

None. Every routine is a sequence of framework calls; merging any two would cross an `AD_*`, `InflowWind_*` or mesh-mapping API boundary (F-gate: do not fuse across framework API boundaries). Do-not-fuse: `ADI_UpdateStates`' copy loop with `AD_UpdateStates` (the copies are what `AD_UpdateStates` may modify, `intent(inout)` on `u_AD`).

## 6. Audit list (each with its L0 case)

| # | Trap | Action | L0 case |
|---|---|---|---|
| A1 | `ADI_End` passes the caller's `ErrStat`/`ErrMsg` straight to every callee (:193-214): each call **overwrites** them; the result is the last destroy's | C++ keeps "last call wins"; thunks receive the caller's message length (automatic-length buffer), not `ErrMsgLen` | every case (normal end); `errpath` |
| A2 | `ADI_Init` `Failed()` calls `cleanup()` (destroys `InitInp%AD`, the two local init outputs) on failure, and `cleanup()` again at the end (:128); `InitInp` is `intent(inout)` and is destroyed on success too | same order in C++; the locals `InitOut_IW`, `InitOut_AD` are Fortran objects allocated and freed by thunks | every case; `twrneg`/`twr10` do not fail here (error comes later) |
| A3 | default-kind literal `0.1` (:571): double under `-fdefault-real-8`, single in the single build | passed from the Fortran shim as `real(0.1, ReKi)`-equivalent assignment (`c%tenPct = 0.1`) | `twr10` (straddles the 10 % limit), single-precision build |
| A4 | the two tower checks set `errStat`/`errMsg` **directly** (no `SetErrStat`, :551-574) and do not return; a later `Failed()` appends to that text | C++ assigns `e.stat`, `e.msg` directly and continues | `twrneg`, `twr10` (stdout compared) |
| A5 | `num2lstr` formatting of reals in the 10 % message | thunk to NWTC `Num2LStr` | `twr10` |
| A6 | `ADI_UpdateStates` declares `u_AD(size(utimes))` as an automatic array: default-initialised, destroyed in `CleanUp`, also on failure after a partial copy loop | thunk allocates the array of `AD_InputType` (default init) and frees it after the destroys | every case; `UpdateStates` error path not reachable from r-tests (mutation) |
| A7 | `ADI_CalcOutput`: `y%WriteOutput(1:IW_NumOuts)` then `(IW_NumOuts+1:p%NumOuts)` from rotor 1 only, `AD_NumOuts = NumOuts + BldNd_TotNumOuts` | same index arithmetic | `grid3d` (IfW channels), `bemnodal` (blade-node channels), `multi` |
| A8 | `y%HHVel(:,iWT)` loops `size(u%AD%rotors)` and reads `m%AD%Inflow(1)%RotInflow(iWT)%InflowOnHub(:,1)` | same | `multi`, `quad` (several rotors) |
| A9 | `y%PLExp = m%IW%PLExp` is set even when IfW is not used | same | every case (`.out` column via `Dvr_CalcOutputDriver`) |
| A10 | `Init_MeshMap_For_ADI`: `orientation` is copied from `TwrPtMesh%RefOrientation` and then overwritten by `Eye` (:596-597): the tower-base point mesh is created with the identity | keep both statements (thunk `Eye`) | every case with a tower |
| A11 | `ED_P_2_AD_P_R`, `AD_P_2_AD_L_B` are `allocate`d without a guard (:528, :536): a second call would fail; combined cases call `Init_MeshMap_For_ADI` once per case after `Dvr_InitCase` re-creates FED | allocation stays in a Fortran thunk with the same unguarded `allocate` | `combined` |
| A12 | `MHK` branches: floating takes `abs`, `DeltaP = Pbase - Ptop`; fixed adds `WtrDpth` both to `twrHeightAD` and to `zBar` | same | `mhkfix`, `mhkflt` |
| A13 | `TFinMotion%Committed` tests (:523, :646) | read through the mesh view `committed()` | no r-test with a tail fin in the driver (mutation note) |
| A14 | `CompInflow == 1` gate on `InflowWind_CalcOutput` and the `IW_WriteOutput` copy (:297-304); `IW_WriteOutput` keeps `myNaN = -99.9` otherwise | same | `grid3d` vs `bem` |
| A15 | `InitInp%AD%FlowField => …` pointer association by `CompInflow` (:83-94) | thunk (pointer assignment stays Fortran) | 0, 1: decks; 2: **no test** (C binding external FlowField) |
| A16 | `ADI_Init` writes `InitOut%Ver = InitOut_AD%ver` (a `ProgDesc`) | thunk | every case (`.out` header line shows the version) |

## 7. How `scripts/kernel-inventory.py` relates to this note

`RE_WAKE` was not extended: the module has no large dimension of its own (the meshes belong to AeroDyn and the mesh library). The one DEVICE hint (`ClearMeshMapArr2`) is a false positive: its loop bound is the number of blades × rotors.

## 8. Decision points for the user (conservative option taken, recorded in the card)

- **Q1** `ADI_InitInflowWind` stays Fortran (InflowWind set-up; IfW types have no views). Port it once IfW views exist?
- **Q2** `concatOutputHeaders` stays Fortran (`move_alloc` on allocatable character arrays; shared with the UA driver).
- **Q3** S2/S3 need views of `AeroDyn_Inflow_C_Binding_Types` (add the module to `tools/ofk-registry/regen.sh`), outside this brief's file list. Allow it?
- **Q4** `AeroDyn_Driver.f90`'s `program` stays Fortran (entry point; its body is five calls and the error/exit handling through `ProgAbort`/`NormStop`, which sets the exit code, A4).

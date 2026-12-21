# ad-setup-linear · AeroDyn setup, validation, init and linearization in plain C++

Briefs: `notes/agent-briefs/2026-12-20-ad-setup-linear-apply.md` (phase 1: apply + L0 + smoke) and
`notes/agent-briefs/2026-12-20-ad-setup-linear-regen.md` (phase 2: the 14 routines by hand against the pin, §6). Branch `ofk/ad-setup-linear`.
Decisions in force: #2 port everything; #17 Fortran owns registry types, the NWTC framework stays Fortran;
setup and glue are plain C++, no Kokkos (user, 2026-12-13); A2 callers unchanged.

The code under test is the existing translation in `src/modules/Aero_Dyn_Setup_Linear/`
(`AeroDynSetup.cpp`, `HostFrame.*`, `NumericBuffer.hpp`, `Profile.*`, `Job2_HostBridge.f90`): each routine
body runs in C++ and calls back into a per-routine Fortran dispatch (`j2_execute(id, c_funloc(j2_dispatch_<id>))`)
for every load, store and framework call. Values cross as `double` (integers exact up to 2^53; **DP builds only**:
a `ReKi = R4` value would be computed in double and rounded once, not per operation).

## 1. Finding: the patches are not against the pin

`patches/job1-AeroDyn.patch` and `patches/job4-AeroDyn_IO.patch` do not apply to `12fa3fc` (`git apply` fails at the
first hunk). Their base is an older OpenFAST: no general-support-structure inputs (`InputFileData%GS`, `GSPotent`,
`GSShadow`, `GSAero`, `Init_GSparam`, `u%GSMotion`, `y%GSLoad`, `m%GSClrnc`, `AD_CalcWind_GS`, `GSInflow`), a 7-column
tower table (`TmpRe7`) instead of the pin's 10 columns, and `p%MHK > 0` where the pin tests `/= MHK_None`.
The C++ (`AeroDynSetup.cpp`) is a translation of that base (it has no `GS` at all). Applying those routines would
remove pin features (the GS r-tests `ad_5MW_GSPotent`, `ad_AWT_GSShadow`, `5MW_Land_QuadRotor_DLL_WSt_OLAF`, and every
deck with the 10-column tower table).

Rule used (`merge_patches.py`, one line per routine): a routine is applied only if the patch's base text of it equals
the pin's (comments, blank lines and whitespace ignored) **and** the overlay still holds the pin's routine verbatim.
Otherwise it is either dropped under the overlap rule (main ported it) or not applied (base differs from the pin).
An applied routine becomes `#ifdef OPENFAST_KOKKOS` / patched routine / `#else` / pin routine / `#endif`; its
module-level helpers `j2_<Module>_<Routine>_*` go in one `#ifdef OPENFAST_KOKKOS` block before `END MODULE`.
No routine had a main shim interleaved with a patch hunk, so no routine needed a two-way merge.

### Applied (19 routines, C++ id in `execute()`)

| File | Routine (pin lines) | Helpers |
|---|---|---|
| AeroDyn.f90 | `AD_SetInitOut` (72–230), `AD_ReInit` (683–731), `Init_States` (1053–1074), `SetBuoyancyParameters` (1697–1785), `SetAddedMassInertiaParameters` (1788–1851), `AD_End` (1854–1938), `ValidateNumBlades` (4512–4519), `Init_AFIparams` (5027–5087), `Init_AAmodule` (5090–5169), `Init_BEMTmodule` (5172–5414), `Init_OLAF` (5584–5746), `AD_JacobianPDiscState` (7981–8014), `AD_VarsPackExtInput` (8255–8297), `Compute_dY` (8302–8336), `Compute_dX` (8341–8397) | `Init_AAmodule_Cleanup`, `Init_BEMTmodule_Cleanup`, `Init_OLAF_Cleanup`, `Init_OLAF_Failed`, `AD_VarsPackExtInput_CalcExtOP` |
| AeroDyn_IO.f90 | `ReadInputFiles` (606–692), `ConvertLineToCols` (1700–1794), `ReadTailFinInputs` (1798–1864), `AD_PrintSum` (1866–2200) | `ReadInputFiles_Cleanup`, `ReadTailFinInputs_Failed`, `ReadTailFinInputs_Fatal` |

### Dropped under the overlap rule (main's port kept)

| Routine | Main's port | Patch part dropped |
|---|---|---|
| `ReadBladeInputs` (IO 1509–1698) | `tests/aerodyn-read-blade-inputs` (shim block in the overlay) | the routine and `j2_AeroDyn_IO_ReadBladeInputs_Cleanup` (C++ id 61/62 unused) |
| `setCantAngle` (IO 2874–2919) | `tests/aerodyn-set-cant-angle` | the routine (C++ id 68) and the patch's removal of `dfdxOfLagrangeInterpolant` (C++ id 69 unused); the pin's `dfdxOfLagrangeInterpolant` stays |

### Not applied: the patch base differs from the pin (14 routines)

Normalized code lines that differ, base vs pin (`bdiff.py`-style count from `merge_patches.py`'s comparison):

| Routine | Lines | What the pin has that the base lacks |
|---|---|---|
| `AD_Init` (+ `_Fatal`, `_Failed`, `_Cleanup`) | 23 | GS defaults, `Init_GSparam`, GS rotor parameters |
| `Init_MiscVars` (+ `_Failed`) | 4 | `m%GSClrnc` allocation |
| `Init_y` | 12 | `y%GSLoad` mesh |
| `Init_u` (+ `_Failed`) | 47 | `u%GSMotion` mesh construction |
| `Init_RotInflow` (+ `_Failed`) | 4 | `p%MHK /= MHK_None` (base: `> 0`) |
| `SetParameters` | 3 | `p%GSPotent/GSShadow/GSAero` |
| `ValidateInputData` (+ `_Fatal`, `_Failed`) | 90 | GS validation |
| `AD_InitVars` (+ helpers) | 10 | GS motion linearization variable; blade user-property names |
| `AD_JacobianPInput` (+ helpers) | 43 | `AD_CalcWind_GS`, `GSInflow` perturbation |
| `AD_JacobianPContState`, `RotJacobianPContState` (+ helpers) | 4, 15 | `GSInflow` argument, `AD_CalcWind_GS` |
| `AD_JacobianPConstrState`, `RotJacobianPConstrState` (+ helpers) | 4, 13 | same |
| `ParsePrimaryFileInfo` (+ 7 helpers) | 82 | GS inputs, 10-column tower table, `GSAero` logical conversion |

These need the C++ translation regenerated (or hand-extended) against the pin before they can be applied: open question 1.

## 2. Build wiring

`src/modules/Aero_Dyn_Setup_Linear/ofk_ad_setup_linear.cmake` (replaces the folder's stand-alone `CMakeLists.txt`),
`include()`d from `src/cmake/ofk_overlay.cmake` step 3b when `OPENFAST_KOKKOS=ON` and `aerodynlib` got overlay files.
It adds the three C++ files and `Job2_HostBridge.f90` to `aerodynlib`, with per-source flags only
(`-ffp-contract=off`, the gfortran `ISO_Fortran_binding.h` include, `J2_OPTIMIZED_REFERENCE` in Release), so the
rest of `aerodynlib` keeps its flags. The `off` build compiles none of it.

## 3. Gates (this phase), 2026-12-20

All runs on the login node (Sapphire Rapids), `OFK_MODE=strict`, `OMP_NUM_THREADS=1`. The user had cluster jobs
skipped during this phase (the two `med` build jobs 3007610/3007611 were held on `AssocGrpBillingMinutes` and cancelled),
so every tree was built on the login node (`OFK_JOBS=3` for `u16-omp`/`u16-off`, 2 for `u16-base-omp`).
Pin reference tree: `opt/build/main1-pin` (plain pin, same flags; read only).

| Gate | Result | Evidence |
|---|---|---|
| A1 | **PASS** | `nm -g --defined-only libaerodynlib.a`, `_MOD_` symbols: pin 1063, `u16-omp` 1496, **0 disappear**; new ones are `__job2_hostbridge_MOD_*` (84) and main's earlier units (views, ad-glue). `u16-off` = pin exactly (0 lines of `diff`). |
| A2 | **PASS** | Diff vs `main` touches only `src/modules/aerodyn/src/AeroDyn.f90`, `AeroDyn_IO.f90`, `src/modules/Aero_Dyn_Setup_Linear/`, `src/cmake/ofk_overlay.cmake` (step 3b, 4 lines), `tests/ad-setup-linear/`, `notes/progress.md`. No caller edited; the applied routines keep their names, arguments and intents. |
| A5 | **PASS** | `tests/overlay/a5.sh main1-pin u16-off` (log `opt/build/u16-a5.log`): `.mod` **76/76 identical**; per-file flags identical for all sources; `aerodynlib` objects: 31 identical, 7 differ only in `movl $imm,off(%rsp)` (the source line numbers passed to the Fortran runtime; `AeroDyn.f90.o` 3 lines, `AeroDyn_IO.f90.o` 144, the rest as before this unit). The only `flags.make` difference is the build/worktree include path. `DOUBLE_PRECISION=OFF`: not built (open item). |
| A6 | **PASS (CPU)** | No per-instance C++ state: the only non-const statics are the env-gated diagnostics (`AD_JOB2_TRACE` call counters, `AD_JOB2_OBSERVE` stream, `AD_JOB2_PROFILE` table, `thread_local` observe ids). Each `j2_execute` builds its `Frame` on the stack. Multi-rotor/multi-instance smoke: `ad_QuadRotor_OLAF` and `ad_MultipleHAWT` byte-identical to the pin (below). |
| Smoke (required) | **PASS** | `smoke.sh main1-pin u16-omp <work> …` (log `opt/build/u16-smoke3.log`), full-precision text (`ES25.16E3`), every `.out` from line 8 and every `.sum/.lin/.ech` (date lines masked) byte-identical: `ad_BAR_OLAF`, `ad_BAR_SineMotion_UA4_DBEMT3`, glue `MHK_RM1_Floating_MR` (736 s pin / 403 s ov; 3761 C++ routine calls). |
| Smoke (extra) | **PASS 15/15 with output** | Same check: `ad_BAR_SineMotion`, `ad_BAR_RNAMotion`, `ad_BAR_CombinedCases` (runs `AD_ReInit`), `ad_MultipleHAWT`, `ad_QuadRotor_OLAF`, `ad_B1n2_OLAF`, `ad_MHK_RM1_Fixed`, `ad_MHK_RM1_Floating` (runs `SetBuoyancyParameters`, `SetAddedMassInertiaParameters`, `AD_PrintSum`), `ad_5MW_GSPotent`, `ad_AWT_GSShadow` (GS paths, which stay Fortran), `ad_timeseries_shutdown`, glue `Tailfin_FreeYaw1DOF_Unsteady` (runs `ReadTailFinInputs`). `ad_Sphere_OLAF` writes no output file in either tree (rc 0 both): no evidence from it. |
| Linearization | **PASS 5/5** | `.lin` byte-identical (date lines masked) plus `.out` from line 8: `Fake5MW_AeroLin_B1_UA4_DBEMT3`, `Fake5MW_AeroLin_B3_UA6`, `5MW_Land_Linear_Aero`, `5MW_Land_BD_Linear_Aero` (runs `AD_VarsPackExtInput`). `MHK_RM1_Floating_MR_Linear`: in the parallel smoke the overlay process was killed (rc 137, 135 s, busy login node); rerun alone: rc 0, 388 s, `.out` from line 8 and `MHK_RM1_Floating_MR_Linear.1.lin` identical to the pin's (peak RSS 4.66 GB, see §4). `aerodyn_utest`: **PASS** (65 `[ OK ]`, rc 0) on `u16-omp`; it calls none of the applied routines (no trace file written). |
| Init state (p, m, x, InitOut) | **PARTIAL** | `init_dump/`: `aerodyn_driver` relinked with `-Wl,--wrap=__aerodyn_MOD_ad_init`; after the real `AD_Init` the registry pack routines write InitInp, p, x, xd, z, OtherState, u, y, m, InitOut and Interval/ErrStat/ErrMsg (every field, meshes included) to one file each. Pin run twice (mask = bytes the pin does not reproduce), overlay once, run directories of equal name length, `MALLOC_PERTURB_=165`. **p, x, xd, z, OtherState, InitOut, InitInp, status: bitwise identical to the pin in all 6 cases** (`ad_BAR_SineMotion_UA4_DBEMT3`, `ad_BAR_OLAF`, `ad_MHK_RM1_Floating`, `ad_BAR_CombinedCases` (3 calls), `ad_MultipleHAWT`, `ad_BAR_RNAMotion`), except a 3–4 byte slot of p in `ad_MHK_RM1_Floating` that differs between two pin runs (masked). **u, y, m differ** in a few 4-byte slots (16–227 bytes per case). Against `u16-base-omp` (main at f9b889e, this unit absent) instead of the pin: 5/6 cases identical outside the base-vs-base mask; `ad_BAR_OLAF` differs in m (131 bytes: 11 runs, base 0x20 bytes vs overlay 0x00) and in one u/y slot. See §4. |
| R7-style determinism | PASS (smoke) | every smoke case's overlay outputs equal the pin's, so equal run to run. |

C++ routines actually executed (from `AD_JOB2_TRACE`, union over the smoke cases): `AD_SetInitOut`, `AD_ReInit`, `Init_States`,
`SetBuoyancyParameters`, `SetAddedMassInertiaParameters`, `AD_End`, `ValidateNumBlades`, `Init_AFIparams`, `Init_BEMTmodule`,
`Init_OLAF`, `AD_VarsPackExtInput`, `ReadInputFiles`, `ConvertLineToCols`, `ReadTailFinInputs`, `AD_PrintSum` and their helpers.
Not reached by any case run here: `Init_AAmodule` (needs an AeroAcoustics case, e.g. glue `IEA_LB_RWT-AeroAcoustics`),
`AD_JacobianPDiscState`, `Compute_dY`, `Compute_dX` (reached through `AD_JacobianPInput`/`AD_JacobianPContState`, which are
not applied; with those in Fortran, the trace shows the glue cases call only `AD_VarsPackExtInput`).

Bitwise claim: every compared output above is byte-identical to the pin; no tolerance was used anywhere.

## 4. Open items and questions

1. *(Phase 2, §6: 9 of the 14 applied; the 5 Jacobian routines deferred, off the benchmark path.)* **Regenerate the C++ against the pin** for the 14 routines of §1 (the core of setup and of linearization). Until then
   the unit is about 40% applied by routine count, and `Compute_dY/dX`, `AD_JacobianPDiscState`, `Init_AAmodule` have no
   coverage. Decision needed: regenerate with the original translator (where is it?) or extend the C++ by hand.
2. **Init dump u/y/m differences.** The differing slots are 4-byte fields inside mesh records (u, y) and inside m. Evidence
   that they are storage the pin does not compute: (a) the slot at u/y byte 181 differs between two identical pin runs;
   (b) main without this unit (`u16-base-omp`) already differs from the pin in the same slot of other meshes (pin 0x20202020,
   main 1); (c) the overlay's value of the slot at y byte 689 follows the allocator (0x41414141 with `MALLOC_PERTURB_=165`,
   0 with 7, 0x0505f014-like with `MALLOC_MMAP_THRESHOLD_=0`), so it is not computed. Not yet shown field by field: the
   next step is a registry-aware decoder of the pack stream (or the type views) that names each differing field, then
   either prove it unread or fix it. The OLAF m runs (base blanks, overlay zeros) need the same treatment.
3. **Memory.** `MHK_RM1_Floating_MR_Linear` on the overlay peaked at 4.66 GB RSS (solo rerun); its first, parallel run was killed
   (rc 137), probably for memory on the login node. The pin's peak was not measured: compare before calling this a
   regression (every load/store copies whole arrays into `Value` objects, so large `AD_VarsPackExtInput` calls may cost memory).
4. *(Fixed in phase 2: `ofk_j2_*`.)* **A3 will fail as is**: the bridge exports C symbols `j2_execute`, `j2_capture`, `j2_publish`, `j2_observe`,
   `j2_value_info` without the `ofk_` prefix. Rename (C++ and `Job2_HostBridge.f90`) before the A3 gate.
5. **CUDA builds**: with `kokkos_compilation(GLOBAL)` the three C++ files would go through `nvcc_wrapper`; untested (no GPU
   or CUDA build in this phase). Consider moving them to a host-only object library.
6. `DOUBLE_PRECISION=OFF` is unsupported by construction (values cross as `double`); A5's SP compile not run.
7. Harness incident, fixed: the first parallel smoke runs raced on `ln -s` into a directory symlink and created 87 self-links
   `<case>/<case>` inside `deps/openfast/reg_tests/r-test` (untracked files, owned by this session, created 20:47–20:52).
   All were removed with `unlink` (r-test `git status` clean again); both scripts now use `ln -sfn` and end with an
   "r-test tree untouched" verdict line.

## 5. Deferred: cluster jobs skipped by user

Commands that would run the cluster part (names `ofk-ad-setup-linear-*`, `med`):
```bash
WT=/weka/scratch/jhu/zli426/zzhan381/Transformation/wt/ad-setup-linear; B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
sbatch -J ofk-ad-setup-linear-build-omp $WT/tests/ad-setup-linear/build.sbatch omp $B/u16-omp-full   # full tree incl. ctest
# full r-test regression on the overlay tree (aerodyn + linearization labels), and the full smoke list in parallel:
sbatch -p med -c 16 -J ofk-ad-setup-linear-rtest --wrap "cd $B/u16-omp-full && ctest -j 16 -L 'aerodyn|linear' --output-on-failure"
sbatch -p med -c 16 -J ofk-ad-setup-linear-smoke --wrap "OFK_P=16 $WT/tests/ad-setup-linear/smoke.sh $B/main1-pin $B/u16-omp $B/u16-smoke-med of:MHK_RM1_Floating_MR_Linear of:5MW_Land_Linear_Aero_CalcSteady of:IEA_LB_RWT-AeroAcoustics of:5MW_OC4Semi_Linear"
```
GPU: none in this phase.

## 6. Phase 2 (2026-12-20): the setup routines brought up to the pin by hand

Scope change from the user mid-phase (presentation in about a day): port only what the benchmarks run. No
benchmark deck linearizes, but every one runs `AD_Init`. So the 9 setup routines were applied and the 5
Jacobian routines were deferred.

### Applied (9 routines + helpers). Their C++ and dispatch were extended by hand to the pin's text

`merge_patches.py --only <routines>` put the patch's translation into the overlay in phase 1's form
(`#ifdef OPENFAST_KOKKOS` / patched / `#else` / pin / `#endif`, helpers before `END MODULE`). Each routine was then
diffed (normalized base vs pin, the table in §1) and the pin's extra statements were added to the C++
(`AeroDynSetup.cpp`) and to the routine's Fortran dispatch as new op numbers. Existing ops were reused where the
statement is the same. Registry types, meshes and framework calls stay Fortran services (decision #17):
`Init_GSParam`, `MeshCreate/PositionNode/ConstructElement/Commit/Copy`, `MV_AddMeshVar`, `AD_PrintSum_GS`,
`AllocAry`, `ParseVar/ParseAry`, `SetErrStat` with its message, `NINT(..)` and `EqualRealNos(..)` loads.

| Routine | What was added (pin text) |
|---|---|
| `AD_Init` | GS defaults, `Init_GSParam` + `Failed`, rotor `hasGSMod/GSPotent/GSShadow/GSAero` (rotor 1, then `iR=2..nRotors` with `GSAero_none`), `m%Inflow(1)%GSInflow%InflowVel` alloc + zero, `AD_PrintSum_GS` when `p%GS%hasGSMod` |
| `Init_MiscVars` | `m%GSClrnc` alloc when GSPotent or GSShadow |
| `Init_y` | `y%GSLoad` sibling mesh when `GSAero /= none` |
| `Init_u` | the `u%GSMotion` mesh: joints, interpolated member nodes (`s`, `p1*(1-s)+p2*s` in C++), elements, commit, zero; 5 new locals |
| `Init_RotInflow` | `p%MHK /= MHK_None` (was `> 0`) |
| `SetParameters` | `p%GSPotent/GSShadow/GSAero` |
| `ValidateInputData` | the 3 GS switch checks, `MHK /= MHK_None` in the tower test, the whole GS joint/member validation block |
| `ParsePrimaryFileInfo` | `GSPotent/GSShadow/GSAero` (logical) inputs, `TmpRe7(7)` -> `TmpRe10(10)` (all helpers' dummies too), the GS joint and member tables |
| `AD_InitVars` | `MV_AddMeshVar` for `u%GSMotion` and `y%GSLoad`, `MV_LinName(..)` in the user-property `LinNames` (`AD_Init` calls it on every run) |

`merge_patches.py`'s routine regex missed typed functions (`CHARACTER(LEN = LinChanLen) FUNCTION ..`), so the helpers
`j2_AeroDyn_AD_InitVars_DBEMTLinName` and `_OutParamFlags` were added by hand. The regex is now fixed.
Overlap rule: `Init_GSParam`, `AD_PrintSum_GS` and the mesh routines are called through the existing entry points. Nothing was re-translated.

### Deferred: off the benchmark path (5 routines)

`AD_JacobianPInput` (+ `PerturbFlowField`, `Failed`, `cleanup`), `AD_JacobianPContState`, `RotJacobianPContState`,
`AD_JacobianPConstrState`, `RotJacobianPConstrState` stay the pin's Fortran in the overlay. Their C++ in `AeroDynSetup.cpp` **is
already extended to the pin** (GSInflow argument, `AD_CalcWind_GS` calls, the move of `AD_CopyRotInflowType`,
`AD_CopyElemInflowType`, the PerturbFlowField `RotToWind/RotFromWind/RotateWindBox` update with the rows evaluated by
Fortran, destroys in `cleanup`). That C++ is compiled but not dispatched. The matching overlay Fortran (patched routines + helpers, with the dispatch edits)
is saved as `tests/ad-setup-linear/phase2-jacobians-deferred.patch` (pure additions to the current `AeroDyn.f90`). It is not built or tested.
So `Compute_dY`, `Compute_dX` and `AD_JacobianPDiscState` still have no trace coverage.

### A3 fix (open item 4)

The bridge's C symbols are now `ofk_j2_execute`, `ofk_j2_capture`, `ofk_j2_publish`, `ofk_j2_observe`, `ofk_j2_value_info`
(`extern "C"` in `HostFrame.cpp`; `bind(C, name="ofk_j2_*")` in `Job2_HostBridge.f90`, so the Fortran names and every
dispatch stay unchanged).

### Gates (phase 2), login node, `OFK_MODE=strict`, `OMP_NUM_THREADS=1`; trees `opt/build/u16-omp`, `u16-off` (incremental)

| Gate | Result | Evidence (`opt/build/…`) |
|---|---|---|
| Build | **PASS** | `u16-omp` `aerodyn_driver`, `openfast` (logs `u16-omp.p2.build*.log`); `u16-off` `aerodynlib` (`u16-off.p2.build.log`) |
| A1 | **PASS** | `nm -g --defined-only libaerodynlib.a`: 0 pin symbols disappear |
| A2 | **PASS** | diff vs `main` touches only `AeroDyn.f90`, `AeroDyn_IO.f90`, `src/modules/Aero_Dyn_Setup_Linear/`, `tests/ad-setup-linear/`, `notes/progress.md`; no caller and no signature of an applied routine changed |
| A3 | **PASS** | new C symbols vs the pin: exactly the 5 `ofk_j2_*`. The other new globals are C++ COMDAT/weak (`std::operator+` instantiation, `DW.ref.__gxx_personality_v0`, `DW.ref._ZTISt9exception`, from `Profile.cpp`/`HostFrame.cpp`), not C API symbols |
| A5 | **PASS** | `tests/overlay/a5.sh main1-pin u16-off` (`u16-p2-a5.log`): `.mod` 76/76 identical; `AeroDyn.f90.o` 3 and `AeroDyn_IO.f90.o` 144 differing lines, all `movl $imm,off(%rsp)` source line numbers (same as phase 1); flags identical |
| A6 | **PASS (CPU)** | no new statics; `ad_MultipleHAWT`, `ad_QuadRotor_OLAF` (multi-rotor) byte-identical |
| Smoke | **PASS 19/19 with output** | `smoke.sh main1-pin u16-omp` (logs `u16-p2smoke1.log`, `u16-p2smoke2.log`, `u16-p2smoke3.log`), every `.out` from line 8 at ES25.16E3 and every `.sum/.ech` byte-identical: GS `ad_5MW_GSPotent`, `ad_AWT_GSShadow` (now through the C++ GS paths); benchmarks `ad_EllipticalWingInf_OLAF`, `ad_BAR_OLAF`, glue `EllipticalWing_OLAF`; phase-1 set `ad_BAR_SineMotion`, `ad_BAR_SineMotion_UA4_DBEMT3`, `ad_BAR_RNAMotion`, `ad_BAR_CombinedCases`, `ad_MultipleHAWT`, `ad_QuadRotor_OLAF`, `ad_B1n2_OLAF`, `ad_MHK_RM1_Fixed`, `ad_MHK_RM1_Floating`, `ad_timeseries_shutdown`, glue `Tailfin_FreeYaw1DOF_Unsteady`, glue `MHK_RM1_Floating_MR` (pin 458 s / ov 335 s, 4053 C++ calls). MHK cases rerun after the `TwrCa` fix (below); the non-MHK cases do not read `TwrCa`. `ad_Sphere_OLAF`: no output file in either tree (as phase 1). Glue `5MW_Land_QuadRotor_DLL_WSt_OLAF`: **deferred**, both trees rc 1 at `SrvD_Init` (missing `DISCON-1.dll`) |
| Linearization | **PASS 5/5** | `u16-p2lin.log`, run one at a time: `Fake5MW_AeroLin_B1_UA4_DBEMT3`, `Fake5MW_AeroLin_B3_UA6`, `5MW_Land_Linear_Aero`, `5MW_Land_BD_Linear_Aero` `.lin` + `.out` byte-identical; `MHK_RM1_Floating_MR_Linear` `.lin` + `.out` byte-identical (pin 416 s / ov 592 s, run alone). `AD_JOB2_TRACE` union: `AD_VarsPackExtInput`, `AD_InitVars`, `AD_Init` (+31 others); `Compute_dY`, `Compute_dX`, `AD_JacobianPDiscState` **not** reached (their callers are deferred) |
| Error paths | **PASS 18/18** | `tests/ad-setup-linear/errpaths.sh main1-pin u16-omp u16-p2err` (`u16-p2err.log`): one edit of `ad_5MW_GSPotent` per new validation branch: bad GSPotent/GSShadow, 1 joint, negative/duplicate joint ID, negative member count, duplicate member ID, negative/equal member joint IDs, negative and zero GSMDia1, negative GSMDia2/GSMCd1/GSMTI1, Eames TI too low, plus warnings (0 members, Eames TI>0.4) and a tower table (negative TwrDiam). Exit code and every error/warning line are identical to the pin's |
| Init dump | **PARTIAL** | `init_dump/` (`u16-p2-initdump-{pin,bas,alloc}.log`), 7 cases (phase-1 six + `ad_EllipticalWingInf_OLAF`): **p, x, xd, z, OtherState, InitOut, InitInp, status bitwise identical to the pin in all 7** (the one masked 4-byte p slot in `ad_MHK_RM1_Floating` as in phase 1). **u, y, m** differ in a few slots: vs pin 45–312 bytes per case (u 1–32, y 1–8, m 43–168 per call), the same order as phase 1 vs pin (16–227); vs `u16-base-omp` 98–416 bytes. **Worse than phase 1 vs base** (phase 1: 5/6 identical): now `AD_Init`/`Init_u`/`Init_y`/`Init_MiscVars` run in C++, and their heap traffic changes what uninitialised mesh/misc storage holds. Of the differing bytes, 4–60% follow the allocator (`MALLOC_PERTURB_` 165 vs 7 on the overlay itself). The rest are 4-byte integer/logical slots inside mesh records and m (pin 0, overlay 1 or 0x20202020, like phase 1's open item 2). Not shown field by field. Outputs are unaffected in every smoke case |
| GS r-tests (unit 5/S3 overlap) | PASS | `AD_CalcWind_GS` untouched; GS cases above |


Bitwise claim: every compared output above (`.out` from line 8 at ES25.16E3, `.sum`, `.ech`, `.lin`, error messages and exit
codes) is byte-identical to the pin's. No tolerance was used. Init dump: p/x/xd/z/OtherState/InitOut/InitInp/status are bitwise identical. u/y/m are not (see the row above).

Bug found by the init dump and fixed before the final runs: the global rename `TmpRe7(7)` -> `TmpRe10(10)` also hit
the tower-table load `TwrCa(I) = TmpRe7(7)`, which became `TmpRe10(10)`. That made `p%TwrCa` = 0, and so `TwrAxCent/TwrIT/TwrAT`
wrong, for MHK. The smoke of `ad_MHK_RM1_Floating` still passed with the bug, so its outputs do not see `TwrCa`. The
init dump is the gate that catches this class of error.

## 7. Resume

1. Jacobians (deferred): `patch -p0 < tests/ad-setup-linear/phase2-jacobians-deferred.patch` in the worktree (check the patch's
   `@@` offsets against the current `AeroDyn.f90`), rebuild `u16-omp`, then run the 5 linearization cases one at a time. `Compute_dY/dX`,
   `AD_JacobianPDiscState` must then appear in the `AD_JOB2_TRACE` union. Check first: the `PerturbFlowField` row loads (`RotToWind(i,:)`)
   go through `j2_store` of an array section.
2. Init dump u/y/m (open item 2): still differs in a few slots. Field-level decoding is not done yet.
3. Glue `5MW_Land_QuadRotor_DLL_WSt_OLAF` needs `5MW_Baseline/ServoData/DISCON-1.dll`. Neither tree has it, and both stop at
   `SrvD_Init` (rc 1, after `AD_Init` ran: 2127 C++ calls). Build the r-test controllers, then rerun.
4. Cluster gates (§5) are still deferred.

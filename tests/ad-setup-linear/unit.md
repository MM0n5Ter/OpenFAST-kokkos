# ad-setup-linear · AeroDyn setup, validation, init and linearization in plain C++

Brief: `notes/agent-briefs/2026-12-20-ad-setup-linear-apply.md` (apply + L0 + smoke). Branch `ofk/ad-setup-linear`.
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

1. **Regenerate the C++ against the pin** for the 14 routines of §1 (the core of setup and of linearization). Until then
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
4. **A3 will fail as is**: the bridge exports C symbols `j2_execute`, `j2_capture`, `j2_publish`, `j2_observe`,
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

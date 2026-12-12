# mhk-loads (aerodyn-step sub-unit S6)

Status: **kernel + L0 phase (2026-12-11): done.** Every gate of the phase PASS on host (DP, SP; Intel Sapphire Rapids and the AMD EPYC host of the A100), CUDA L0 PASS on finite inputs (worst 2.81e-14 ≤ 1e-12); exceptions stated below (NaN bits, CUDA on non-finite inputs, 3 mutations missed in SP only). No shim in `AeroDyn.f90` yet (next phase). Brief: `notes/agent-briefs/2026-12-11-u5-s6-mhk-loads-kernel.md`. Analysis: `notes/aerodyn-step-placement.md` §2.2 (6.09% of the MHK driver case, 5.74 points of it in ModMesh `Transfer_Point_to_Line2`), §9 (#7, #9), §10 (row S6). Worked example of the lane: `tests/gs-influence/`.

## What it is
The MHK loads of AeroDyn, called from `RotCalcOutput` (pin `AeroDyn.f90:2489-2505`) when `p%MHK /= MHK_None`, in this order: nacelle load zeroed (`:2486-2487`), **buoyancy**, nacelle drag (not ours), **added mass and inertia**.
- `RotCalcBuoyantLoads(u, p, m, y, ErrStat, ErrMsg)` (`:2672-3083`): blade, tower, hub and nacelle buoyancy.
- `RotCalcAddedMassInertiaLoads(u, p, m, y, RotInflow, ErrStat, ErrMsg)` (`:3086-3198`): fluid inertia and added mass per blade and tower node.

R-tests: `MHK_RM1_Fixed` (glue, MHK 1: 2 blades × 32 nodes, 13 tower nodes, `VolHub` 7.2, `VolNac` 38.6, `TwrAero` on), `MHK_RM1_Floating` (glue, MHK 2: 2 × 32, 4 tower nodes, `VolHub` 0.01, `VolNac` 0), `ad_MHK_RM1_Fixed`, `ad_MHK_RM1_Floating`, `py_ad_MHK_RM1_Fixed`, `MHK_RM1_Floating_MR_Linear`.

## The cut (decided before writing code; decision #14: other modules' calls stay Fortran)
`RotCalcBuoyantLoads` calls ModMesh's `Transfer_Point_to_Line2` once per blade (`:2864`) and once for the tower (`:2959`). Those calls, and every `SetErrStat` / `ErrStat` sequencing, **stay Fortran in the shim**. The kernels are the node loops between them:

| Kernel (C entry, `_r8`/`_r4`) | Pin lines | Writes | Semantics |
|---|---|---|---|
| `ofk_mhk_buoy_blade` (one blade per call) | node check `:2762-2769`, element loop `:2771-2855`, point-mesh assignment `:2858-2861` | `m%BladeBuoyLoadPoint(k)%Force/Moment`; `root(9)` = `BlforceBroot`, `BlmomentBroot`, `Blposroot` of blade k | **overwrite**; nothing written if a node fails the check |
| *stays Fortran*: `Transfer_Point_to_Line2` (blade k) | `:2864` | `m%BladeBuoyLoad(k)`, `m%B_P_2_B_L(k)`, ErrStat | |
| `ofk_mhk_store` op ADD | `:2869-2874` | `y%BladeLoad(k)%Force/Moment` += `m%BladeBuoyLoad(k)` | **accumulate** |
| `ofk_mhk_buoy_tower` | `:2880-2956` | `m%TwrBuoyLoadPoint%Force/Moment`; `top(9)` = `TwrforceBtop`, `TwrmomentBtop`, `Twrpostop` | overwrite |
| *stays Fortran*: `Transfer_Point_to_Line2` (tower) | `:2959` | `m%TwrBuoyLoad`, `m%T_P_2_T_L`, ErrStat | |
| `ofk_mhk_store` op ADD / SET by `TwrAero` | `:2964-2974` | `y%TowerLoad%Force/Moment` | **accumulate** if `TwrAero /= TwrAero_none`, else **overwrite** |
| `ofk_mhk_buoy_hub` | `:2979-3023` | `fm(6)` → shim: `m%HubFB/HubMB`, then `ofk_mhk_store` op SET into `y%HubLoad` (`:3026-3027`) | overwrite |
| `ofk_mhk_buoy_nacelle` | `:3032-3072` | `fm(6)` → shim: `m%NacFB/NacMB`, `ofk_mhk_store` op ADD into `y%NacelleLoad` (`:3075-3076`), `m%NacFi/NacMi = y%NacelleLoad(:,1)` (`:3079-3080`) | `y`: **accumulate** |
| `ofk_mhk_am_blade` (one blade per call, op must be ADD, `libFma` from the shim's probe) | `:3127-3164` (both loops, fused per blade) | `m%BlFI/BlFA/BlMA(:,:,k)` overwrite; `y%BladeLoad(k)%Force` += `BlFI + BlFA` (as `(y + FI) + FA`), `%Moment` += `BlMA` | m: overwrite, y: **accumulate** |
| `ofk_mhk_am_tower` (op must be ADD) | `:3167-3196` | `m%TwrFI/TwrFA` overwrite; `y%TowerLoad%Force` += `(y + FI) + FA` | y: **accumulate** |
| `ofk_mhk_check` (rule 1 blade/hub/nacelle, rule 2 tower) | `:2765`, `:2883-2887`, `:2984`, `:3038` | first failing node (1-based) or 0 | used by the kernels; the shim calls it only on the pre-existing-error path (below) |

**Accumulate vs overwrite (audit #9) is in the interface:** every write into a `y%*Load` field goes through an entry that takes an explicit `op` (`OFK_MHK_ADD = 1`, `OFK_MHK_SET = 2`, parameters in `ofk_mhk_loads.inc`); any other value returns -2 (fatal in the shim), and the added-mass entries accept only ADD (the pin always adds there). Kernels that fill `m` arrays always overwrite (documented per argument). One fixed L0 case per target (y starts nonzero) proves each.

**Why the fusion of the added-mass loops is legal:** the pin computes `m%BlFI/BlFA/BlMA` for every blade, then adds into `y%BladeLoad` for every blade; per element the add reads only that element's `m` values, `m` and `y` never alias, so per-blade fusion changes no operation and no operand (class B, elementwise; F-gate legality class "elementwise, no reorder").

## Contract (frozen, pin `AeroDyn.f90`, both private to module AeroDyn)
```fortran
subroutine RotCalcBuoyantLoads( u, p, m, y, ErrStat, ErrMsg )                       ! :2672
subroutine RotCalcAddedMassInertiaLoads( u, p, m, y, RotInflow, ErrStat, ErrMsg )   ! :3086
```
- Error sequencing (reproduced in the shim, Fortran): the blade check of blade k runs `if (ErrStat >= AbortErrLev) return` after **every node's** check (`:2767`, outside the `if`), so an error left by blade k-1's `Transfer_Point_to_Line2` (which **overwrites** `ErrStat/ErrMsg`, `:2864`) returns at node 1 of blade k, after node 1's own check. The tower returns only on its own failure (`:2889`, inside the `if`). Hub and nacelle (`VolHub/VolNac /= 0` only) return on `ErrStat >= AbortErrLev` after their check (`:2986`, `:3040`, outside the `if`), so a tower/blade `Transfer` error also stops them. Each return leaves every later output untouched (L0 compares them).
- Checks: blade/hub/nacelle `z >= MSL2SWL .or. z <= -WtrDpth`; tower `z >= MSL2SWL .or. z < -WtrDpth` and node 1 skipped for `MHK_FixedBottom`; `z = Position(3,j) + TranslationDisp(3,j)` in R8 (ReKi + R8Ki), compared with the ReKi limits promoted.
- `VolHub == 0` / `VolNac == 0`: no check, loads +0 (`y%HubLoad` set to +0, nacelle +0 added); the tower-top load is then **not** added to the nacelle.
- Kinds (audit #7): `Position`, `Force`, `Moment`, `TranslationAcc`, `RotationAcc`, `InflowAcc`, every coefficient: ReKi; `TranslationDisp`, `Orientation`: R8Ki. Reproduced: `Position + TranslationDisp - [0,0,MSL2SWL]` in R8 rounded to ReKi; `matmul([BlCenBn, BlCenBt, 0], Orientation)` and every added-mass `matmul` (ReKi vector, R8 DCM) in R8 from +0 in k order, rounded to ReKi; `alphaBBTemp(3) = O(3,1)*RA(1) + O(3,2)*RA(2) + O(3,3)*RA(3)` in R8 (no +0 start), rounded to ReKi. Identical in DP; the SP tree checks the roundings.
- **Audit M1 (new, found by L0): libgfortran `matmul`.** gfortran does not inline `matmul(transpose(O), v)` (5 of the 9 `_gfortran_matmul_r8` calls of the oracle object: `:3138`, `:3152`, `:3153`, `:3178`, `:3188`; the other 4 are the vector×matrix CB/hub/nacelle offsets). libgfortran's kernel is built with `-ffast-math` and picked by CPU: on the Intel login/`med` nodes it **fuses** `s += a*b` (FMA), on the AMD EPYC 7443 host of the A100 it does not. The pin's added-mass results therefore depend on the CPU. The port reproduces both: `ofk_mhk_am_*` take `libFma`, and the shim computes it per call with one probe product of the same form and kinds (`matmul_t_fma`, `mhk_shim_l0.f90`); the kernel then uses an explicit `Kokkos::fma` chain from +0, or the plain chain. The L0 prints the probe (`matmul_t_fma 1` on Intel, `0` on AMD); host variants are bitwise vs the pin on both. The vector×matrix library calls did not fuse on either CPU (plain chain from +0, bitwise).
- Pin facts kept: `BlFItmp(3)`, `BlFAtmp(3)`, `BlMAtmp(1:2)`, `TwrFItmp(3)`, `TwrFAtmp(3)` are 0 and still enter the `matmul` (0·Inf = NaN); `x**2`, `x**3`, `x**4` as gfortran's power chains (`x*x`, `(x*x)*x`, `(x*x)*(x*x)`); `pi` is NWTC's run-time `Pi` (passed in `c`).
- `NumBlNds >= 2` and (`NumTwrNds == 0` or `>= 2`) are guaranteed by the init (`AeroDyn.f90:4669`, `:4753`). The blade kernel returns -2 for `n < 2` (the pin then reads the uninitialised `BlforceBroot` in the hub); the tower kernel runs `n = 1` as the pin does.

## C API (`src/modules/kokkos/src/mhk-loads/mhk_loads.hpp`)
`c(5) = [MSL2SWL, WtrDpth, AirDens, Gravity, Pi]` (ReKi). Arrays are the mesh fields themselves (column-major, `(3,n)`, `(3,3,n)`), passed without a copy when contiguous (explicit-shape dummies: the compiler packs otherwise). Return: 0; `> 0` = 1-based first node that fails the check (nothing written); -2 = invalid size or `op`; -1 = internal error.

## Placement (decision #16) and dispatch
Host, serial, no Kokkos and no handle on the default path (the tower's GPU-host rule): the node loops are ≤ 64 blade nodes and ≤ 13 tower nodes per call. A `parallel_for` path on `Kokkos::DefaultExecutionSpace` (per-node recompute of the two adjacent elements, so the sums keep the pin's `(0 + plus(j-1)) + minus(j)` order) exists for the four node kernels behind `OFK_MHK_NMIN=<nodes>` (off by default), as the CUDA L0's correctness path. Switches: `OFK_MHK=fortran` (shim off), `OFK_MHK_MODE=strict|fast` (else `OFK_MODE`), `OFK_MHK_NMIN`.


## Files
| Path | Role |
|---|---|
| `src/modules/kokkos/src/mhk-loads/mhk_loads.hpp` | C API and its contract (`OFK_MHK_ADD/SET`) |
| `…/mhk_loads_common.hpp` | `Body`/`AmBody`/`Consts` call views, the node check `first_bad`, declarations per mode namespace |
| `…/mhk_loads_body.hpp` | the one body: element and node loops, end caps, hub, nacelle, added mass, `vec_mat`/`mat_vec`/`tvec_mat` |
| `…/mhk_loads_strict.cpp`, `…_fast.cpp` | the two mode TUs (namespaces `ofk_mhk::strict`, `ofk_mhk::fast`) |
| `…/mhk_loads.cpp` | C entry points, argument checks, mode selection, serial path, device path (staging scratch, finalize hook) |
| `…/ofk_mhk_loads.inc` | Fortran `bind(C)` interface block + `OFK_MHK_ADD/SET` parameters, `#include`d by the shim |
| `src/modules/kokkos/ofk_kernels.cmake` | the unit's appended block: 3 sources, both TUs FMA-free (`-ffp-contract=off`) |
| `tests/mhk-loads/extract_oracle.py` | oracle: the pin's `:2672-3198` verbatim (first/last lines asserted), renamed `*_ref` outside strings and comments |
| `tests/mhk-loads/ad_mhk_types.f90` | reduced registry types (pin names, kinds, ranks); meshes and mesh maps are the real ModMesh types |
| `tests/mhk-loads/mhk_shim_l0.f90` | the PORT side: the two shim routines designed for the overlay + `matmul_t_fma`, run by L0 |
| `tests/mhk-loads/l0_mhk.f90` | L0 driver (builds meshes and maps as `AD_Init` `:870-1030` does; fixed and random cases; timing with `OFK_L0_PERF=1`) |
| `tests/mhk-loads/mutate.py`, `mut.sbatch`, `r7.sh`, `timing.sbatch`, `gpu_mig.sbatch`, `CMakeLists.txt` | mutations, R7, timing job, CUDA job, test tree |

Build trees (`opt/build/`, standalone test trees, none is an OpenFAST build): `u11-mhk-omp` (DP), `u11-mhk-omp-sp` (SP, pin `openfast-pin-sp` NWTC library), `u11-mhk-cuda-a100`: **safe**. `u11-mhk-mut`, `u11-mhk-mut-sp`, copy `u11-mhk-mut-root`: **unsafe** (mutants; restored after each mutation). Logs: `opt/build/u11-jobs/`.

## Audit list → L0 cases (all pass, DP and SP; `l0_mhk.f90`, `fixed_cases`)
| # | Trap | L0 case(s) |
|---|---|---|
| 7 | mixed kinds: R8 sums rounded to ReKi | every case on the SP tree; `l0_mhk_mixed_kind` (Position + 1234.567, fractional TranslationDisp, DCM scaled by 1 ± 1e-7) |
| 9 | accumulate vs overwrite, one per target | `l0_mhk_accum_twraero_on` (tower ADD), `_twraero_none` (tower SET), `_hub_nacelle` (hub SET, nacelle ADD), `_signed_zero` (y = -0 everywhere, VolHub = VolNac = 0); every case starts y nonzero and m at a stale 7.0 |
| 10 | `MHK` 1 / 2; buoyancy on/off per body | `l0_mhk_fixed_rm1`, `_floating_rm1` (r-test sizes), `_volhub0`, `_volnac0`, `_vol0_both` (VolNac = -0), `_notower`, `_notower_floating`, `_blade_rad0` |
| – | end caps: blade root/tip, tower top/base | `l0_mhk_two_nodes` (1 element: root and tip together, tower of 2), `_one_blade`, `_base_clamp` (fixed bottom below the seabed: skip + clamp), `_base_below_floating` (error), `_base_exact_floating` (`z == -WtrDpth`: tower `<`, no error), `_base_exact_fixed` |
| – | the checks (fatal, partial outputs) | `l0_mhk_err_blade2_mid`, `_blade1_seabed_exact` (blade `<=`), `_surface_exact`, `_surface_disp` (only Position + TranslationDisp leaves), `_tower_top`, `_hub`, `_hub_vol0`, `_nacelle`, `_nacelle_vol0` |
| – | errors left by `Transfer_Point_to_Line2` | `l0_mhk_xfer_blade` (blade 1's Transfer fails: return at blade 2 node 1), `_xfer_blade_node1` (+ blade 2 node 1 out: message appended), `_xfer_blade_node2` (no message), `_xfer_tower` (hub returns), `_xfer_tower_vol0` |
| – | depths | `l0_mhk_depth_zero` (WtrDpth 0, MSL2SWL 60), `_depth_negative` (WtrDpth -10), `_depth_negative_floating`, `_msl_offset` (3.5) |
| – | non-finite, signed zeros | `l0_mhk_nonfinite` (NaN TranslationDisp, Inf DCM entry, Inf/NaN coefficients and inflow), `_signed_zero` (±0 DCMs, -0 offsets and accelerations), `_cb_signed_zero` (`matmul` from +0 decides `atan2(±0, dx<0) = ±π`) |
| – | moment polynomial terms | `l0_mhk_moment_terms` (large taper, tiny radius: the `T**4`, `T**3` terms dominate) |
| – | added-mass coefficients | `l0_mhk_am_coef` (AN = AT = 0, IN = 0, AM negative, TwrIT = 0) |
| M1 | libgfortran fused `matmul(transpose(O), v)` | every case with added mass (mutations 4, 44); both CPU kinds |

Random cases (`OFK_L0_SEED`, `OFK_L0_CASES`, default 300): 2/5 at `MHK_RM1_Fixed` sizes (2 × 32, 13 tower nodes, MHK 1), 2/5 at `MHK_RM1_Floating` sizes (2 × 32, 4, MHK 2, VolHub 0.01, VolNac 0), 1/5 random sizes (1–3 blades, 2–40 nodes, 0 or 2–15 tower nodes, MHK 1/2); random DCMs, offsets, coefficients, accelerations, y start values; TwrAero 0/1, VolHub/VolNac 0 or not, MSL2SWL/WtrDpth varied, 5% a failing Transfer, 8% a body out of the water. Each case: pin twice (**ref vs ref: 0 differences in every run**), then 4 port variants (strict/fast × serial/device path), every output compared after buoyancy and again after added mass.

## Classes (declared and measured)
| Output | strict | fast | CUDA device path (off by default) |
|---|---|---|---|
| every output, ErrStat, ErrMsg | **B** vs the pin, DP and SP: 0 differing values | **B**: arithmetic-identical (FMA-free TUs; the fused chain is explicit `fma`) | ≤ 1e-12 declared relative to each array's max \|value\| on finite inputs; **measured worst 2.81e-14** (job 2722410); deterministic (two runs, same md5) |

- **NaN sign/payload is not part of claim 1.** In `l0_mhk_nonfinite` the pin and the port give NaN in the same positions but 620 (DP) / 628 (SP) NaN values carry other sign/payload bits: x86 returns the first operand's NaN and the operand order of commutative operations is each compiler's choice. L0 counts these (`NaN-vs-NaN with other bits`) and accepts them; every non-NaN value is bitwise. Q2.
- **CUDA on non-finite inputs:** in `l0_mhk_nonfinite` 12 values of the blade point loads differ beyond NaN bits on the device (CUDA math on Inf). Outside the declared class; the device path is off by default and reached by no r-test. Q3.
- Strict pays a libm `fma()` call per fused term (baseline ISA has no FMA instruction): added mass strict 5.5 µs vs fast 0.8 µs per call at the RM1 size, same bits (timing below).

## Gates of this phase
| Gate | Result | Evidence |
|---|---|---|
| Ref vs ref | **PASS**: 0 in every run | all L0 runs |
| L0 claim 1, DP (strict = pin bitwise, every output incl. ErrStat/ErrMsg, untouched outputs, NaN positions) | **PASS**: 342 cases (42 fixed + 300 random) × 4 variants × 2 calls, 0 differing values; seeds 1, 3, 7 (500), 5 (R7), 11 | `u11-mhk-omp` ctest 5/5 on the final sources (`u11-jobs/ctest-omp.final.log`); job 2722376 (med, seed 11) |
| L0 claim 1, SP | **PASS**: 342 cases, 0 differing values; ctest 5/5 | `u11-mhk-omp-sp` (`u11-jobs/ctest-omp-sp.final.log`) |
| L0 claim 1 on a second CPU (AMD EPYC 7443, libgfortran not fused) | **PASS**: host variants of the CUDA build bitwise vs the pin, seeds 1 and 7 | job 2722410 (`matmul_t_fma 0`) |
| fast vs strict (claim 3) | **B**, arithmetic-identical: 0 differing values | as above |
| R7 at L0 | **PASS**: port dumps (all 4 variants, seed 5, 150 cases) bitwise across OMP_NUM_THREADS 1/4/8 and two processes: DP md5 `e2b11dd85c35…` (19 806 720 bytes)  SP `c60c687fd2c2…` (9 906 432 bytes) | ctest `l0_mhk_r7`, `opt/build/u11-mhk-omp*/r7/` |
| Serial path | **PASS**: serial variants never reach the device path (`ofk_mhk_stats` unchanged, counted by L0: 0); the banner reports Kokkos not started by mhk-loads | every L0 run |
| A3 | **PASS**: new C symbols `ofk_mhk_*` only (19; everything else in namespace `ofk_mhk` or Kokkos/std instantiations) | `nm` of the 3 objects in `u11-mhk-omp/ofk_kernels` |
| A8 | **PASS**: builds against Kokkos 5.3.0 `-omp` and `-cuda-a100`; 0 compiler warnings | `u11-jobs/build-omp.log`, `build-omp-sp.log`, `build-cuda-a100.log` |
| CUDA L0 ≤ 1e-12 | **PASS on finite inputs**: seeds 1 and 7 without `l0_mhk_nonfinite`: 339 cases each (binary built before the last 2 fixed cases were added), worst 2.446e-14 / 2.808e-14; with it: FAIL in that case only (12 values, Q3); determinism md5 `2e02b15c…` both runs (A100 MIG 3g.40gb, EPYC 7443 host) | job 2722410 (`u11-jobs/cuda-2722410/`); job 2722395 died on `Illegal instruction` (the module's OpenBLAS on the AMD host; the script now uses the portable build, as gs-influence) |
| Mutations | **PASS with 3 SP-only misses**: 47 mutations; 37 caught on both trees, 2 caught in SP only (DP-equivalent: ReKi = R8Ki), 3 caught in DP only (4, 8, 44), 5 missed on both and argued equivalent below | jobs 2722375 (all), 2722431 (2, 4, 7, 8, 9, 44 after adding `l0_mhk_cb_signed_zero` and `l0_mhk_moment_terms`) |
| Timing vs the pin | **PASS**: not slower anywhere; added mass 1.7–1.9× (strict) / 11–13× (fast) faster; buoyancy 1.01× (93% of it is ModMesh's Transfer, which stays Fortran) | job 2722376 |

### Mutations (`mutate.py`, copy `u11-mhk-mut-root`, 100 random + all fixed cases, DP and SP trees)
| # | Mutation | DP | SP | Note |
|---|---|---|---|---|
| 0 | MSL2SWL not subtracted | caught | caught | |
| 1 | Position + TranslationDisp summed in ReKi | equivalent (ReKi = R8Ki) | caught | |
| 2 | `matmul(v,O)` from the first product | caught | caught | run 2 (`_cb_signed_zero`); missed in run 1 |
| 3 | `matmul(v,O)` in ReKi | equivalent | caught | |
| 4 | transposed matmul never fused | caught | **missed** | SP: a fused vs plain double sum rounded to float differs only near float rounding boundaries; no SP case found (Q4) |
| 5 | transposed matmul always fused | missed | missed | **equivalent on these nodes** (probe = 1); on the AMD host (probe = 0) it changes the result (job 2722410 shows the host bits there follow the plain chain) |
| 6 | `matmul(O,a)` k order | caught | caught | |
| 7 | `(0.5*x)*DL` → `0.5*(x*DL)` | missed | missed | **equivalent**: ×0.5 is exact (no overflow/underflow in range) |
| 8 | `T**4` as `T**3*T` | caught | **missed** | run 2 (`_moment_terms`); SP open (Q4) |
| 9 | moment terms 1 and 2 swapped | missed | missed | **equivalent**: IEEE addition is commutative (`(a+b)+c` = `(b+a)+c`) |
| 10–19 | `M0 - fRad*(Ax*DL)`; `1-Ax`; root moment sign; root added instead of saved; moment arm of node j+1; clamp dropped; clamp also floating; top from element 1; node sums overwrite; device node misses element j-1 | caught | caught | |
| 20 | `alphaBBTemp(3)` from +0 | missed | missed | **equivalent**: its only use is `BlMAtmp(3)` inside a `matmul` that itself starts from +0, which absorbs the sign of a zero |
| 21–33 | added-mass coefficient and order mutations; hub/nacelle sign, order, top, moving vector; the three check operators; VolHub = 0 checked; ADD/SET swapped | caught | caught | |
| 34 | kernel does not zero `top` | missed | missed | **equivalent**: the shim zeroes `top` before the tower call and passes it untouched to the nacelle when there is no tower |
| 35 | device path: y not staged up | caught | caught | |
| 36–43, 45, 46 | shim: Transfer-error return dropped; no node-1 message; TwrAero ADD/SET inverted; hub SET→ADD; nacelle ADD→SET; blade ADD→SET; hub returns only on own failure; NacFi from fm; added-mass op SET; roots into column 1 | caught | caught | |
| 44 | shim probe forced 0 | caught | **missed** | as 4 |

## Timing: `med`, Xeon 8480+ (job 2722376, `Cpus_allowed_list 97-99,103-107`), µs per call, best of 5 × 2 000 calls, run 2 (run 1 within 2% except added mass pin ±15%)
"pin" = the oracle (pin routines, pin flags); "strict"/"fast" = shim + kernels, serial host path (the default); "Transfer only" = the `Transfer_Point_to_Line2` calls of one buoyancy call alone (both sides make them).

| case | buoyancy pin | strict | fast | Transfer only | buoyancy without Transfer: pin → strict | added mass pin | strict | fast |
|---|---|---|---|---|---|---|---|---|
| `MHK_RM1_Fixed` (2 × 32, 13 twr) | 199.2 | 196.8 | 196.9 | 185.7 | 13.5 → 11.2 | 9.44 | 5.52 | 0.81 |
| `MHK_RM1_Floating` (2 × 32, 4 twr) | 184.2 | 181.9 | 181.8 | 171.7 | 12.5 → 10.2 | 10.03 | 5.26 | 0.75 |
| 3 × 64, 30 twr | 1302.5 | 1294.4 | 1294.2 | 1251.2 | 51.2 → 43.2 | 29.08 | 15.82 | 2.57 |

- Buoyancy is 93–96% ModMesh `Transfer_Point_to_Line2` (not ours, decision #14): the kernels cut the remaining part by 16–18%, the routine by 1%. The placement note's 5.74 of 6.09 points is confirmed at L0.
- Added mass: the pin pays 5 library `matmul` calls per blade node; strict replaces them with inline chains (and a libm `fma` call per fused term), fast with FMA instructions.
- L1 fails (≤ 64 blade nodes and ≤ 30 tower nodes per call): no device case at r-test sizes; the device path is a correctness path only.

## Shim design (next phase; text only, nothing in `AeroDyn.f90` is changed in this phase)
`tests/mhk-loads/mhk_shim_l0.f90` holds the exact bodies. In the overlay `src/modules/aerodyn/src/AeroDyn.f90` (lines `:2672-3198` are S6's alone, §10 of the placement note):
1. **Specification part**: after the other units' blocks, `#ifdef OPENFAST_KOKKOS` / `#include "mhk-loads/ofk_mhk_loads.inc"` and one `#define` per entry (`OFK_MHK_CHECK/BLADE/TOWER/HUB/NACELLE/STORE/AM_BLADE/AM_TOWER` → `_r8` or `_r4` by `OPENFAST_DOUBLE_PRECISION`; gfortran `-cpp` has no `##`). The `iso_c_binding` `use` is S2's (`c_int`, `c_float`, `c_double`, `c_long_long`).
2. **`RotCalcBuoyantLoads` (`:2672`)** and **`RotCalcAddedMassInertiaLoads` (`:3086`)**: at the top of each executable part, before `ErrStat = ErrID_None`: `#ifdef OPENFAST_KOKKOS` / `if (ofk_mhk_enabled() /= 0) then` / `call <routine>_ofk(...)` / `return` / `end if` / `#endif`. The pin's bodies stay below unchanged (`OFK_MHK=fortran`, and `OPENFAST_KOKKOS=OFF`).
3. **New private routines** after `RotCalcAddedMassInertiaLoads`: `RotCalcBuoyantLoads_ofk`, `RotCalcAddedMassInertiaLoads_ofk`, `matmul_t_fma`, verbatim from `mhk_shim_l0.f90` (inserted by script from the file's text, as S3). They pass mesh fields and registry arrays directly (no copies when contiguous); `root(9,NumBlades)`, `top(9)`, `fm(6)`, `c(5)` are the only locals. `Transfer_Point_to_Line2` and every `SetErrStat` (same messages and routine name as the pin) stay in them.
4. **Call sites stay**: `RotCalcOutput:2491`, `:2503` are not edited; the order zero nacelle → buoyancy → nacelle drag → added mass (`:2485-2505`, audit #9) is untouched.
5. **No handle, no lifetime hook** (no persistent tables). Switches: `OFK_MHK=fortran`, `OFK_MHK_MODE=strict|fast` (else `OFK_MODE`), `OFK_MHK_NMIN` (device path, off).
6. **Gates for the shim phase**: A1 (`_MOD_` list unchanged: the three routines are private), A2, A5 (OFF and SP builds), R6 on the MHK r-tests (`MHK_RM1_Fixed`, `MHK_RM1_Floating`, `ad_MHK_RM1_Fixed`, `ad_MHK_RM1_Floating`, `py_ad_MHK_RM1_Fixed`, `MHK_RM1_Floating_MR_Linear` (fails in the pin, S2 Q7)), R7, P2 on the MHK r-tests (Intel `med` and the AMD cuda-a100 host: the probe differs there), system cases for a seabed/free-surface error (no r-test has one), and the L0 again.

## Open issues (questions)
- **Q1 (audit M1):** the pin's added-mass loads depend on the CPU through libgfortran's fused `matmul` (Intel: fused, AMD EPYC 7443: not). The port follows the process's libgfortran by a per-call probe (one 3×3 product, ~0.1 µs). Accept the probe? Report upstream (results of `RotCalcAddedMassInertiaLoads` differ between CPU vendors at the last bit)?
- **Q2:** NaN sign/payload excluded from claim 1 (L0 counts them; positions must match). Accept, as a lane-wide rule?
- **Q3:** the CUDA device path differs from the pin beyond NaN bits on non-finite inputs (12 values in `l0_mhk_nonfinite`). The device path is off by default and is a correctness path; restrict its class to finite inputs?
- **Q4:** mutations 4, 8, 44 are caught in DP and missed in SP (fused vs plain double sums and `T**4` forms that rarely survive the rounding to float). Search for an SP fixed case, or accept DP coverage?
- **Q5:** strict calls libm `fma()` (baseline ISA): added mass strict is 7× slower than fast (5.5 vs 0.8 µs per call, still 1.7× faster than the pin). Compile the fused chain with a target attribute (`fma`) and a CPU check, or keep strict simple?
- **Q6:** the blade kernel returns -2 for `NumBlNds < 2` (the pin reads the uninitialised `BlforceBroot` in the hub; unreachable: the init requires 2, `:4669`). Acceptable as a fatal error in the shim?

## Cost / status
Jobs: 2722375, 2722431 (med, mutations), 2722376 (med, timing + L0 seed 11), 2722395 (interactive_gpu, failed: OpenBLAS on the AMD host), 2722410 (interactive_gpu, CUDA L0). Interactive login-node runs: builds of the three trees, ctest DP/SP. No commits, no ledger row (orchestrator).

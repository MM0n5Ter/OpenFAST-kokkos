# gs-influence (aerodyn-step sub-unit S3)

Status: **kernel + L0 phase (2026-12-11): done; every gate of the phase PASS (host DP and SP, CUDA A100 MIG).** **Shim phase (2026-12-11, brief `2026-12-11-u5-s3-gs-influence-shim.md`): done; the serial no-Kokkos path applied, the shim wired into the `AeroDyn.f90` overlay, every system gate PASS (see "Shim phase").** Brief: `notes/agent-briefs/2026-12-11-u5-s3-gs-influence-kernel.md`. Analysis: `notes/aerodyn-step-placement.md` §9, §10 (row S3). Sibling: `tests/tower-influence/` (S2).

## What it is
The general support structure (GS) influence on the blade inflow, and the GS drag loads:
- `GSInfl`, 3 calls per step with BEM (from `SetDisturbedInflow:3386`, after the tower), on every blade node, looping over every GS member;
- `ADGS_CalcOutput`, once per `RotCalcOutput` (`:2481`), when `GSAero /= 0`.

Two host kernels behind the unchanged Fortran routines: `ofk_gs_infl_r8/_r4` (pointwise over blade nodes, sequential over members) and `ofk_gs_load_r8/_r4` (serial: members share nodes, so the accumulation order is the pin's). R-tests with a GS: `ad_5MW_GSPotent` and `ad_AWT_GSShadow` (one member each, `GSAero` off) and **`5MW_Land_QuadRotor_DLL_WSt_OLAF`** (12 members on 9 joints, `GSPotent` 1, `GSAero` on: the only r-test where the GS loads reach an output, through SubDyn). The kernel phase listed only the first two (it searched case names, not input values).

## Files
| Path | Role |
|---|---|
| `src/modules/kokkos/src/gs-influence/gs_influence.hpp` | C API and its contract |
| `…/gs_influence_common.hpp` | the `GS<R>` view of one call, declarations per mode namespace |
| `…/gs_influence_body.hpp` | the one body: per blade node, per member the pin's `getLocalGSProps` + `GSInfl_Nearest*` + `CalculateGSInfluence` + matmuls + blend; the loads |
| `…/gs_influence_strict.cpp`, `…_fast.cpp` | the two mode TUs (namespaces `ofk_gs::strict`, `ofk_gs::fast`) |
| `…/gs_influence.cpp` | per-instance handles, content check, host/device dispatch, C entry points |
| `…/ofk_gs_influence.inc` | Fortran `bind(C)` interface block, `#include`d by the shim |
| `src/modules/kokkos/ofk_kernels.cmake` | the unit's appended block: 3 sources, both TUs FMA-free |
| `tests/gs-influence/extract_oracle.py` | oracle: the pin's `:5922-5978` and `:6562-7192` extracted verbatim (first/last lines asserted), renamed `*_ref` outside strings and comments |
| `tests/gs-influence/ad_gs_types.f90` | reduced registry types (pin names, kinds, ranks) + the real ModMesh meshes |
| `tests/gs-influence/gs_shim_l0.f90` | the PORT side: the shim routines designed for the overlay, run by L0 |
| `tests/gs-influence/l0_gs.f90` | L0 driver (fixed cases, random cases, A6/A7/P6) and timing (`OFK_L0_PERF=1`) |
| `tests/gs-influence/mutate.py`, `mut.sbatch`, `r7_threads.sh`, `timing.sbatch`, `gpu_mig.sbatch`, `CMakeLists.txt` | mutations, R7, timing job, CUDA job, test tree |
| `tests/gs-influence/sys_gs.sh`, `strike_gs.sh`, `cpu_sys.sbatch`, `perf.sbatch`, `mutate_sys.py`, `mutsys.sbatch` | shim phase: system A/B harness (3 paths, per-step dumps), GS-strike case, R6/R7 job, P2/P4 job (uses `tests/tower-influence/hp_summary.py`), system mutations |

Build trees (standalone test trees, none is an OpenFAST build), `opt/build/`: `u9-gs-omp` (DP), `u9-gs-omp-sp` (SP), `u9-gs-cuda-a100` — **safe**. `u9-gs-mut`, `u9-gs-mut-sp`, copy `u9-gs-mut-root` — **unsafe** (mutants; restored after each mutation, but treat as scratch). Logs: `opt/build/u9-jobs/`.

## Contract (frozen, pin `AeroDyn.f90`; all private to module AeroDyn)
```fortran
SUBROUTINE ADGS_CalcOutput(p, u, GSInflow, m, y, ErrStat, ErrMsg )                                   ! :5922 (p: GSParameterType)
SUBROUTINE CheckGSInfl(p_GS, u, ErrStat, ErrMsg )                                                    ! :6562
SUBROUTINE GSInfl( p, p_GS, u, GSInflow, m, ErrStat, ErrMsg )                                        ! :6605
SUBROUTINE CalculateGSInfluence(p, xbar_in, ybar, zbar, W_GS, GSCd, GSTI, v_pot, v_shad)             ! :6744
SUBROUTINE getLocalGSProps(p_GS, iMem, u, GSInflow, BladeNodePosition, theta_GS_trans, W_GS, xbar, ybar, zbar, &
                           GSCd, GSTI, GSClrnc, FirstWarn_GSStrike, DisturbInflow, ErrStat, ErrMsg)   ! :6832
SUBROUTINE GSInfl_NearestLine2Element(p_GS, iMem, u, GSInflow, BladeNodePosition, r_GSBlade, theta_GS_trans, W_GS, &
                                      xbar, ybar, zbar, GSCd, GSTI, GSDiam, found)                   ! :6907
SUBROUTINE GSInfl_NearestPoint(p_GS, iMem, u, GSInflow, BladeNodePosition, r_GSBlade, theta_GS_trans, W_GS, &
                               xbar, ybar, zbar, GSCd, GSTI, GSDiam)                                 ! :7052
```
- `GSInfl` returns at once if `.not. p%hasGSMod` or both `GSPotent` and `GSShadow` are 0, **before** `CheckGSInfl`. `CheckGSInfl`'s fatal error (colocated consecutive member nodes; one message per member, concatenated) returns with nothing written.
- `GSInfl` **adds** to `m%DisturbedInflow(:,j,k)` (on top of the tower) and **overwrites** `m%GSClrnc(j,k)` for `j ≤ BladeMotion(k)%NNodes`. The add happens for every node, also when the GS contribution is 0 (`-0 + 0 = +0`).
- GS strike: on the first (k, j, member) with clearance `<= 0`, `getLocalGSProps` prints the WrScr warning (`:6879`), `GSInfl` sets the fatal "Generalized support structure strike." (`:6682`) and returns. Then `GSClrnc(j,k)` holds the minimum over the members **before** the striking one (`HUGE` if it is the first), `DisturbedInflow(:,j,k)` is not written, later nodes are untouched.
- `ADGS_CalcOutput` returns if `GSAero == 0` (Force/Moment untouched); else zeroes `y%GSLoad%Force` and `%Moment` and **accumulates** the drag at both nodes of every element, members in order (shared joint nodes get several adds). Zero-length elements are skipped by `dl == 0` (exact).
- Kinds: `TranslationDisp` is double in both builds, everything else ReKi; `p%Density` ReKi.

C API (`gs_influence.hpp`): `ofk_gs_infl_r8/_r4(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow, gsVel, gsPotent, gsShadow, consts, nPts, pts, inflow, clr, firstStrike)` and `ofk_gs_load_r8/_r4(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow, gsVel, density, nLoad, force)`.
- Member tables flattened per call by the shim (`pack_members`): `memOff(nMem+1)` 0-based slot starts, `nodeIdx/R/Cd/TI(slots)`.
- `infl` accumulates into `inflow`, writes `clr`, returns `firstStrike` (0 or the 1-based point index). Return 0; -2 if a member has < 2 nodes or a node index is outside 1..nNodes (the pin reads out of bounds there; `NElements ≥ 1` is guaranteed by the init, `:5537`); -1 on an internal error.
- `load` accumulates into `force` (the shim zeroes Force and Moment first, as the pin). Return 0, -2 (index outside 1..min(nNodes, nLoad)), -1.
- `consts = [the literal 0.1 as the caller compiles it, TwoPi, PiBy2]`. Also `ofk_gs_enabled`, `ofk_gs_free`, test hooks `ofk_gs_set_variant`, `ofk_gs_stats`.

## Classes (declared and measured)
| Output | strict | fast | CUDA (device path, off by default) |
|---|---|---|---|
| `DisturbedInflow`, `GSClrnc`, `ErrStat/ErrMsg` | **B** vs the pin: 0 differing bits, DP and SP | **B** (FMA-free by design, decision #16): 0 differing bits | ≤ 1e-12 declared; **measured worst 1.79e-16** relative to the array's max \|value\| (job 2720689); device path deterministic (two runs, same md5) |
| `GSLoad%Force/Moment` | B | B | host only |

- Both TUs are FMA-free (`-ffp-contract=off`, `--fmad=false`); fast differs only by `OFK_FAST_HOST_FLAGS` (x86-64-v3), as the tower.
- `dot_product(v_pot,v_pot) ** (0.5_ReKi*GSBlendExp)` has a REAL exponent (3.0 after folding): the pin calls libm `pow` (`nm -u` of the oracle object: `pow`; SP: `powf`). The kernel calls `Kokkos::pow(x, R(3))` = the same `pow`/`powf` on host; `x*x*x` is caught by L0 (mutation 13). On the device, CUDA `pow` is not bitwise: one more source of the ≤ 1e-12 class.

## Where it differs from the tower body (by the pin's own expressions)
- Shared verbatim with `tower_influence_body.hpp` (same pin expressions): `equal_real_nos`, `dot3`, the frame (`:7010-7033` = tower `:6397-6422`), the Bak/baseline/Powles/Eames formulas and the `max(u, -0.5)`. They are **repeated, not shared**: sharing needs a `common/` header and an edit of `tower-influence/`, which this phase may not touch (Q5).
- Different: per member slot tables (`R`, `Cd`, `TI` indexed by member node, not global node); diameter `(ep2*2)*R1 + (ep*2)*R2` (`:7002`); NearestPoint always tapers (no option 2a) with the axis from the element adjacent to the nearest node, summed in double then rounded (`:7137-7146`), not `Orientation(3,:)`; `CalculateGSInfluence` returns potential flow and shadow separately; the `|v|^6` partition-of-unity blend and the root-sum-square across members (`:6698-6726`); `min(GSClrnc, ·)` across members; the strike stops the member loop.

## Placement (decision #16) and dispatch
- **Serial calls do not start Kokkos or take the handle** (the tower's GPU-host fix, applied in the shim phase): a `GSInfl` call that runs the serial loop (no device path, no `OFK_GS_PAR_MIN`/forced threshold) and every `ADGS_CalcOutput` call run the same `run_host`/`load` body on a per-thread scratch (`P`, `Vr`, strike flags) with the member tables read from the caller's packed arrays; the structure checks (`-2`) are made per call (`check_tables`, O(slots)). Kokkos, the handle, the shadow tables and `ofk_gs_stats` are used only by the `parallel_for` and device paths. The banner then says `host threads=- (Kokkos not started by gs-influence: serial calls)`; that is what every r-test run printed (perf jobs).
- Host execution space in every build. Device path (`DefaultExecutionSpace`, same body, staging copies, tables in the handle): off by default, `OFK_GS_NMIN=n` turns it on for calls with ≥ n points. In a host build it runs on OpenMP: that is how the CPU L0 tests it.
- **Host loop: serial by default** (the tower's Q6 rule: `GSInfl` is a blade-node call and the pin's `GSInfl` has no OpenMP). `OFK_GS_PAR_MIN=<points × member slots>` turns `parallel_for` on from that size. Measured below (P4): serial wins or ties at the r-test sizes; `parallel_for` wins clearly only from about 2 000 pairs (4 members).
- `ADGS_CalcOutput`: serial host loop always (0.4–1.2 µs per call).
- L1 fails (≤ 60 blade nodes × ≤ tens of members per call, 3 calls per step); no device case at r-test sizes.

## Audit list → L0 cases (all pass, DP and SP; `tests/gs-influence/l0_gs.f90`)
| # | Trap | L0 case | Status |
|---|---|---|---|
| 2 | default-kind `0.1` in Bak (`:6780`, `:6787`) | `l0_gs_bak_s1/_s2` (240 downstream points; the SP tree checks the single literal) | pass |
| 3 | node snap `REAL(elem_position, SiKi)` + `EqualRealNos4` (`:6973-6979`) | `l0_gs_node_snap_e1/_e2` (e = 1 ± {1e-8 … 3e-5}, 0 ∓ …, 1 and 2 elements) | pass |
| 10 | `hasGSMod`, GSPotent 0/1/2 × GSShadow 0/1/2, element / end node \|zbar\| < 1 and ≥ 1 | `l0_gs_branches_p{0,1,2}s{0,1,2}`, `l0_gs_hasgs_off`, `l0_gs_none_none` (colocated nodes: the pin returns before `CheckGSInfl`), `l0_gs_nmem0` (no members: +0 added to -0 inflow) | pass |
| 18 | `HUGE` sentinels, `EqualRealNos(denom,0)` guards, cut-offs | `l0_gs_guards_degenerate` (axial and zero wind), `_near_axial` (den = 1e-15 / 1e-7: EqualRealNos true, `==` false), `_boundary` (clearance exactly 20 D and 0.01 D), `_powles_exact` (\|ybar\| = denom exactly, zero inflow component), `_eames_ti0` (NaN into `max`), `_nonfinite`/`_rev` (1e30, 1e200, Inf, NaN points; a member with NaN radius first and second: `min(GSClrnc, NaN)` both ways) | pass |
| 19 | GS strike: fatal, warning, partial `GSClrnc` | `l0_gs_strike_1` (member 1: GSClrnc = HUGE), `_2` (member 2: GSClrnc = member 1's), `_3` (clearance exactly 0) | pass |
| – | `CheckGSInfl` messages | `l0_gs_check_1` (two members with colocated nodes: both messages), `_2` (1e-17 apart) | pass |
| 24 (tower) | `r_GSBlade` written by every on-element element (`:6992`): clearance from the last one, diameter from the nearest | `l0_gs_rlast` (bent member) | reproduced (pin behaviour kept, Q1) |
| 25 (tower) | first minimum in both searches (`:6995`, `:7108`) | `l0_gs_tie_order1/2` (two elements at exactly equal distance, both member orders), `_order3` (two nodes at exactly equal distance) | pass |
| GS-1 (new) | `\|v\|^6` blend via libm `pow`, RSS shadow, members with zero weight | `l0_gs_blend_p{1,2}s{1,2}` (X junction of 4 members, 2 parallel members, a far member) | pass |
| GS-2 (new) | loads: shared nodes, `dl == 0` skip, `GSAero = 0` leaves Force/Moment | `l0_gs_load_1/_2` | pass |
| 20 | `NWTC_VerboseLevel` print in `GSInfl_NearestPoint` (`:7122`) | not reproduced (no numeric effect) | open, Q2 |

Random cases (`OFK_L0_SEED`, `OFK_L0_CASES`, default 300; seeds 1, 3, 5, 7, 11 run): 0–5 members of 1–8 elements, joints shared with earlier members (50%), reversed member node lists (15%), random R/Cd/TI per slot, displacements, velocities, 4% zero / 4% axial relative wind, every GSPotent/GSShadow pair, `hasGSMod` off (5%), `GSAero` on (70%), 1–3 blades × 1–20 nodes inside the structure's box ±25 (10% within 6 of a node: strikes occur), random initial `DisturbedInflow` and loads. Each case runs `GSInfl` and `ADGS_CalcOutput` in all variants (strict/fast × serial/parallel_for/device path for `GSInfl`; strict/fast for the loads).

**Ref vs ref per case first: 0 differences in every run.**

## Gates of this phase
| Gate | Result | Evidence |
|---|---|---|
| L0 claim 1, DP (strict = pin, bitwise, every output incl. ErrStat/ErrMsg and untouched tails) | **PASS**: 339 cases (39 fixed incl. handles + 300 random; the final test set, ctest on the login node; job 2719353 ran the set before the last two guard cases were sharpened) × 6 `GSInfl` variants + 2 load variants, 0 differing values; seeds 1, 3, 5, 7 (500), 11 | `u9-gs-omp` ctest 5/5 (`l0_gs`, `_seed7`, `_1thread`, `_8threads`, `_r7`); job 2719353 (med, seed 11, 8 threads) |
| L0 claim 1, SP | **PASS**: 339 cases, seeds 1, 7 (+ ctest 5/5), 0 differing values | `u9-gs-omp-sp` (pin `openfast-pin-sp` NWTC library, no `-fdefault-real-8`) |
| fast vs strict (claim 3) | **B**: 0 differing values (same comparisons) | as above |
| R7 at L0 | **PASS**: every port output bitwise identical across OMP_NUM_THREADS 1/4/8 and two processes (md5 `ae21309c…`, 1 401 184 bytes) | `r7_threads.sh` (ctest `l0_gs_r7`) |
| A3 | **PASS**: new C symbols `ofk_gs_*` only (`nm` of the 3 objects; everything else is in namespace `ofk_gs` or Kokkos/std instantiations) | `u9-gs-omp/ofk_kernels` |
| A6 at L0 | **PASS**: two instances alternated 6×, all 6 variants | `l0_gs_handles` |
| A7 at L0 | **PASS**: in-place `R` change at the same key (refresh counted: 2), member order reversed at the same key, freed key re-created; every case also reuses one `p_GS` address with new content | `l0_gs_handles`, mutations 34–35 |
| P6 at L0 | **PASS**: Kokkos allocations constant from call 2 on (incl. the refresh), host and device paths | `l0_gs_handles` (`ofk_gs_stats`) |
| A8 | **PASS**: builds against Kokkos 5.3.0 `-omp` and `-cuda-a100`; 0 compiler warnings (the one CMake note is Kokkos' "CXX extensions off") | `u9-jobs/build-omp.log`, `build-cuda-a100.log` |
| CUDA ≤ 1e-12 | **PASS**: seeds 1 and 7, 339 cases each: device variants worst 1.79e-16; host variants of the CUDA build bitwise vs the pin; A6/A7/P6 pass on the device path; R7 of the device path: dumps a/b md5 `7d4190d0…` equal (A100 MIG 3g.40gb, EPYC 7443 host) | job 2720689 (`interactive_gpu`; submitted after another lane's job freed the user's slot) |
| Mutations | **PASS**: 42 mutations; 39 caught on both trees, 1 caught in SP only (equivalent in DP), 2 more equivalent (no output can change) | `u9-jobs/ofk-gs-influence-mut.{2719270,2719421,2719575,2719595}.log` |
| Timing vs the pin | **PASS** at the r-test sizes (1.8–1.9× faster serial); P4 measured (below) | jobs 2719286 (invalid for n ≥ 3000, see below), 2719353 |

### Mutations (`mutate.py`, copy `u9-gs-mut-root`; 150 random cases + all fixed cases; DP and SP trees)
Run 1 (job 2719270) on the first test set; run 2 (job 2719421, all 42) after adding `_near_axial` and `_powles_exact`; runs 3–4 (jobs 2719575, 2719595: mutations 5 and 6) after giving `_near_axial` SP-sized `den` values (5e-6, 8e-6 at the top node) and a zero-inflow blade. **Final: every mutation that can change an output is caught on both trees, except 21 (caught in SP only, equivalent in DP); the 3 missed are equivalent.**

| # | Mutation | DP | SP | Note |
|---|---|---|---|---|
| 0, 1 | element / node search: first → last minimum | caught | caught | tie cases |
| 2 | `r_GSBlade` of the nearest element | caught | caught | `l0_gs_rlast` |
| 3 | node snap in ReKi | caught | missed: **equivalent** (ReKi = SiKi) | |
| 4 | snap at 1 dropped | caught | caught | |
| 5 | EqualRealNos tolerance ×2 | caught | caught (run 4; missed in runs 1–3) | `_near_axial` top node den = 8e-6 |
| 6 | `EqualRealNos(den,0)` → `den == 0` | caught (run 2; missed in run 1) | caught (run 3) | `_near_axial` |
| 7 | Bak offset not removed | caught | caught | |
| 8, 9 | far field `>` → `>=`, near field `<=` → `<` | caught | caught | `_boundary` |
| 10 | Powles `\|y\| < denom` → `<=` | caught (run 2; missed in run 1) | caught (run 2) | `_powles_exact` |
| 11, 12 | Eames `x > 0` dropped; `max` keeps NaN | caught | caught | |
| 13 | `pow(x,3)` → `x*x*x` | caught | caught | |
| 14 | `min(GSClrnc, c)` operand order | caught | caught | `_nonfinite_rev` (NaN radius) |
| 15, 16 | strike: striking member's clearance in GSClrnc; `<= 0` → `< 0` | caught | caught | `_strike_1/_2/_3` |
| 17 | v_result added only when nonzero | caught | caught | `l0_gs_nmem0` |
| 18 | blend exponent 4 instead of 6 | caught | caught | |
| 19 | RSS re-associated | caught | caught | |
| 20 | NearestPoint diameter R instead of 2R | caught | caught | |
| 21 | NearestPoint axis from the ReKi node table | missed: **equivalent** in DP (ReKi = double) | caught | |
| 22, 23 | NearestPoint `r` kind order; axis element choice | caught | caught | |
| 24, 25 | Cd node; TI weights swapped | caught | caught | |
| 26–29 | loads: `dl == 0` skip dropped; scalar re-associated; q2 coefficients; members reversed | caught | caught | |
| 30–32 | v_shad matmul with v_pot; Powles cos argument; NearestPoint `(2/D)*(dot/cos)` | caught | caught | |
| 33 | dispatch: last strike reported instead of the first | caught | caught | |
| 34, 35 | handle: content check ignores R; device tables not re-sent | caught | caught | A7 |
| 36 | shim: strike node's `DisturbedInflow` written before the strike test | missed: **equivalent** (the kernel never writes a striking point's inflow, so the write-back is a no-op) | missed (same) | |
| 37–41 | shim: strike node's GSClrnc not written; no CheckGSInfl; CheckGSInfl before the none/none return; Moment not zeroed; loads zeroed when GSAero = 0 | caught | caught | |

## Timing: `med`, Xeon 8480+, job 2719353; µs per call, best of 5
`GSInfl` on n blade nodes, members of nElem elements; "pin" = the pin's routines (no OpenMP in them; the same in every build); "serial" / "parfor" = the port forced to the strict serial loop / strict `parallel_for`; "default" = the shipped dispatch (serial loop; mode from `OFK_MODE`, fast here). The time of the port includes the shim (member-table pack, point pack, write-back). Points are upstream of every member (no strike, so the pin runs every point).

| case | nMem × nElem | n | pin | port serial, 1 thr | port default, 1 thr | vs pin | parfor, 8 thr | serial, 8 thr |
|---|---|---|---|---|---|---|---|---|
| `ad_5MW_GSPotent` size (GSPotent 1) | 1 × 12 | 57 | 18.09 | 10.16 | 9.77 | 1.85× | 12.72 (run 1: 6.86) | 10.24 |
| `ad_AWT_GSShadow` size (GSShadow 1) | 1 × 10 | 24 | 6.62 | 3.49 | 3.41 | 1.94× | 9.87 (run 1: 5.37) | 3.50 |
| 5MW geometry | 1 × 12 | 300 | 93.75 | 51.41 | 49.56 | 1.89× | 28.97 | 51.56 |
| 5MW geometry | 1 × 12 | 3 000 | 933.4 | 508.4 | 487.2 | 1.92× | 159.95 | 508.4 |
| 4 members (both models) | 4 × 10 | 57 | 65.92 | 33.55 | 32.72 | 2.01× | 19.37 (run 1: 12.03) | 33.63 |
| 4 members | 4 × 10 | 300 | 340.8 | 170.6 | 166.3 | 2.05× | 46.21 | 170.6 |
| 4 members | 4 × 10 | 3·10⁴ | 34 071 | 17 040 | 16 653 | 2.05× | 2 456 | 17 057 |

`ADGS_CalcOutput` (GSAero on): pin 0.78 µs → port 0.43 µs (1 member), 2.5 → 1.15 µs (4 members).
- **One thread:** the port's serial loop is 1.8–2.0× faster than the pin at every size: the per-node tables (`Position + TranslationDisp`, relative wind) are computed once per call instead of once per point, member and element (same expressions, same bits).
- **P4 (host dispatch, 8 threads):** at the r-test sizes `parallel_for` is not a reliable gain: AWT (24 × 11 = 264 pairs) loses in both runs (5.37 / 9.87 vs 3.5 µs); 5MW (57 × 13 = 741 pairs) wins in run 1 (6.86 vs 10.27) and loses in run 2 (12.72 vs 10.24): the OpenMP region cost varies by node load. From about 2 000 pairs (4 members × 57 points) it wins in both runs (12.0 / 19.4 vs 33.6). The default stays **serial** (Q6 rule; no OpenMP region the pin did not open); `OFK_GS_PAR_MIN ≈ 2000` is the measured switch-over for larger structures (Q4).
- Run 1 (job 2719286) is **invalid for n ≥ 3 000**: its points included GS strikes, and the pin returns at the first strike (721 µs at both 3 000 and 30 000 points). Fixed by placing the points upstream; the perf driver now prints a warning if the pin's call ends with an error. Run-1 rows below 3 000 points agree with run 2 within 2% (serial).
- Device: not measured (L1 fails; no device case at these sizes).

## Shim design (next phase; text only, nothing in `AeroDyn.f90` is changed in this phase)
The L0 port side `tests/gs-influence/gs_shim_l0.f90` holds the exact bodies. In the overlay `src/modules/aerodyn/src/AeroDyn.f90`:

1. **Module specification part**: the S2 shim already added `use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long`. After S2's `#include "tower-influence/ofk_tower_influence.inc"` block add
   ```fortran
   #ifdef OPENFAST_KOKKOS
   #include "gs-influence/ofk_gs_influence.inc"
   #ifdef OPENFAST_DOUBLE_PRECISION
   #define OFK_GS_INFL ofk_gs_infl_r8
   #define OFK_GS_LOAD ofk_gs_load_r8
   #else
   #define OFK_GS_INFL ofk_gs_infl_r4
   #define OFK_GS_LOAD ofk_gs_load_r4
   #endif
   #endif
   ```
   Include path: ofk_kernels' public include directory, inherited by `aerodynlib` (no CMake change).
2. **`GSInfl` (pin `:6605`)**: at the top of the executable part, before `ErrStat = ErrID_None`:
   ```fortran
   #ifdef OPENFAST_KOKKOS
      if (ofk_gs_enabled() /= 0) then
         call GSInfl_ofk( p, p_GS, u, GSInflow, m, ErrStat, ErrMsg )
         return
      end if
   #endif
   ```
   The pin's body stays below unchanged (`OFK_GS=fortran`, and the `OPENFAST_KOKKOS=OFF` build). `GSInfl_ofk` = `gs_shim_l0.f90`'s verbatim, a new private routine after `GSInfl_NearestPoint`. It: returns on `.not. p%hasGSMod` and on none/none (before `CheckGSInfl`, as the pin); calls the module's `CheckGSInfl` (fatal → return); counts the blade nodes (0 → return); packs in automatic arrays inside a `block` the member tables (`pack_members`), the points `Position + TranslationDisp` (the pin's expression `:6667`) and the current `m%DisturbedInflow(:,j,k)`, in (k, j) order; one `OFK_GS_INFL` call with key `p_GS`; `rc /= 0` → fatal "ofk_gs_infl failed (code n)."; write-back in (k, j) order: `GSClrnc(j,k) = clr(i)`; at `i == firstStrike` the pin's WrScr text, fatal "Generalized support structure strike.", return; otherwise `DisturbedInflow(:,j,k) = infl(:,i)`.
3. **`ADGS_CalcOutput` (pin `:5922`)**: the same 6-line switch calling `ADGS_CalcOutput_ofk(p, u, GSInflow, m, y, ErrStat, ErrMsg)`: return on `GSAero == 0`; zero Force and Moment (pin `:5946-5947`); `OFK_GS_LOAD` with `y%GSLoad%Force`; `rc /= 0` → fatal.
4. **`pack_members`** (new private helper): flattens `p_GS%Members(:)` in member order (`memOff`, `NodeIndx`, `R`, `Cd`, `TI`); cost O(slots) per call (13 slots in the r-tests).
5. **Lifetime**: one handle per `p_AD%GS` address (shared by the rotors; scratch grows to the largest rotor once), LRU-capped at 64, finalize hook. Optionally `call ofk_gs_free(p%GS)` in `AD_End`.
6. **Switches**: `OFK_GS=fortran`; `OFK_GS_MODE=strict|fast` (else `OFK_MODE`); `OFK_GS_PAR_MIN` (pairs; default serial); `OFK_GS_NMIN` (device path, off); `OFK_GS_PROFILE=1`.
7. **Call sites stay**: `SetDisturbedInflow:3386` (`GSInfl`) and `RotCalcOutput:2481` (`ADGS_CalcOutput`) are not edited. No overlap with S2's lines (`:5981-6556`) or S4's (`:3323-4282`); the `#include` sits next to S2's in the specification part (merge through the lane owner, §11).
8. **Gates for the shim phase**: A1 (`_MOD_` list unchanged: the two new routines and `pack_members` are private), A2, A5 (OFF and SP builds), R6 on `ad_5MW_GSPotent`, `ad_AWT_GSShadow` (+ the ctest set of S2), R7, P2 on the two GS r-tests (fomp and the cuda-a100 host), a system GS-strike case (no r-test has one: build it like S2's `strike.sh`, a blade passing through an enlarged GS member), and the L0 again.

## Shim phase (2026-12-11)
**Kernel change first (the tower's GPU-host fix, `gs_influence.cpp`, dispatch only; strict/fast arithmetic unchanged):** serial calls bypass Kokkos and the handle (see "Placement"). **L0 change (said here because it is a test edit):** `l0_gs_handles` asserted 12 handle-path calls per instance (6 `GSInfl` + 6 loads) for every variant; now loads never take the handle, so the A6/A7/P6 counts are checked on the handle variants only (`parallel_for`, device) with 6 calls, and the serial variants must create **no** handle (`ofk_gs_stats` returns 1 for both keys). Outputs are still compared for all 6 variants. New L0 mutations 42–45 (serial path: `Vr` aliases `P` in the scratch; last strike reported; radius read from `Cd`; loads: `Cd` read from `TI`).

**Overlay change** (`src/modules/aerodyn/src/AeroDyn.f90`, 159 lines added, 0 removed; the `OFK_ADW`, `OFK_WW`, `OFK_TWR` blocks untouched): the `#include "gs-influence/ofk_gs_influence.inc"` + `OFK_GS_INFL`/`OFK_GS_LOAD` macros after S2's block in the specification part; the 6-line `ofk_gs_enabled()` switch at the top of the executable parts of `ADGS_CalcOutput` and `GSInfl`; `GSInfl_ofk`, `ADGS_CalcOutput_ofk`, `pack_members` after `GSInfl_NearestPoint` under `#ifdef OPENFAST_KOKKOS`, **verbatim** from `gs_shim_l0.f90` (inserted by script from the file's text). The iso_c_binding `use` is S2's. No CMake change. `OFK_GS=fortran` runs the pin's body in the same binary. Accepted (orchestrator, mirrors S2): Q1 clearance quirk reproduced, Q2 verbose print not reproduced, Q3 fatal error on a malformed member, Q6 fast mode kept.

Build trees (`opt/build/`): `ov9-omp` (all targets, ctest), `ov9-fomp` (`aerodyn_driver openfast`), `ov9-off` (`aerodynlib`), `ov9-sp` (omp, `DOUBLE_PRECISION=OFF`, `aerodyn_driver`), `ov9-cuda-a100` (`aerodyn_driver openfast`): **safe**. `u9-gs-mutsys`, `u9-gs-mutsys-root` (system mutants), `u9-gs-mut*` (L0 mutants): **unsafe**. Logs `opt/build/u9-jobs/`, outputs `opt/build/u9-<what>-<job>/`.

**System cases** (`sys_gs.sh`; each run as `OFK_GS=fortran`, all pin paths `OFK_GS=fortran OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran`, default; every output file + the `OFK_ADW_DUMP` per-step dump of `DisturbedInflow`): `gspot`, `gsshad` (the two r-tests as shipped), `gsmix` (5MW with GSPotent 2 = Bak, GSShadow 2 = Eames, GSAero on, 3 members sharing joints, one reversed; TwrPotent 1 on a half-diameter tower because the pin writes `BNClrnc` only with tower influence on, `AeroDyn_IO.f90:2350`; outputs `B{1,2,3}N{1,2,3}Clrnc` read 3.37–4.38 m), `awtmix` (AWT with GSPotent 1, GSShadow 2, GSAero on, same tower trick), `quad` (`5MW_Land_QuadRotor_DLL_WSt_OLAF`, TMax 2; its full 5 s run is in R6), `combined` (no GS). Every case printed the `[ofk_gs]` banner except `combined` (no GS: the kernel is never called). **GS strike** (`strike_gs.sh`): `ad_5MW_GSPotent` with the member's bottom diameter ×6.5, TMax 4 s; scan: ×5 never strikes, ×6.5 strikes at t = 1.025 s (row 82 of 320), ×8 at row 74; any factor ≥ 3 on the **top** diameter strikes at t = 0 at the blade roots (that is why only the bottom is scaled).

### Gates (shim phase)
| Gate | Result | Evidence |
|---|---|---|
| Build | **PASS** ov9-omp/fomp/off/sp/cuda-a100, 0 errors | `u9-jobs/build-ov9.log` |
| Unit L0 (after the fix) | **PASS** 5/5 ctest DP and SP (`u9-gs-omp`, `u9-gs-omp-sp`): 339 cases, 0 differing values, ref-vs-ref 0, `l0_gs_handles` pass | login node |
| L0 dispatch mutations | **PASS** 7/7 caught on both trees: 33–35 (handle path, as before) and new 42–45 (serial path) | job 2720817 |
| Sibling harnesses | **PASS** tower L0 5/5 (`u8-twr-omp`, not rebuilt); `sys_twr.sh` 14/14 (13 cases + strike); `l0_adw.sh` 19/19; `l0_ww.sh` 11/11 (on ov9-omp) | job 2720972 |
| Class B / A, system (R6 outputs) | **PASS**: 561 output files per ctest run; default vs `OFK_GS=fortran` strict and fast, vs all pin paths strict: **2 differ in every pair**, the two `.ModeShapeVTK.chkp` checkpoint files that change between any two runs (as in S2, also fortran vs fortran there); every other file bitwise | job 2720972 (`u9-sys-2720972/cmp.*.log`) |
| Class B / A, GS cases (`sys_gs.sh`) | **PASS** 6/6 at strict 1 thread and at fast 8 threads, DP: 0 differing files default vs `OFK_GS=fortran` and vs all pin paths, adw dump included (`quad` dump 1.8 GB) | job 2720972 |
| GS strike | **PASS** (DP strict 1 thr, DP fast 8 thr, SP): both rc 1, the warning + "…SetDisturbedInflow:GSInfl:Generalized support structure strike." (2 lines each) in `Dvr_TimeStep`, masked stdout identical (fortran vs fortran also identical), same abort row 82 (t = 1.025 s), output files byte-identical | job 2720972; `u9-jobs/sysgs-sp.verdicts` |
| SP build | **PASS**: `ov9-sp`, gspot, gsshad, gsmix, awtmix, combined, strike: 0 differing files, all three paths | `u9-jobs/sysgs-sp.verdicts` |
| A1 | **PASS**: ' T ' `_MOD_` symbols of `libaerodynlib.a`: ov-pin 787 = ov9-off 787 (same set); ov9-omp 790, none missing, the 3 added are 4b's (`fvw_subs`); `GSInfl_ofk`, `ADGS_CalcOutput_ofk`, `pack_members` private | `u9-jobs/a1.*.txt` |
| A2 | **PASS**: `AeroDyn.f90` preprocesses to the pin without `OPENFAST_KOKKOS` (709 lines under `#ifdef`, S1/4b/S2 included) | `tests/circulation-solve/a2.sh` |
| A5 | **PASS**: 76 `.mod` identical; `AeroDyn.f90.o` differs in 3 of 101 734 lines, all source-line immediates of runtime I/O calls (the include shifts line numbers; same class as S1/4b/S2); FVW objects as before (4b) | `u9-jobs/a5.log` |
| A6 | **PASS**: `quad` (4 rotors; `GSInfl` is called per rotor with the one `p_AD%GS`, pin `:3386`) bitwise default = fortran = all pin paths; with the serial default no handle exists at all; the handle path is checked at L0 (`l0_gs_handles`, two instances alternated) | job 2720972 |
| R6 | **PASS**: 63 tests, 61/63 in all six runs (default/fortran × strict/fast, all pin paths strict, default fast 8 threads), same pass/fail set; the 2 failures are the pin's own (`5MW_Land_BD_Linear`, `MHK_RM1_Floating_MR_Linear`, S2 Q7) | job 2720972 |
| R7 | **PASS**: ctest default fast 1 thread vs 8 threads: 561 files, only the 2 checkpoint files differ (`5MW_Land_QuadRotor_DLL_WSt_OLAF` outputs included); perf jobs: run 1 = run 2 for every case and config. Note: the `R7` lines of job 2720972 compare `sys_gs.sh` strict-1-thread vs fast-8-threads (a script slip: mode and threads changed together); the 5 driver cases are equal even so, `quad` differs (2 files) because OLAF's fast mode is not class B to strict (other units); not a thread effect, see the ctest pair | jobs 2720972, 2721197, 2721198 |
| Shim mutations (system) | **7 of 9 caught**; the 2 missed are unobservable at system level (the strike aborts) and caught at L0 (36 equivalent, 37) | jobs 2720973 (0–5), 2721196 (6–8) |
| P2/P4 | **PASS** (no case slower outside the noise; table below) | jobs 2721197, 2721198 |

### System mutations (`mutate_sys.py`, copy `u9-gs-mutsys-root`, tree `u9-gs-mutsys`)
| # | Mutation | Result |
|---|---|---|
| 0 | write-back: `DisturbedInflow` of the strike node written before the strike test | missed: **unobservable** (the caller aborts on the fatal strike; the kernel never writes a striking point's inflow, so it is also a no-op); L0 mutation 36 (equivalent) |
| 1 | write-back: points reversed (`nPts+1-i`) | caught (gspot, gsmix, strike) |
| 2 | strike member: strike test dropped | caught (strike) |
| 3 | strike member: `GSClrnc` of the strike node written after the strike test | missed: **unobservable** (differs only at the aborting call); caught at L0 (mutation 37) |
| 4 | accumulate vs overwrite: `GSInfl_ofk` starts from zero instead of `DisturbedInflow` | caught (gspot, gsshad) |
| 5 | accumulate vs overwrite: `ADGS_CalcOutput_ofk` does not zero `GSLoad%Force` | caught (quad) |
| 6 | member packing order reversed | caught (gsmix, quad) |
| 7 | packing: radius table from `Cd` | caught (gspot, gsshad, quad) |
| 8 | blade points without `TranslationDisp` | caught (gspot, gsshad) |

### Timing (P2/P4): interleaved, 5 repetitions, `OFK_MODE=fast`, wall s, median [min–max]; "n.d." = ranges overlap
| Case | med `omp` 1 thr: fortran → default | med `fomp` 8 thr: fortran → default | cuda-a100 host, 2 thr (= physical cores): fortran → default |
|---|---|---|---|
| `ad_5MW_GSPotent` | 2.053 [2.046–2.084] → 1.993 [1.987–2.019] **−2.9% sep.** | 2.090 [2.068–2.095] → 2.019 [2.015–2.049] **−3.4% sep.** | 2.343 [2.295–2.370] → 2.259 [2.241–2.350] −3.6% n.d. |
| `ad_AWT_GSShadow` | 1.067 [1.048–1.075] → 1.036 [1.033–1.045] **−2.9% sep.** | 1.071 [1.068–1.090] → 1.049 [1.037–1.064] **−2.1% sep.** | 1.264 [1.213–1.307] → 1.228 [1.199–1.279] −2.8% n.d. |
| `5MW_Land_QuadRotor_DLL_WSt_OLAF` | 88.12 [77.84–92.24] → 79.59 [76.97–99.21] −9.7% n.d. | 45.97 [39.92–51.10] → 46.75 [39.25–53.63] +1.7% n.d. | 32.26 [32.13–41.13] → 31.03 [29.68–40.08] −3.8% n.d. |
| `5MW_Land_DLL_WTurb` (no GS) | 18.661 [18.461–19.039] → 18.497 [18.448–18.796] −0.9% n.d. | 18.740 [18.570–19.237] → 18.765 [18.661–19.240] +0.1% n.d. | 17.802 [17.726–19.203] → 17.822 [17.778–18.047] +0.1% n.d. |

Jobs 2721197 (med csr063, `Cpus_allowed_list 40-47`, node load ≈ 60) and 2721198 (interactive_gpu ga130, `8-9,56-57` = 2 physical cores, load ≈ 10). Every default run bitwise = its fortran run, run 1 = run 2, rc 0. The two GS driver r-tests are faster with ranges separated on med (their runs are 1–2 s, mostly initialisation); the quad case's spread (±15%) is larger than any GS effect; no case is slower with separated ranges anywhere. The medians that are higher (+1.7%, +0.1%, +0.1%) are inside overlapping ranges: **not distinguishable**. P4 from the ctest sums (job 2720972, `-j 8`, noisy): default vs fortran 1667.0 vs 1672.8 s strict, 1597.3 vs 1607.0 s fast; four tests above 1.10× in the strict pair only (`py_ad_*`, `WP_Stationary_Linear`: no GS in three of them, concurrency noise), none in the fast pair.

## Open issues (questions)
- **Q8 (new):** no r-test reaches `ADGS_CalcOutput` through an aerodyn_driver output (`GSLoad` is mapped only in the glue code); only `5MW_Land_QuadRotor_DLL_WSt_OLAF` (GSPotent 1, no shadow) shows the loads. The Bak/Eames/Powles paths at system level come from the constructed `gsmix`/`awtmix` cases only. Add a constructed glue case with GSShadow on, or rely on L0?
- **Q1 (pin behaviour):** as the tower's #24, `GSClrnc` uses the last on-element element's `r_GSBlade` with the nearest element's diameter (`:6992`, `:6875`). Reproduced (class B). Report upstream together with the tower's Q1?
- **Q2:** the `NWTC_VerboseLevel == NWTC_Verbose` print in `GSInfl_NearestPoint` (`:7122`) is not reproduced (needs a point whose distances to all member nodes overflow or are NaN; no numeric effect). Same decision as the tower's Q3?
- **Q3:** `rc = -2` (fatal in the shim) for a member with fewer than 2 nodes or a node index outside the mesh. The pin reads out of bounds there; unreachable from valid input (`NElements ≥ 1`, `:5537`). Acceptable?
- **Q4:** host dispatch default serial (Q6 rule) although `parallel_for` won once at the 5MW size on med; measured switch-over ≈ 2 000 pairs. Keep serial, or default `OFK_GS_PAR_MIN = 2000` on hosts with Fortran `OPENMP=ON`?
- **Q5:** `equal_real_nos`, `dot3`, the frame and the influence formulas are textually the tower's. Factor them into `src/modules/kokkos/src/common/` (an edit of `tower-influence/`, with its L0 re-run) in a later clean-up?
- **Q6:** fast mode is arithmetic-identical to strict (FMA-free), as the tower's Q5: kept for uniformity.
- **Q7:** the GS strike leaves `GSClrnc` at the strike node = minimum over the earlier members (`HUGE` when the first member strikes); the port reproduces it, but no output can show it (every caller aborts).



## Cost / status
Jobs: 2719270, 2719421 (med, mutations), 2719286, 2719353 (med, timing), 2720689 (interactive_gpu, CUDA). No commits, no ledger row (orchestrator).
Shim phase jobs: 2720817 (med, L0 dispatch mutations), 2720972 (med, R6/class B/R7/sys_gs/sibling harnesses), 2720973 + 2721196 (med, system mutations; 2720973 stopped at mutation 6 on a non-unique pattern, fixed and re-run as 2721196), 2721197 (med, P2/P4), 2721198 (interactive_gpu, cuda-a100 host P2/P4). No commits, no ledger row (orchestrator).

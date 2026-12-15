# tower-influence (aerodyn-step sub-unit S2)

Status: **kernel + L0 phase done; shim phase (2026-12-11): shim wired, system gates run, one FAIL (P4 on the cuda-a100 host, below) and Resume open.** Shim brief: `notes/agent-briefs/2026-12-11-u5-s2-tower-influence-shim.md`. Owner lane: aerodyn-step. Brief: `notes/agent-briefs/2026-12-11-u5-s2-tower-influence-kernel.md`. Analysis: `notes/aerodyn-step-placement.md` §5–§10.

## What it is
The tower's potential-flow and shadow disturbance of the inflow at a set of points:
- on the blade nodes: `TwrInfl`, 3 calls per step with BEM, from `SetDisturbedInflow`;
- on the OLAF wind points: `TwrInflArray` on `r_wind`, size(u)+1 calls per step, wake-scale;
- on the sector points: `TwrInflArray` per node, with `SectAvg`.

One pointwise kernel, `ofk_twr_infl_r8/_r4`, behind the unchanged Fortran routines. It is the only routine of the AeroDyn step with a wake-scale input, and the only one with a device path.

## Files
| Path | Role |
|---|---|
| `src/modules/kokkos/src/tower-influence/tower_influence.hpp` | C API and environment switches |
| `…/tower_influence_body.hpp` | the one body: per point, the pin's `getLocalTowerProps` + `TwrInfl_Nearest*` + `CalculateTowerInfluence` + matmul |
| `…/tower_influence_strict.cpp`, `…_fast.cpp` | the two mode TUs (namespaces `ofk_twr::strict`, `ofk_twr::fast`) |
| `…/tower_influence.cpp` | per-instance handles, content check, host/device dispatch, C entry points |
| `…/ofk_tower_influence.inc` | Fortran `bind(C)` interface block, `#include`d by the shim (the L0 shim and the future overlay) |
| `src/modules/kokkos/ofk_kernels.cmake` | the unit's entry: 3 sources; strict and fast are both FMA-free |
| `tests/tower-influence/extract_oracle.py` | oracle: the pin's routines extracted verbatim by line range (asserted), renamed `*_ref` outside string literals |
| `tests/tower-influence/ad_twr_types.f90` | reduced registry types (only the fields used; pin names, kinds and ranks) + the real ModMesh meshes |
| `tests/tower-influence/twr_shim_l0.f90` | the PORT side: the shim blocks designed for the overlay, run by L0 |
| `tests/tower-influence/l0_twr.f90` | L0 driver (fixed cases, random cases, A6/A7/P6) and timing (`OFK_L0_PERF=1`) |
| `tests/tower-influence/mutate.py`, `r7_threads.sh`, `timing.sbatch`, `gpu_mig.sbatch`, `CMakeLists.txt` | mutation check, R7, P1/P4 job, CUDA job, test tree |

Build trees (all standalone, none is an OpenFAST build): `opt/build/u8-twr-omp` (DP), `u8-twr-omp-sp` (SP), `u8-twr-cuda-a100`, `u8-twr-mut` + `u8-twr-mut-sp` (mutation trees on the copy `u8-mut-root`). Job logs: `opt/build/u8-jobs/`.

## Contract (frozen, pin `AeroDyn.f90`; all private to module AeroDyn)
```fortran
subroutine CheckTwrInfl(u, ErrStat, ErrMsg)                                               ! :5981
subroutine TwrInfl( p, u, RotInflow, m, ErrStat, ErrMsg )                                 ! :6015
subroutine TwrInflArray( p, u, RotInflow, m, Positions, Inflow, ErrStat, ErrMsg )         ! :6086
function   CalculateTowerInfluence(p, xbar, ybar, zbar, W_tower, TwrCd, TwrTI) result(v)  ! :6142
subroutine getLocalTowerProps(p, u, RotInflow, BladeNodePosition, theta_tower_trans, W_tower, xbar, ybar, zbar, &
                              TwrCd, TwrTI, TwrClrnc, FirstWarn_TowerStrike, DisturbInflow, ErrStat, ErrMsg)   ! :6219
subroutine TwrInfl_NearestLine2Element(…, r_TowerBlade, theta_tower_trans, …, TwrDiam, found)            ! :6298
subroutine TwrInfl_NearestPoint(…, r_TowerBlade, theta_tower_trans, …, TwrDiam)                          ! :6437
```
- `TwrInfl` **overwrites** `m%DisturbedInflow(:,j,k)` and `m%TwrClrnc(j,k)` for `j ≤ BladeMotion(k)%NNodes`. On the first node with clearance `<= 0` it prints the WrScr warning (`:6267`), sets the fatal error "Tower strike." (`:6067`) and returns. Then `TwrClrnc` holds values up to and including that node, `DisturbedInflow` up to the node before it.
- `TwrInflArray` **accumulates** into `Inflow(1:3, 1:size(Positions,2))` (`:6134`) where `DisturbInflow`, and leaves it untouched elsewhere. It never raises a strike (`FirstWarn_TowerStrike = .false.`, `:6117`). `getLocalTowerProps`' status is discarded (`:6130`; it is always `ErrID_None`).
- Both call `CheckTwrInfl` first. Its fatal error (colocated consecutive tower nodes) returns with nothing written.
- Callers: `SetDisturbedInflow:3376` (TwrInfl), `SetSectAvgInflow:3520` (TwrInflArray on `reshape(r_A,(/3,1/))` and the section `m%SectAvgInflow(:, j:j, k)`), `SetInputsForFVW:4229` (TwrInflArray on `m%FVW%r_wind`, `m%FVW_u(tIndx)%V_wind`).

C API (`tower_influence.hpp`): `ofk_twr_infl_r8/_r4(key, nTwr, nElem, elemNodes, twrPos, twrDisp, twrOri3, twrInflow, twrVel, twrDiam, twrCd, twrTI, twrPotent, twrShadow, consts, nPts, pts, inflow, clr)`.
- It accumulates into `inflow` and writes `clr` (optional). It returns 0, or -2 if `nTwr < 1` with points (the pin reads out of bounds there), or -1 on an internal error.
- Also `ofk_twr_skew_r8/_r4` (audit #8), `ofk_twr_enabled`, `ofk_twr_free`, and the test hooks `ofk_twr_set_variant` and `ofk_twr_stats`.
- `consts = [the literal 0.1 as the caller compiles it, TwoPi, PiBy2]` (flag-dependent and run-time constants come from Fortran).
- Kinds: `TranslationDisp` and `Orientation` are double in both builds. Everything else is ReKi.

## Classes (declared and measured)
| Output | strict | fast | CUDA (device path) |
|---|---|---|---|
| `inflow` (DisturbedInflow / Inflow), `clr` (TwrClrnc) | **B** vs the pin (OPENMP=OFF): measured 0 differing bits, DP and SP | **B** (FMA-free by design, decision #16): 0 differing bits | ≤ 1e-12 declared; **measured worst 1.29e-16** relative to the array's max \|value\| (jobs 2715012, 2715234) |
| skew projection | B | B | host only |

- There are no reductions and no order to change. The fast TU differs from strict only by `OFK_FAST_HOST_FLAGS` (`-march=x86-64-v3`) with `-ffp-contract=off`, the same choice as unit 4a's F0.
- FMA would be the only thing fast could add. It is not used: class B is the decision.
- On the device, `--fmad=false` in both TUs. What remains are the CUDA `cos`/`exp` ulps.

## Placement (decision #16) and what was measured
- Host execution space by default, in every build, CUDA builds included.
- Host: a serial loop below `OFK_TWR_PAR_MIN` = 384 point×tower-node pairs; `parallel_for(RangePolicy<DefaultHostExecutionSpace>)` from there on, if there is more than one host thread.
- Device path (`DefaultExecutionSpace`): off by default. `OFK_TWR_NMIN=n` switches it on for calls with ≥ n points. It uses the same body with staging copies. Its tables live in the handle (P6: allocated once, then content-checked).
- In a host build the device path runs on OpenMP, which is how the CPU L0 tests it.
- L1 fails for the blade-node calls and holds for `r_wind`. L3 holds for `r_wind` only once `V_wind` is device-resident (IfW lane, phase 2). L4 holds.

## Audit list → L0 cases (all pass, DP and SP; `tests/tower-influence/l0_twr.f90`)
| # | Trap | L0 case | Status |
|---|---|---|---|
| 1 | the `!$OMP` loop (`schedule(runtime)`, discarded per-point status) | `l0_twr_array_threads` (20 000 points), every case runs the pin's `-fopenmp` copy (`TwrInflArray_rom`) vs `_ref`; ctest at 1 and 8 threads; R7 | pass |
| 2 | default-kind `0.1` in the Bak model | `l0_twr_bak_s1/_s2` (240 downstream points; SP tree checks the single literal) | pass |
| 3 | node snap `REAL(elem_position, SiKi)` + `EqualRealNos4` | `l0_twr_node_snap_n2/_n4` (e = 1 ± {1e-8 … 3e-5}, 0 ∓ {1e-8 … 1e-5}, 1 and 3 elements) | pass |
| 8 | mixed-kind `dot_product` in the Skew_Mod projection | `l0_disturbed_skew` + every case (`ofk_twr_skew` vs the pin's `:3391-3397`) | pass |
| 9 | Array accumulates, TwrInfl overwrites | `l0_twr_accum` (nonzero initial inflow, untouched tail columns and `j > NNodes`), `l0_twr_accum_noncontig` (twice, through non-contiguous sections), `l0_twr_empty` | pass |
| 10 | TwrPotent 0/1/2 × TwrShadow 0/1/2 × element / node 2a / node 2b (\|zbar\| < 1 and ≥ 1) / base | `l0_twr_branches_p{0,1,2}s{0,1,2}` (kinked tower) | pass |
| 18 | `HUGE` sentinels, `EqualRealNos` guards | `l0_twr_guards_degenerate` (wind along the axis, zero wind, -0 inflow), `_boundary_s1/_s2` (clearance at 20 D), `_exact1` (clearance = 0.01 D exactly), `_exact2` (Powles \|y\| = denom exactly), `_eames_ti0` (NaN into `max`), `_nonfinite` (1e30, 1e200 (overflow → node 1 fallback), Inf, NaN coordinates) | pass |
| 19 | tower strike: fatal in TwrInfl, never in TwrInflArray, warning printed | `l0_twr_strike_1` (inside), `_2` (clearance exactly 0) | pass |
| – | `CheckTwrInfl` zero-length element | `l0_twr_check_1` (colocated), `_2` (1e-17 apart) | pass |
| **24 (new)** | `r_TowerBlade` is written for **every** on-element element (`:6381`), so the clearance (`:6261`) uses the **last** on-element element's vector with the **nearest** element's diameter | `l0_twr_rlast` (bent tower, points projecting on both elements) | reproduced (pin behaviour kept) |
| **25 (new)** | first minimum in both searches (`<`, `:6384`, `:6485`) | `l0_twr_tie_order1/2` (two mirrored elements at exactly equal distance, both table orders), `_order3` (two end nodes at exactly equal distance) | pass |
| 20 | `NWTC_VerboseLevel` print in `TwrInfl_NearestPoint` (`:6498`) | not reproduced by the kernel (no numeric effect; only printed with `NWTC_Verbose`) | open question Q3 |

Random cases (`OFK_L0_SEED`, `OFK_L0_CASES`, default 300; seeds 1, 3, 5, 7, 11 run):
- towers of 1–60 nodes with lean, displacement, velocity and tilted axes;
- shuffled, reversed or partial element tables;
- every TwrPotent/TwrShadow combination;
- zero or axial relative wind at 4% of the nodes;
- points from inside the tower to 30 D away, above the top and below the base;
- random `DisturbedInflow` and hub DCM for the skew.

**Ref vs ref per case first: 0 differences in every run.**

## Gates of this phase
| Gate | Result | Evidence |
|---|---|---|
| L0 claim 1, DP (strict = pin, bitwise, every case, every output, ErrStat/ErrMsg) | **PASS**: 334 cases × 6 variants (strict/fast × serial/parallel_for/device path), 0 differing values | `u8-twr-omp` ctest (`l0_twr`, `_seed7`: 534 cases, `_1thread`, `_8threads`); job 2715011 (med, seed 11, 8 threads) |
| L0 claim 1, SP build of the test tree | **PASS**: 334 cases (seeds 1, 7), 0 differing values | `u8-twr-omp-sp` (pin `openfast-pin-sp` NWTC library, no `-fdefault-real-8`) |
| fast vs strict (claim 3) | **B** (0 differing values; same comparison) | as above |
| R7 at L0, threads and processes | **PASS**: all port outputs bitwise identical across OMP_NUM_THREADS 1/4/8 and two processes (md5 of the dump). CUDA device path: two runs with the same md5 | `u8-twr-omp` ctest `l0_twr_r7`; job 2715234 (`dump a/b`) |
| A3 | **PASS**: new C symbols are `ofk_twr_*` only (`nm`) | `u8-twr-omp/ofk_kernels` objects |
| A6 at L0 (two handles interleaved) | **PASS**: two instances a, b alternated 6×, host and device paths | `l0_twr_handles` |
| A7 at L0 (content check) | **PASS**: in-place `TwrDiam`/`TwrCd` change at the same key (refresh counted), element table reversed at the same key, copy of `p` at a new key, freed key reused; every case also reuses one `p` address with new content | `l0_twr_handles`, mutations 29–30 |
| P6 at L0 (no allocation after the first call) | **PASS**: Kokkos allocations (bytes > 0) constant from call 2 on, host and device paths | `l0_twr_handles` (`ofk_twr_stats`) |
| A8 | **PASS**: builds against Kokkos 5.3.0 `-omp` and `-cuda-a100` (0 warnings in the CUDA build log) | `u8-twr-omp.build.log`, `u8-twr-cuda-a100.build.log` |
| CUDA ≤ 1e-12 | **PASS**: worst 1.29e-16; host variants of the CUDA build stay bitwise. The first run (2715012) failed only in `l0_twr_handles`, because that test compared the device path bit for bit regardless of `OFK_L0_RTOL`. It was fixed to apply the declared bound on the device path only, and re-run in 2715234. | jobs 2715012, 2715234 (`interactive_gpu`, A100 MIG 3g.40gb) |
| Mutations | 31 on the final code (run 3). DP: **25 caught**. SP: mutations 19 and 21 caught there (they are equivalent in DP); mutation 3 is caught in DP (equivalent in SP). Of the rest, 3 are equivalent (no output can change) and 1 changes only the sign of zero. **Every mutation that can change an output is caught on at least one tree.** | `u8-jobs/mutate.run3.log` (runs 1–2: `mutate.run1.log`, `mutate.run2.log`) |

### Mutations (`mutate.py`, on the copy `u8-mut-root`; 150 random cases + all fixed cases)
| # | Mutation | DP | SP | Note |
|---|---|---|---|---|
| 0 | element search: first → last minimum | caught | | tie case |
| 1 | node search: first → last minimum | caught (after adding `l0_twr_tie_order3`) | caught | |
| 2 | r_TowerBlade of the nearest element (fixes #24) | caught | | `l0_twr_rlast` |
| 3 | node snap in ReKi instead of SiKi | caught | missed: equivalent (ReKi = SiKi) | runs 1–2 counted a build failure as caught; fixed in run 3 |
| 4 | snap at 1 dropped | caught | | |
| 5 | EqualRealNos tolerance ×2 | caught | caught | |
| 6 | `EqualRealNos(den,0)` → `den == 0` | caught | | random axial wind |
| 7 | Bak offset not removed | caught | | |
| 8 | far field `>` → `>=` | caught | | boundary case |
| 9 | near field `<=` → `<` | caught (after adding `_exact1`) | caught | |
| 10 | Powles `\|y\| < denom` → `<=` | caught (run 3) | caught | missed in runs 1–2: at the boundary the deficit is `cos(PiBy2)²` ≈ 4e-33, which inflow ≈ 8 absorbs. `_exact2` now has a zero inflow component |
| 11 | Eames `x > 0` dropped | caught | | |
| 12 | `max(u,-0.5)` keeps NaN | caught | | `_eames_ti0` |
| 13 | option 2b at the top node only | caught | | |
| 14 | no node found → last node | missed: **equivalent** (only reached when every distance overflows or is NaN; then clearance = Inf or NaN for any node) | | |
| 15 | degenerate frame keeps the old axes | missed: **equivalent** (W = 0, so v = ±0 and `0 + θ·(±0)` = +0 for any θ) | | |
| 16 | matmul columns 2,1,3 | missed: **equivalent** (IEEE addition is commutative, and v(3) = 0 makes column 3 a ±0 term) | | |
| 17 | dot_product starts from the first product | missed: differs only in the sign of an all-zero sum, which no tested output shows | missed | the gfortran expansion (starting from 0) is assumed, not proven |
| 18 | Powles cos argument re-associated | caught | | |
| 19 | node position rounded per term | equivalent (R = double) | **caught** | |
| 20 | NearestPoint r = BNP − (Pos+Disp) | caught | | |
| 21 | skew dot product in ReKi | equivalent | **caught** | |
| 22 | element node 2 read as node 1 | caught | | |
| 23 | Cd weights swapped | caught | | |
| 24 | tower axis from Orientation row 1 | caught | | |
| 25 | accumulate → overwrite | caught | | |
| 26 | shim: strike on `< 0` | caught | | `l0_twr_strike_2` |
| 27 | shim: DisturbedInflow written before the strike test | caught | | |
| 28 | shim: no CheckTwrInfl in TwrInflArray | caught | | |
| 29 | handle: content check ignores TwrDiam | caught | | |
| 30 | handle: device tables not re-sent after a refresh | caught | | A7 device |

## Timing (P1, P4): `med`, Xeon 8480+, job 2715011 (+ 2715273 for the final threshold); µs per call, best of 5
Tower influence on n points, TwrPotent 1 + TwrShadow 1, points around the tower. "pin" is the OPENMP=OFF build: the CUDA builds run it like this (4b W5). "pin-omp" is the same routine with `-fopenmp`.

**TwrInflArray, 8 threads** (1-thread pin = 8-thread pin, serial):
| nT | n | pin | pin-omp | kernel serial | kernel parallel_for | kernel default | vs pin-omp | vs pin |
|---|---|---|---|---|---|---|---|---|
| 12 | 57 | 16.95 | 8.74 | 7.49 | 5.24 | 4.97 | 1.8× | 3.4× |
| 12 | 300 | 88.95 | 28.08 | 37.46 | 9.73 | 9.52 | 2.9× | 9.3× |
| 12 | 10⁴ | 3 162 | 771 | 1 470 | 159 | 160 | 4.8× | 19.8× |
| 12 | 10⁶ | 317 216 | 77 154 | 152 252 | 19 154 | 18 697 | 4.1× | 17.0× |
| 50 | 57 | 54.40 | 13.63 | 25.70 | 9.45 | 9.74 | 1.4× | 5.6× |
| 50 | 300 | 286.1 | 48.04 | 128.9 | 23.01 | 22.63 | 2.1× | 12.6× |
| 50 | 10⁴ | 9 929 | 1 464 | 5 282 | 635 | 629 | 2.3× | 15.8× |
| 50 | 10⁶ | 993 819 | 146 368 | 528 286 | 66 218 | 65 206 | 2.2× | 15.2× |

**TwrInfl** (3 blades, n blade nodes, 8 threads; the pin's TwrInfl has no OpenMP; the port's time includes the shim's pack and write-back):
| nT | n | pin | port (default) |
|---|---|---|---|
| 12 | 57 | 18.74 | 6.42 (2.9×) |
| 12 | 300 | 95.56 | 14.99 (6.4×) |
| 50 | 57 | 55.46 | 10.63 (5.2×) |
| 50 | 300 | 290.24 | 29.27 (9.9×) |

- **One thread:** the kernel's serial loop is 2.0–2.4× faster than the pin at every size. It computes the per-node tables (`Position + TranslationDisp`, relative wind, axis) once per call instead of once per point and element. They are the same expressions, so the bits are the same.
- **P4 (serial vs parallel_for, 8 threads):** serial wins at nT 12, n 16 (192 pairs: 2.49 vs 4.17 µs). parallel_for wins from nT 12, n 32 (384 pairs: 4.34 vs 4.51) and at nT 50, n 16 (800 pairs: 6.92 vs 8.59).
  - Default `OFK_TWR_PAR_MIN = 384` pairs. With one host thread the serial loop is always used: parallel_for costs about 8% there (job 2715273).
- **Device path in a host build (staging copies, OpenMP):** +1–3 µs at small n, less than 3% at n ≥ 10⁴.
- **Device (A100 MIG 3g.40gb, job 2715012; indicative only: `interactive_gpu` is not a timing partition, and its 4 host cores gave meaningless host numbers, about 10 ms per OpenMP region):**

  | nT | n = 300 | 10³ | 10⁴ | 3·10⁴ | 10⁵ | 10⁶ |
  |---|---|---|---|---|---|---|
  | 12 | 113 | 136 | 183 | 334 | 746 | 5 291 |
  | 50 | 160 | 155 | 219 | 438 | 989 | 7 508 |

  These times include the H→D copy of points and inflow and the D→H copy of inflow.
- **Measured crossover**, MIG slice vs 8 Sapphire Rapids threads on `med` (two different machines, so indicative): about 2×10⁴ points at nT 12 (10⁴: 159 host vs 183 device; 3×10⁴: 533 vs 334) and about 3×10³ at nT 50 (3×10³: 168 vs 167; 10⁴: 635 vs 219).
  - If the device path is switched on before `V_wind` is resident, use `OFK_TWR_NMIN ≈ 2×10⁴`.
  - The device default stays off (decision #16) until an h100 measurement with resident inputs.

## Shim design (next phase; text only, nothing in `AeroDyn.f90` is changed in this phase)
The L0 port side `tests/tower-influence/twr_shim_l0.f90` holds the exact bodies. In the overlay of `modules/aerodyn/src/AeroDyn.f90`:

1. **Module specification part** (after the existing `use` statements, before `implicit none`, and before `contains` for the include):
   ```fortran
   #ifdef OPENFAST_KOKKOS
      use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
   #endif
   ...
   #ifdef OPENFAST_KOKKOS
   #include "tower-influence/ofk_tower_influence.inc"
   #ifdef OPENFAST_DOUBLE_PRECISION
   #define OFK_TWR_INFL ofk_twr_infl_r8
   #define OFK_TWR_SKEW ofk_twr_skew_r8
   #else
   #define OFK_TWR_INFL ofk_twr_infl_r4
   #define OFK_TWR_SKEW ofk_twr_skew_r4
   #endif
   #endif
   ```
   The include path is ofk_kernels' public include directory (`src/modules/kokkos/src`), which `aerodynlib` inherits by linking `ofk_kernels`. No CMake change is needed.
2. **`TwrInfl` (pin `:6015`)**: at the top of the executable part, before `ErrStat = ErrID_None`:
   ```fortran
   #ifdef OPENFAST_KOKKOS
      if (ofk_twr_enabled() /= 0) then
         call TwrInfl_ofk( p, u, RotInflow, m, ErrStat, ErrMsg )
         return
      end if
   #endif
   ```
   The pin's body stays below, unchanged: it is the `OFK_TWR=fortran` path and the `OPENFAST_KOKKOS=OFF` build.
   - `TwrInfl_ofk` is a new private routine of module AeroDyn: `twr_shim_l0.f90`'s `TwrInfl_ofk` verbatim, with `CheckTwrInfl` the module's own. It does the following:
     - calls `CheckTwrInfl` (fatal → return, nothing written);
     - counts the blade nodes (0 → return);
     - stops with a fatal error if `TowerMotion%NNodes < 1` (the pin reads out of bounds there);
     - packs, in automatic arrays inside a `block` (stack, no heap): `elemNodes(2,nelem)` from `ElemTable(ELEMENT_LINE2)%Elements(:)%ElemNodes(1:2)`, the blade points `pts(:,i) = Position(:,j) + TranslationDisp(:,j)` (the pin's expression, `:6063`), and `infl(:,i) = RotInflow%Blade(k)%InflowVel(:,j)`, in (k, j) order;
     - passes `consts = [0.1, TwoPi, PiBy2]`, where `0.1` is written as the default-kind literal, as at `:6177`;
     - passes the tower arrays straight to the explicit-shape dummies: the compiler packs `Orientation(3,:,:)`, and `Position` is a pointer, so it is packed by value on every call (audit #22b);
     - makes one `OFK_TWR_INFL` call with key `p`;
     - if `rc /= 0`: fatal "ofk_twr_infl failed (code n).";
     - write-back in (k, j) order: `m%TwrClrnc(j,k) = clr(i)`. If `clr(i) <= 0`: `WrScr` the pin's warning text, set the fatal error "Tower strike." and return (the pin's partial state). Otherwise `m%DisturbedInflow(:,j,k) = infl(:,i)`.
3. **`TwrInflArray` (pin `:6086`)**: the same 6-line switch, calling `TwrInflArray_ofk(p, u, RotInflow, m, Positions, Inflow, ErrStat, ErrMsg)`. It does the following:
   - calls `CheckTwrInfl`;
   - returns if `size(Positions,2) == 0`;
   - fatal if there are no tower nodes;
   - one `OFK_TWR_INFL` call on `Positions(1:3,:)` and `Inflow(1:3,1:nPts)`, with `clr` absent. The compiler packs non-contiguous sections: the SectAvg call site's `reshape(...)` and `m%SectAvgInflow(:, j:j, k)` are a temporary and a section.
   - It never raises a strike and prints no warning.
4. **`SetDisturbedInflow` skew loop (`:3390-3397`, optional in the shim phase, audit #8)**: `call OFK_TWR_SKEW(int(p%NumBlNds*p%NumBlades,c_int), m%DisturbedInflow(:,1:p%NumBlNds,1:p%NumBlades), u%HubMotion%Orientation(1,:,1))` replaces the double loop when `ofk_twr_enabled()`. It is not worth it on its own (N_b ≤ 300 dot products). It belongs to S4's fusion (F-A3).
5. **Lifetime:** handles are created lazily, keyed by the address of the rotor's `RotParameterType`, and capped at 64 by LRU with a finalize hook. Optionally, `call ofk_twr_free(p%rotors(iR))` per rotor in `AD_End`.
6. **Switches:**
   - `OFK_TWR=fortran`: the pin's body;
   - `OFK_TWR_MODE=strict|fast`, else `OFK_MODE`;
   - `OFK_TWR_PAR_MIN` (pairs);
   - `OFK_TWR_NMIN` (device path, off by default);
   - `OFK_TWR_PROFILE=1`.
7. **Gates for the shim phase:** A1 (`_MOD_` list unchanged), A2, A5 (OFF and SP builds), R1–R4/R6 on the ctest set in the draft card (`5MW_Land|MHK_RM1|AWT_YFix|ad_|OLAF`), R7, R8 for OLAF, P2/P4. Also check the shim's pack cost in the TwrInfl numbers above (already included: 6.42 µs at n 57).
   - Interaction with 4b at `SetInputsForFVW:4226-4235`: the call stays a `TwrInflArray` call; only its body changes. A merge needs nothing beyond 4b's own slicing.

## Shim phase (2026-12-11)
**Overlay change** (`src/modules/aerodyn/src/AeroDyn.f90`, 140 lines added, 0 removed; S1/4b blocks untouched): `use iso_c_binding` and the `#include "tower-influence/ofk_tower_influence.inc"` + `OFK_TWR_INFL` macro in the module specification part; the 6-line switch at the top of `TwrInfl` and `TwrInflArray`; `TwrInfl_ofk`/`TwrInflArray_ofk` after `TwrInflArray`, **verbatim** from `twr_shim_l0.f90` (checked with `diff`). The skew loop (design item 4) is not wired (S4). No CMake change was needed.

New scripts: `sys_twr.sh` (system A/B harness: each case run as `OFK_TWR=fortran`, all pin paths `OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran`, default; every output file + the per-step dumps `OFK_ADW_DUMP`/`OFK_WW_DUMP`; then `strike.sh`), `strike.sh` (ad_BAR_CombinedCases reduced to one case, tower diameters ×3.8: strike in `Dvr_TimeStep`, not at t = 0), `cpu_sys.sbatch` (`sys`, `perf`, `p4adw`), `gpu_sys.sbatch` (cuda-a100 host; `OFK_DIAG=1` diagnosis), `mutate_sys.py` + `mut.sbatch`; `mutate.py` gained mutations 31–32.

Build trees (`opt/build/`): `ov8-omp` (all targets, ctest), `ov8-fomp` (`aerodyn_driver openfast`), `ov8-off` (`aerodynlib`), `ov8-sp` (omp, `DOUBLE_PRECISION=OFF`, `aerodyn_driver`), `ov8-cuda-a100` (`aerodyn_driver openfast`): safe. `u8-mutsys`, `u8-mutsys-root`, `u8-twr-mut*`, `u8-mut-root`: **unsafe** (mutants). Logs: `opt/build/u8-jobs/` (`build-ov8.log`, `ofk-tower-influence-*.<job>.log`), outputs `opt/build/u8-<what>-<job>/`.

### Gates (shim phase)
| Gate | Result | Evidence |
|---|---|---|
| Build | **PASS** ov8-omp/fomp/off/sp/cuda-a100 | `u8-jobs/build-ov8.log` |
| L0 again | **PASS** 5/5 ctest (`l0_twr`, `_seed7`, `_1thread`, `_8threads`, `_r7`) | `u8-twr-omp` (login node) |
| 4b `l0_ww.sh`, S1 `l0_adw.sh` | **PASS** 11/11 and 19/19 (pre-Q6 dispatch; the change cannot touch their OFK_WW/OFK_ADW comparisons) | job 2717837 |
| A1 | **PASS**: ' T ' `_MOD_` symbols of `libaerodynlib.a`: ov-pin 639 = ov8-off 639 (same set); ov8-omp 642, none missing, the 3 added are 4b's/unit 2's; `TwrInfl_ofk`/`TwrInflArray_ofk` are private | `u8-jobs/a1.*.txt` |
| A2 | **PASS**: `AeroDyn.f90` preprocesses to the pin without `OPENFAST_KOKKOS` (553 lines under `#ifdef`, S1/4b included) | `tests/circulation-solve/a2.sh` |
| A5 | **PASS**: 76 `.mod` identical, flags identical; `AeroDyn.f90.o` differs in 3 lines, all source-line immediates of runtime I/O calls (same class as S1/4b) | `u8-jobs/a5.log` |
| A6 | **PASS**: `ad_QuadRotor_OLAF` (4 rotors = 4 handles, TMax 2) bitwise default = `OFK_TWR=fortran` = all pin paths, DP and SP, with the per-step dumps | `sys_twr.sh` (SP: `u8-jobs/systwr-sp.verdicts`; DP: job 2717837) |
| SP build | **PASS**: `ov8-sp`, cases combined, bem, mhkfix, multi, quad, olaf, strike: 0 differing files, default vs fortran and vs all pin paths | `u8-jobs/systwr-sp.verdicts` |
| Class B / A, system (R6 outputs) | **PASS**: 561 output files per run kept; default vs `OFK_TWR=fortran` strict and fast, vs `OFK_TWR=fortran OFK_ADW=fortran` strict, and at 8 threads: 2 differ in **every** pair, including fortran vs fortran (`5MW_Land_BD_Linear` and `5MW_Land_Linear_Aero_CalcSteady` `.ModeShapeVTK.chkp`, checkpoint files that change between any two runs); every other file bitwise | job 2717837 (`u8-sys-2717837/cmp.*.log`) |
| Tower strike | **PASS** (DP and SP): both paths rc 1, the warning and "Tower strike." in `Dvr_TimeStep:…:SetDisturbedInflow:TwrInfl`, masked stdout identical (the kernel path adds only the Kokkos/`[ofk]` banner lines, masked), `.outb` byte-identical (same abort step) | `strike.sh` |
| R6 | **partial**: 63 tests (`aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear`), 61/63 pass in all six runs seen so far (default/fortran × strict/fast, `OFK_TWR=fortran OFK_ADW=fortran` strict, default fast 8 threads), same pass/fail set; the 2 failures are the pin's own (Q7). The 5 other linearization tests pass with pandas, both paths | job 2717837 |
| R7 | **PASS**: pre-Q6 (job 2717837); after Q6 + the serial no-Kokkos path (job 2719047, `ov8-omp`, fast): `sys_twr.sh` default at 1 vs 8 threads, 13 tower cases, **0 differing files** each (adw dump included). Job 2718797 is **not** a result: its 8-thread half died on a bash syntax error (`sys_twr.sh` edited while the job read it) and its R7 lines compared incomplete runs | jobs 2717837, 2719047 |
| Shim mutations (system) | **6 of 8 caught**; the 2 missed are unobservable at system level and caught at L0 (below) | jobs 2718017, 2718282 |
| P2 (fomp, 8 threads, med) | **PASS**: every default run faster than every `OFK_TWR=fortran` run, all four cases (table below); outputs bitwise, R7 run 1 = run 2 | job 2718016 (`u8-perf-2718016`, re-tabulated by `u8-jobs/ptab.sh`: the job's own summary line globbed only one run) |
| P4 (r-tests, ctest seconds) | **PASS**: sums default vs fortran 1580.0 vs 1584.1 s (strict), 1516.6 vs 1524.6 (fast), 1406.3 vs 1415.2 (8 threads). Tests above 1.10× appear only in the strict `-j 8` run and include cases without AeroDyn or tower (`Ideal_Beam_*_Linear`, `WP_Stationary_Linear`, `5MW_Land_BD_Linear`): concurrency noise; none in the fast or 8-thread runs | job 2717837 |
| **P2/P4 cuda-a100 host, before Q6** | **FAIL**: `5MW_Land_DLL_WTurb` default 23.38 s vs fortran 17.82 s (1.31×, best of 3; all 3 default runs slower than all 3 fortran runs); `AWT_YFix_WSt` 7.31 vs 7.00 s (1.045×, within P4's 1.10). `bar-r8-tree` −24%, `bar-perf-tree` −31%. Outputs bitwise (A) and R7 hold on that host | job 2718271 (`u8-mig-2718271`) |

**Diagnosis of the cuda-a100 FAIL** (job 2718350, cancelled after the first repetition, `u8-mig-2718350`; another MIG node, slower overall): `5MW_Land_DLL_WTurb` fortran 29.68 s, kernel with `OFK_TWR_PAR_MIN=2e9` (serial loop) **29.54 s**, kernel with `OMP_NUM_THREADS=1` 29.64 s, kernel default **357.7 s**, kernel default with `OMP_PROC_BIND=spread OMP_PLACES=threads` 259.1 s. So the loss is the host `parallel_for` (Kokkos OpenMP, 4 threads) on the `interactive_gpu` host, not the kernel: the same pathology the kernel phase saw there (about 10 ms per OpenMP region). The 5MW blade-node calls have 57 × 11 = 627 pairs ≥ `OFK_TWR_PAR_MIN` = 384, 3 calls per step, so each step opens 3 OpenMP regions the pin never opened (the pin's `TwrInfl` has no OpenMP, and the CUDA builds compile the Fortran with `OPENMP=OFF`). Not fixed in this phase (a dispatch-default change needs its own P4 measurement): see Q6.

### Q6 implemented (orchestrator decision, 2026-12-11): host dispatch default
`src/modules/kokkos/src/tower-influence/tower_influence.cpp` (dispatch only; strict/fast arithmetic unchanged):
- blade-node calls (`clr` present, i.e. `TwrInfl`): always the serial loop, unless `OFK_TWR_PAR_MIN` is set or a test forces the variant (`ofk_twr_set_variant`);
- `TwrInflArray` calls: `parallel_for` from **640** point × tower-node pairs (was 384). Evidence (job 2715011, 8 threads, med): 192 pairs serial wins (2.49 vs 4.17 µs), 384 is break-even (4.34 vs 4.51 µs, 4%), the first clear gains are at 684 (7.49 → 5.24 µs) and 800 pairs (8.59 → 6.92 µs). Sector-averaging calls are 1 point (≤ nT pairs), so they stay serial; OLAF `r_wind` calls are thousands of points and stay parallel.
- Checks: L0 5/5 (`u8-twr-omp`), mutations 29–30 caught on the copy; every host variant still bitwise (L0 forces each variant). Serial vs parallel_for give the same bits, so no L0 case can see the dispatch rule; only timing shows it.
- **Why OpenMP regions were so expensive on the interactive_gpu host** (job 2718615 header): the job gets `Cpus_allowed_list 8-9,56-57`, i.e. 2 physical cores as 4 hyperthreads, `OMP_NUM_THREADS=4`, `OMP_PROC_BIND=false`, on a node at load ≈ 10. Four spinning threads share 2 cores with other users' work. That is the observed setting; that it is the cause is plausible, not proven (no run with 2 threads or `OMP_WAIT_POLICY=passive`).

| Case (best of 3, wall s, fortran → default) | fomp 8 thr, med (job 2718604) | cuda-a100 host, 4 thr (job 2718615) |
|---|---|---|
| `5MW_Land_DLL_WTurb` | 18.881 → 18.483 (−2.1%) | 18.223 → 18.364 (+0.8%; runs 18.22/18.39 vs 18.36/18.40, overlapping) |
| `AWT_YFix_WSt` | 8.370 → 7.044 (−15.8%) | 7.129 → **7.450 (+4.5%)** |
| `bar-r8-tree` | 9.733 → 9.136 (−6.1%) | 97.71 → **103.24 (+5.7%)** |
| `bar-perf-tree` | 15.723 → 14.689 (−6.6%) | 104.04 → **105.71 (+1.6%)** |

fomp: every default run faster than every fortran run; outputs bitwise, R7 run 1 = run 2. **cuda-a100 host after Q6: still FAIL against the "not slower than `OFK_TWR=fortran` on any case" requirement** (within P4's 1.10×). The 5MW loss (+31%) is gone. Job 2718615 ran on an overloaded node: the OLAF cases took about 100 s instead of 7–13 s in job 2718271, in both paths. Not all cases got 3 repetitions inside the 2 h limit; the runs listed are all there are. Outputs bitwise and R7 hold. Measured, not explained:
- `AWT_YFix_WSt` +4.5% on two different nodes (jobs 2718271, 2718615). Its tower calls are serial in both paths now (blade nodes by Q6; sector calls are 1 point). So the difference is the per-call cost of shim + kernel on many tiny calls, set against the serial pin (OPENMP=OFF). On fomp the pin opens an OpenMP region per call and the port wins by 16%. A small-call fast path (no per-call table precompute, cheaper handle check) is the likely fix; not tried.
- `bar-r8-tree` +5.7% and `bar-perf-tree` +1.6% on the overloaded node, against −24% and −31% on the node of job 2718271. The `r_wind` calls go `parallel_for` on 4 hyperthreads of 2 cores at load ≈ 10. Candidate: `OMP_NUM_THREADS` = physical cores in the GPU job scripts, or serial when the Fortran is OPENMP=OFF (option a). Not measured.

### System mutations (`mutate_sys.py`, copy `u8-mutsys-root`, tree `u8-mutsys`)
| # | Mutation | Result |
|---|---|---|
| 0 | write-back order: `DisturbedInflow` of the strike node written before the strike test | missed: **unobservable at system level** (every caller aborts on the fatal "Tower strike.", so the strike step's partial state never reaches an output); caught at L0 (mutation 27) |
| 1 | write-back order: points written back reversed | caught (combined, strike) |
| 2 | strike node: strike test dropped | caught (strike) |
| 3 | strike node: `TwrClrnc` of the strike node not written | first version (TwrClrnc never written) missed on strike + combined, which output no clearance; redefined to the strike node only and run on `clr` (5MW_OC4Semi_WSt_WavesWN writes `B*N3Clrnc`): **caught** (job 2718282). L0: mutations 31 (never written) and 32 (strike node only) caught |
| 4 | accumulate vs overwrite: `TwrInflArray_ofk` zeroes `Inflow` first | caught (olaf) |
| 5 | accumulate vs overwrite: `TwrInfl_ofk` starts from zero | caught (combined) |
| 6 | slice in `SetInputsForFVW` (4b block): each slice one point short | caught (olaf, via the all-pin-paths comparison and the ww dump) |
| 7 | slice in `TwrInflArray_ofk`: last point of each section dropped | caught (olaf) |

### Timing (P2), best of 3, wall s, interleaved
| Case | fomp 8 thr (med): fortran → default | cuda-a100 host, 4 thr (MIG): fortran → default |
|---|---|---|
| `5MW_Land_DLL_WTurb` | 18.973 → 18.417 (−2.9%) | 17.822 → **23.376 (+31%)** |
| `AWT_YFix_WSt` (SectAvg + TwrShadow) | 8.662 → 7.104 (−18.0%) | 6.997 → 7.309 (+4.5%) |
| `bar-r8-tree` (OLAF) | 9.958 → 9.437 (−5.2%) | 8.903 → 6.782 (−24%) |
| `bar-perf-tree` (OLAF) | 16.040 → 14.703 (−8.3%) | 13.521 → 9.374 (−31%) |

All runs: fomp `5MW` 18.97/18.97/19.13 vs 18.42/18.77/18.86; `AWT` 8.66/8.69/8.84 vs 7.10/7.14/7.14; `bar-r8-tree` 9.96/10.01/10.27 vs 9.44/9.57/9.59; `bar-perf-tree` 16.04/16.61/16.73 vs 14.70/15.25/15.29. The `interactive_gpu` numbers are indicative only (shared node).

### S1 ad-wind items closed here
- **S1 P4 (10 interleaved repetitions, ctest wall s, strict, 1 thread, `ov7-omp` = S1's tree; job 2718482): PASS.** `py_ad_MHK_RM1_Fixed` median 2.670 [2.320–3.275] default vs 2.732 [2.383–3.301] `OFK_ADW=fortran` (ratio 0.977); `py_ad_5MW_OC4Semi_WSt_WavesWN` 2.745 [2.337–3.302] vs 2.736 [2.413–3.351] (1.003); `py_ad_B1n2_OLAF` 2.950 [2.585–3.489] vs 2.883 [2.650–3.338] (1.023). All ratios ≤ 1.10; the run-to-run spread (about 40%) is larger than any difference. All rc 0.
- **Why S1's MHK gain (4.1%) is below the estimate (17–26%).** The call counts are as estimated: `ad_calcwind_rotor` 5 per step in the pin (§2.5), 3 after S1 (W1 drops `u(2)`, W2 drops the `i = 2` pass; decision #16 keeps the `i = 1` pass), and `wavefield_getwavevelacc_ad` 25 → 15 per step; removing 2 of 5 equal-cost calls from a 43.5% share gives the 17% figure. The estimate's percentages are of the profiled run (TMax 600 s = 6000 steps), but S1's P2 timed the r-test as shipped (TMax 60 s = 600 steps), where initialisation (SeaState wave kinematics) dominates. Measured here (job 2718482, `ad_MHK_RM1_Fixed`, best of 3, all 3 + 3 runs separated): TMax 0.1 s (initialisation only) 3.83 vs 3.85 s; TMax 60 s 5.32 → 5.01 s (**−5.8%**); TMax 600 s 18.73 → 15.20 s (**−18.8%**, the estimate's 17% with the `i = 1` pass kept). At 600 steps the stepping is 5.32 − 3.83 ≈ 1.5 s, and S1 saves ≈ 0.31 s of it (≈ 20% of stepping): the same per-step saving, diluted by ≈ 3.8 s of initialisation. Outputs bitwise default = `OFK_ADW=fortran` at every TMax (27 files).

## GPU-host gate (2026-12-11, brief `2026-12-11-u5-s2-tower-influence-gpuhost.md`)
**What was real.** Interleaved, 5 repetitions each, `OFK_MODE=fast`, `hostperf.sbatch` + `hp_summary.py` ("pin" = `OFK_TWR=fortran`, "old" = the Q6 binary saved in `opt/build/u8-old/<cfg>`, "new" = after the fix). Median [min–max] wall s; "sep." = the ranges do not overlap.
- **(a) Thread count vs allocated cores: real, and it dominates.** The `interactive_gpu` job gets `Cpus_allowed_list 8-9,56-57` = 2 physical cores, 4 hyperthreads; node load ≈ 13 (job 2718964). With `OMP_NUM_THREADS=4` **both** paths take ~100 s on the OLAF cases, against 8–18 s with 2 threads (the pin path's own Kokkos units, e.g. OLAF, open host regions too). At 4 threads the default is slower, sep. (`bar-r8-tree` +5.1%, `bar-perf-tree` +1.3%): the extra `r_wind` regions on oversubscribed cores. At 2 threads the default wins by 29–38%, sep. `OMP_WAIT_POLICY=passive` at 2 threads: not distinguishable from active. Not a code fix (the default must not depend on the node): `gpu_sys.sbatch` now sets `OMP_NUM_THREADS` = physical cores of the allocation (`OFK_GPU_THREADS` overrides). **Recommendation for every GPU job script: threads = physical cores.**
- **(b) Per-call overhead on tiny calls: not supported where it was supposed to be.** At L0 (login node, 1 thread, nT 10, best of 5) one 1-point `TwrInflArray` call costs pin 0.58–0.59 µs, port before 0.54–0.56 µs, after 0.51–0.52 µs: the port was never slower per call. On `med` (`omp`, Fortran OPENMP=OFF, 1 thread) old `AWT_YFix_WSt` was already faster than pin (−1.1%, sep.). **A fixed per-process cost is ruled out too:** AWT at TMax 0.02 s, pin 3.097 vs old 3.121 vs new 3.114 (not distinguishable). The AWT loss appears only on the CUDA build's host and scales with the run: old4 7.519 [7.485–7.537] vs pin4 7.129 [7.058–8.098] (+5.5%; 4 of 5 pin runs below every old run; one pin outlier). Mechanism not isolated: the old serial calls still entered Kokkos (`ensure_initialized`, `DefaultHostExecutionSpace().concurrency()` on every call, the handle mutex and lookup, the content check). The fix below removes all of it and new4 = 7.130 [6.994–7.206] = pin4.

**Fix** (`tower_influence.cpp`, dispatch only, strict/fast arithmetic unchanged): calls that will run the serial loop (no device path; below `par_min` pairs, or blade-node calls without `OFK_TWR_PAR_MIN`) now go straight to the same `run_host` body **without Kokkos, the handle or the shadow tables**: node tables in a per-thread scratch (`std::vector`, grown once), parameter tables read from the caller's arrays (the handle path reads memcpy copies of them, so the values are the same). Kokkos starts only for `parallel_for` or the device path. So AWT and 5MW (all tower calls serial) never start Kokkos, as with `OFK_TWR=fortran`. The banner then says `host threads=- (Kokkos not started by tower-influence: serial calls)`. `ofk_twr_stats` counts handle-path calls only (the L0 A6/A7/P6 checks force the handle path). Bits: L0 forces each variant (the forced serial variant is now this path), and every system comparison below is bitwise.

| Case | med `omp` 1 thr: pin → new (old) | med `fomp` 8 thr: pin → new (old) | cuda-a100 host, 2 thr: pin → new | cuda-a100 host, 4 thr: pin → new (old) |
|---|---|---|---|---|
| AWT TMax 0.02 | 3.075 [3.068–3.095] → 3.063 [3.061–3.069] (3.065) n.d. | 3.063 → 3.067 (3.064) n.d. | 3.100 [3.057–3.109] → 3.082 [3.062–3.113] n.d. | 3.097 → 3.114 (3.121) n.d. |
| `AWT_YFix_WSt` | 7.103 [7.070–7.135] → 7.050 [7.024–7.078] (7.024) **−0.7% n.d.** | 8.437 [8.380–8.488] → 7.078 [7.036–7.088] (7.048) −16.1% sep. | 7.131 [7.065–7.292] → 7.065 [7.029–7.096] −0.9% n.d. | 7.129 [7.058–8.098] → 7.130 [6.994–7.206] (7.519) 0.0% n.d. |
| `5MW_Land_DLL_WTurb` | 18.717 [18.627–18.809] → 18.513 [18.467–18.601] (18.424) −1.1% sep. | 18.803 [18.732–18.951] → 18.685 [18.621–18.894] (18.547) **−0.6% n.d.** | 18.261 [18.206–18.460] → 17.934 [17.795–17.995] −1.8% sep. | 18.474 → 17.968 [17.953–17.994] −2.7% sep. |
| `bar-r8-tree` | 39.425 [39.400–39.449] → 38.068 [37.996–38.096] −3.4% sep. | 9.726 [9.640–9.891] → 9.212 [9.163–9.244] −5.3% sep. | 11.475 [11.406–11.657] → 8.040 [7.988–8.123] −29.9% sep. | 98.02 [96.12–100.49] → 102.98 [102.37–103.38] **+5.1% sep.** |
| `bar-perf-tree` | 71.106 [70.945–71.176] → 68.241 [68.177–68.340] −4.0% sep. | 15.890 [15.789–16.110] → 14.812 [14.768–14.858] −6.8% sep. | 18.209 [17.909–18.275] → 11.199 [11.193–11.253] −38.5% sep. | 104.09 [102.73–104.19] → 105.46 [104.72–106.26] **+1.3% sep.** |

Jobs 2719041 (med, load ≈ 23 on a 112-core node, `Cpus_allowed_list 104-111` = 8 physical cores) and 2718964 (interactive_gpu, as above). n.d. = not distinguishable (ranges overlap). Outputs: every new/old run bitwise vs its pin run, and run 1 = run 2 (R7), in both jobs. On med, new is 0.1–0.8% above old on AWT and 5MW, ranges overlapping (not distinguishable).

### Gates (GPU-host phase)
| Gate | Result | Evidence |
|---|---|---|
| L0 | **PASS** 5/5 ctest (`u8-twr-omp`, login node) | — |
| L0 mutations (dispatch/handle) | **4/4 caught**: 29, 30 (as before) and new 33 (scratch O3 aliases Vr), 34 (serial path reads TwrCd for TwrDiam); unmutated PASS 0/184 | `u8-jobs/mut-gpuhost.log` |
| `sys_twr.sh` (13 cases + strike, 3 paths, dumps), fast, 1 and 8 threads | **PASS 28/28** (strike lines now printed) | job 2719047 |
| R7 (1 vs 8 threads) | **PASS** 13/13, 0 differing files | job 2719047 |
| A2 | **PASS** (`AeroDyn.f90` unchanged in this phase) | `tests/circulation-solve/a2.sh` |
| P2 `cpu_sys.sbatch perf` (fomp, 8 thr, best of 3) | **PASS**: every default run faster than every fortran run: 5MW 18.71 vs 18.97 s, AWT 7.09 vs 8.47, `bar-r8-tree` 9.22 vs 9.71, `bar-perf-tree` 14.88 vs 15.79; A bitwise, R7 | job 2719048 |
| P2 `gpu_sys.sbatch` (cuda-a100 host, threads = physical cores = 2, best of 3, load ≈ 14) | **PASS**: every default run faster than every fortran run: `bar-r8-tree` 8.02 vs 11.39 s (−30%), `bar-perf-tree` 11.21 vs 17.95 (−38%), 5MW 18.06 vs 18.21 (−0.9%), AWT 7.06 vs 7.15 (−1.3%); A bitwise, R7 | job 2720708 |
| Brief bar, med (`omp` 1 thr, `fomp` 8 thr) | **PASS**: default not slower by median on any case; separated faster on 7 of 10 case×config pairs; `omp` AWT (−0.7%) and `fomp` 5MW (−0.6%) are **not distinguishable** | job 2719041 |
| Brief bar, interactive_gpu (loaded, ≈ 13) | **at physical-core threads: PASS** (no case slower; OLAF −30/−38% sep., 5MW −1.8% sep., AWT n.d.). **At 4 threads (hyperthreads of 2 cores): FAIL, outside the noise** on the two OLAF cases (+5.1%, +1.3%, sep.), in a setting where both paths are 6–9× slower than at 2 threads; AWT and 5MW are fixed there (0.0% n.d., −2.7% sep.) | job 2718964 |

Scripts: `hostperf.sbatch` (new), `hp_summary.py` (new), `gpu_sys.sbatch` (threads = physical cores), `sys_twr.sh` (strike branch: `ARGS` captured after `shift 2`, so a no-argument run prints the strike lines; the default run's `adw.dump` goes back after the all-pin-paths comparison, so R7 includes it), `mutate.py` (mutations 33–34, build `-j 4`).

## Open issues (questions)
- **Q1 (#24, pin behaviour):** the clearance uses the last on-element element's `r_TowerBlade` with the nearest element's diameter. This looks like an upstream bug: `TwrClrnc` output and the `DisturbInflow` cut-offs can use a vector to a farther element. The port reproduces it (class B). Report it upstream?
- **Q2:** turn the device path on for `r_wind` (`OFK_TWR_NMIN ≈ 2×10⁴`) before the IfW lane makes `V_wind` resident? The measured MIG device times include the transfers and beat 8 host threads above ~2×10⁴ points (nT 12). The h100 is unmeasured. Recommendation: keep it off until an h100 run of a real OLAF case.
- **Q3:** `TwrInfl_NearestPoint`'s `NWTC_VerboseLevel == NWTC_Verbose` message (`:6498`) is not printed by the port. It needs a point whose distances all overflow or are NaN. Add a per-call "fallback" count to the API for that print, or accept the omission?
- **Q4:** the shim stops with a fatal error when the tower mesh has no nodes but points exist. The pin reads `Position(:,1)` of an empty mesh there (undefined behaviour). Acceptable?
- **Q5:** the fast mode is identical to strict in arithmetic (FMA-free). Should it be dropped from the dispatch for this unit, or kept for uniformity (current)? *Orchestrator (shim brief): kept; to be confirmed by the user.*
- Accepted by the orchestrator, to be confirmed by the user: Q4 (fatal error on an empty tower mesh), Q3 (verbose print at `:6498` not reproduced), Q5 (fast mode kept), Q1 (the #24 clearance quirk reproduced).
- **Q6 (cuda-a100 host P4 FAIL): decided and implemented (option b + threshold 640), see "Q6 implemented".** Original question: change the host dispatch default? Options: (a) serial loop whenever the Fortran is built with `OPENMP=OFF` (a compile definition from `ofk_overlay.cmake`: the port then adds no host threads where the pin had none); (b) `TwrInfl` (blade nodes, pin has no OpenMP) always serial, `parallel_for` only for `TwrInflArray`; (c) raise `OFK_TWR_PAR_MIN`. On med the `parallel_for` gain on the blade-node calls is small (5MW: 7.5 → 5.2 µs per call at L0), so (b) costs little there. Each needs a re-run of P2/P4 on both hosts. Workaround today: `OFK_TWR_PAR_MIN=2000000000`.
- **Q7 (linearization r-tests):** `5MW_Land_BD_Linear` and `MHK_RM1_Floating_MR_Linear` fail in every run (both paths, strict and fast), and **also with the plain pin** (`openfast-pin-fomp`) and S1's `ov7-omp`, with the same `.lin` files: BD `C[18,4]` 2.95e-4 vs baseline −3.28e-4 (a near-zero element, atol 5e-4); MHK `x[1,61]` −18.17 vs +18.17 (a sign). `5MW_Land_BD_Linear` has `CompAero = 0` (AeroDyn not even on). Pre-existing platform/baseline differences, not this unit; the other 5 linearization tests now pass with `pandas`. **Orchestrator decision: recorded as failures of the pin itself on this platform (identical `.lin` with `openfast-pin-fomp`), not a gate failure of this unit; not reported upstream.**

## Resume (shim phase, at the extended budget cap)
0. (Done in the GPU-host phase: see "GPU-host gate".) **Q6 re-run job 2718797 (`ofk-tower-influence-smoke`, med) was queued or running at hand-back:** `sys_twr.sh` (13 tower cases + strike, default vs fortran vs all pin paths, fast) at 1 and at 8 threads, and `R7 <case> (1 vs 8 threads)` lines, on `ov8-omp` rebuilt with the Q6 dispatch. Read `opt/build/u8-jobs/ofk-tower-influence-smoke.2718797.log` and fill the R7 row. Note: in job 2717837 `sys_twr.sh` (no arguments) printed the 13 case verdicts but **no strike lines**: the default-args branch for `strike` did not fire, cause not found. The strike is verified by explicit `sys_twr.sh … strike` runs (login node DP and SP, mutation jobs). Check the smoke log the same way, and fix the `ARGS` test if it is empty there too. Then decide the cuda-a100 follow-up (small-call path for SectAvg; GPU-job thread count).
1. (Done: job 2717837 finished; its rows are filled.) Job 2717837 (`ofk-tower-influence-sys`, med) was still running at hand-back (R7 run `pin-fast-t8`, then `sys_twr.sh`, `l0_adw.sh`, `l0_ww.sh`). Read `opt/build/u8-jobs/ofk-tower-influence-sys.2717837.log`: lines `B/A …` (class B: every output file default vs `OFK_TWR=fortran`, strict and fast, both-fortran strict, 8 threads; R7 1 vs 8 threads), `P4 …` (ctest seconds), `SYS …` (13 tower cases + strike, 3 paths, dumps), `l0_adw.sh`, `l0_ww.sh`. Fill the four **pending** rows above. If a `B/A` line shows differing files, look in `u8-sys-2717837/cmp.*.log`.
2. Q6: decide the dispatch default for hosts where OpenMP regions are expensive (the cuda-a100 FAIL), then re-run `gpu_sys.sbatch` and `cpu_sys.sbatch perf`.
3. Not run: system mutation "TwrClrnc never written" on `clr` (the edit adding it to `mutate_sys.py` did not apply; L0 mutation 31 covers it, and mutation 3 is caught on `clr`).

## Cost / status
Shim phase jobs: 2717837 (sys), 2718016 (perf), 2718017 + 2718282 (mutations), 2718271 + 2718350 (interactive_gpu), 2718482 (S1 P4). Kernel phase: port (kernel + L0). Jobs: 2715011 and 2715273 (med, timing), 2715012 and 2715234 (interactive_gpu, CUDA check). GPU-host phase jobs: 2718964 (hpgpu), 2719041 (hpmed), 2719047 (smoke), 2719048 (perf), 2720708 (mig); 2718797 not a result (see R7); 2720702 cancelled (resubmitted as 2720708 with threads = physical cores). No commits, no ledger row (orchestrator).

# tower-influence (aerodyn-step sub-unit S2)

Status: **kernel + L0 phase done (2026-12-11)**. The shim in the `AeroDyn.f90` overlay is the next phase (design below, not written). Owner lane: aerodyn-step. Brief: `notes/agent-briefs/2026-12-11-u5-s2-tower-influence-kernel.md`. Analysis: `notes/aerodyn-step-placement.md` §5–§10.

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

## Open issues (questions)
- **Q1 (#24, pin behaviour):** the clearance uses the last on-element element's `r_TowerBlade` with the nearest element's diameter. This looks like an upstream bug: `TwrClrnc` output and the `DisturbInflow` cut-offs can use a vector to a farther element. The port reproduces it (class B). Report it upstream?
- **Q2:** turn the device path on for `r_wind` (`OFK_TWR_NMIN ≈ 2×10⁴`) before the IfW lane makes `V_wind` resident? The measured MIG device times include the transfers and beat 8 host threads above ~2×10⁴ points (nT 12). The h100 is unmeasured. Recommendation: keep it off until an h100 run of a real OLAF case.
- **Q3:** `TwrInfl_NearestPoint`'s `NWTC_VerboseLevel == NWTC_Verbose` message (`:6498`) is not printed by the port. It needs a point whose distances all overflow or are NaN. Add a per-call "fallback" count to the API for that print, or accept the omission?
- **Q4:** the shim stops with a fatal error when the tower mesh has no nodes but points exist. The pin reads `Position(:,1)` of an empty mesh there (undefined behaviour). Acceptable?
- **Q5:** the fast mode is identical to strict in arithmetic (FMA-free). Should it be dropped from the dispatch for this unit, or kept for uniformity (current)?

## Cost / status
Phase: port (kernel + L0). Jobs: 2715011 and 2715273 (med, timing), 2715012 and 2715234 (interactive_gpu, CUDA check). No commits, no ledger row (orchestrator).

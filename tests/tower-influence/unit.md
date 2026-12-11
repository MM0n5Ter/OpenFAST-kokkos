# tower-influence (aerodyn-step sub-unit S2) — DRAFT card

Status: **draft** from the aerodyn-step analysis (`notes/aerodyn-step-placement.md` §10, 2026-12-11). Not started. Owner lane: aerodyn-step.

## What it is
The tower's potential-flow and shadow disturbance of the inflow at a set of points: on the blade nodes (`TwrInfl`, 3 calls per step with BEM, from `SetDisturbedInflow`), on the OLAF wind points (`TwrInflArray` on `r_wind`, size(u)+1 calls per step, wake-scale) and on the sector points (`TwrInflArray` per node with `SectAvg`). One pointwise kernel, `ofk_twr_infl`, behind the unchanged Fortran routines. It is the only routine of the AeroDyn step with a wake-scale input, and the only one that needs a device path.

- Files (frozen → port): `modules/aerodyn/src/AeroDyn.f90` → overlay (blocks in `TwrInfl` `:6015-6081`, `TwrInflArray` `:6086-6140`; the helpers stay as the strict reference). C++: `src/modules/kokkos/src/tower-influence/` (new), one entry in `ofk_kernels.cmake`.
- Pin routines in scope: `SetDisturbedInflow` 3358-3400, `CheckTwrInfl` 5981-6012, `TwrInfl` 6015-6081, `TwrInflArray` 6086-6140, `CalculateTowerInfluence` 6142-6215, `getLocalTowerProps` 6219-6291, `TwrInfl_NearestLine2Element` 6298-6431, `TwrInfl_NearestPoint` 6437-6556 (598 lines).

## Contract (frozen signatures, pin; all private to module AeroDyn)
```fortran
subroutine SetDisturbedInflow(p, p_AD, u, RotInflow, GSInflow, m, errStat, errMsg)       ! :3358
subroutine TwrInfl( p, u, RotInflow, m, ErrStat, ErrMsg )                                 ! :6015
   writes m%DisturbedInflow(:,j,k) (overwrite), m%TwrClrnc(j,k); fatal "Tower strike." on first strike
subroutine TwrInflArray( p, u, RotInflow, m, Positions, Inflow, ErrStat, ErrMsg )         ! :6086
   real(ReKi) Positions(:,:) [in]; real(ReKi) Inflow(:,:) [inout, ACCUMULATES]; never raises tower strike
function CalculateTowerInfluence(p, xbar, ybar, zbar, W_tower, TwrCd, TwrTI) result(v)   ! :6142
```
- Inputs the kernel needs (flat pack, note §6 option (a)/(b)): tower mesh `Position + TranslationDisp` (R8 sum → ReKi), `Orientation` (R8Ki), the line2 element table, `RotInflow%Tower%InflowVel`, `u%TowerMotion%TranslationVel`, `p%TwrDiam/TwrCd/TwrTI` (parameters: content-validated cache), `p%TwrPotent`, `p%TwrShadow`; the point positions.
- Callers: `SetDisturbedInflow` (from `SetInputs` ×3/step and `SetInputsForFVW`), `SetInputsForFVW:4229` (overlay: sliced by unit 4b H3), `SetSectAvgInflow:3520`.

## Classes
- `ofk_twr_infl` strict and fast: class **B** on host backends (pointwise; the nearest-element search keeps element order and the first-minimum rule `dist < min_dist`, `:6384`). CUDA: ≤ 1e-12 (FMA, `sqrt`/`exp` ulps), per criteria.md.
- No reductions; no change of order is possible or needed.

## Placement
- Host execution space by default: per call N_b ≤ 300 points × NumTwrNds ≤ 50 (L1 fails for the blade-node calls).
- Device only for `TwrInflArray` on `r_wind` (wake-scale, L1 holds; L3 holds only when `V_wind` is already resident, i.e. with the IfW-on-device lane: phase 2). Until then the kernel runs on host threads in every build, which also fixes 4b's W5 (the loop is serial in CUDA builds, `OPENMP=OFF`).
- Runtime threshold `OFK_TWR_NMIN` (P4) for the device path, measured in the port.

## Audit list (from the note §9)
- #1 the `!$OMP` loop, `schedule(runtime)`, discarded per-point status → `l0_twr_array_threads`
- #2 `0.1` default-kind literal in the Bak model → `l0_twr_bak`
- #3 single-precision node snap `REAL(elem_position, SiKi)` + `EqualRealNos` → `l0_twr_node_snap`
- #8 mixed-kind `dot_product` (Skew_Mod orthogonal) in `SetDisturbedInflow` → `l0_disturbed_skew`
- #9 `TwrInflArray` accumulates into `Inflow`; `TwrInfl` overwrites `m%DisturbedInflow` → `l0_twr_accum`
- #18 `HUGE` sentinels and `EqualRealNos` guards → `l0_twr_guards`
- #19 tower strike: fatal in `TwrInfl`, never in `TwrInflArray`; warning printed once → `l0_twr_strike`
- #10 branches: `TwrPotent` 0/1/2 × `TwrShadow` 0/1/2 × found-on-element / nearest-point fallback → `l0_twr_branches`
- `CheckTwrInfl` zero-length element error path → `l0_twr_check`

## Gates in scope
- A1, A2, A3 (new `ofk_twr_*` symbols only), A5, A6 (two instances: tower data keyed per instance, no globals), A8.
- R1–R4, R6 (`ctest -R '5MW_Land\|MHK_RM1\|AWT_YFix\|ad_\|OLAF'`), R7 (thread counts), R8 for OLAF cases.
- P1 (kernel vs Fortran+OpenMP on `r_wind`), P2, P4 (r-test sizes not slower: host path), P6.
- L1–L4 recorded per call site (above). F: F-A5 (one `TwrInflArray` per `SetSectAvgInflow` call) only if S4 is also in; otherwise none.

## Owner / status / cost
Owner: aerodyn-step lane. Status: draft. Depends on: nothing for the host path; 4b phase 2 for the `SetInputsForFVW` call site (same lines `:4226-4235`).

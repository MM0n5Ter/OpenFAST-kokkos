# ad-wind (aerodyn-step sub-unit S1) — DRAFT card

Status: **draft** from the aerodyn-step analysis (`notes/aerodyn-step-placement.md` §10, 2026-12-11). Not started. Owner lane: aerodyn-step (owns the `AeroDyn.f90` overlay, §11 of the note).

## What it is
How AeroDyn calls the wind (InflowWind / SeaState WaveField) per step, and the input copies around those calls. Pure Fortran in the overlay, no Kokkos (like unit 4b): it removes work no caller reads (D1–D3 in the note's §3). The C++ step comes later, if it comes at all (decision Q2).

- Files (frozen → port): `modules/aerodyn/src/AeroDyn.f90` → overlay `src/modules/aerodyn/src/AeroDyn.f90` (already exists, unit 4b). New blocks only in `AD_UpdateStates` (`:1975-2003`, `:2042-2048`) and, optionally, `AD_CalcWind_Rotor` (`:2211-2262`).
- Pin routines in scope: `AD_UpdateStates` 1942-2054, `AD_CalcWind` 2056-2128, `AD_CalcWind_Rotor` 2130-2269, `AD_CalcWind_GS` 2271-2322 (378 lines).

## Contract (frozen signatures, pin)
```fortran
subroutine AD_UpdateStates( t, n, u, utimes, p, x, xd, z, OtherState, m, errStat, errMsg )   ! public, :1942
   real(DbKi) t; integer(IntKi) n; type(AD_InputType) u(:) [inout]; real(DbKi) utimes(:); type(AD_ParameterType) p
   type(AD_ContinuousStateType) x; type(AD_DiscreteStateType) xd; type(AD_ConstraintStateType) z
   type(AD_OtherStateType) OtherState; type(AD_MiscVarType) m [inout]
subroutine AD_CalcWind(t, u, FLowField, p, m, o, Inflow, ErrStat, ErrMsg)                    ! private, :2056
   (overlay adds optional ofkSkipWake, unit 4b H2)
subroutine AD_CalcWind_Rotor(t, u, FlowField, p, p_AD, m, RotInflow, StartNode, ErrStat, ErrMsg)   ! PUBLIC, :2130
subroutine AD_CalcWind_GS(t, u, FlowField, p, p_AD, m, GSInflow, StartNode, ErrStat, ErrMsg)       ! PUBLIC, :2271
```
- Side effects that callers see and that must stay: `m%Inflow(1)` after `AD_UpdateStates` (read by `SetInputsForAA` when `CompAA`, by `SetInputsForFVW(i=1)` with OLAF, and by the public `AD_CalcConstrStateResidual` `:3230`); `m%Inflow(i)`, i ≥ 2 (read only by `SetInputsForFVW(u(i), i)` with OLAF); `StartNode` arithmetic of the two public routines; `m%BEMT_u(1:2)` (written by `SetInputs` from `InflowInterp`).
- Callers (scripts/callers.sh): glue `FAST_Funcs.f90:465` (`AD_UpdateStates`, `size(u) = InterpOrder+1`), `:1084`/`:1089` (`AD_CalcWind_Rotor`/`_GS` direct, tight coupling), ADI `AeroDyn_Inflow.f90:248` (`size(u) = 2`), Jacobians `AeroDyn.f90:7487-8255` (out of scope, must keep working).

## Changes proposed (each class B)
| ID | Change | Condition | Calls per step saved |
|---|---|---|---|
| W1 | skip `AD_CalcWind(u(i))` for i ≥ 2 at `:1977` | `Wake_Mod /= FVW` | size(u) − 1 (1 driver, 2 glue) |
| W2 | skip the `:1996` `AD_CalcWind` for i = 2; keep i = 1 only if decision Q6 says `m%Inflow(1)` must stay valid for `AD_CalcConstrStateResidual` | `Wake_Mod /= FVW .and. .not. any(CompAA)` | 1 (or 2) |
| W3 | `uInterp`/`InflowInterp`: replace `MESH_NEWCOPY` + destroy per call with a persistent copy updated by `MESH_UPDATECOPY` | always | 2 allocating copies + 2 destroys of all AD meshes |
| W4 (optional) | `AD_CalcWind_Rotor`: one IfW call on a packed point list instead of 3 + NumBl | IfW pointwise; `StartNode` kept | NumBl + 2 IfW call setups per wind call |
Gain (note §2.3, estimate from measured shares): W1+W2 save 0.8–1.1% of wall (5MW glue), 7–10.5% (`ad_5MW_GSPotent`), 17–26% (`ad_MHK_RM1_Fixed`); W3 removes `AD_CopyInput` (1.0–3.7% measured).

## Classes
Every output class **B** (bitwise, all modes, all builds): the change only removes evaluations nobody reads, or replaces an allocating copy with a non-allocating copy of the same values. W4 is class B only if `IfW_FlowField_GetVelAcc` is pointwise for every field type (uniform, grid, user, external); otherwise W4 is dropped.

## Audit list (from the note §9)
- #13 aliasing `m` / `m%Inflow(1)` → `l0_wind_alias`
- #14 position rounding `real(TranslationDisp + Position, ReKi)` → `l0_wind_pos_round` (W4 only)
- #15 rotor loop, `StartNode`, GS from rotor 1 → `l0_wind_multirotor`
- #16 `m%Inflow(1)` read by `AD_CalcConstrStateResidual` → `l0_wind_constr_resid`
- #11 MHK offsets (`PosOffset`, WaveField with `CompSeaSt`) → `l0_wind_mhk`
- #22b `Position` is a pointer shared by sibling meshes → `l0_wind_sibling_mesh` (W3, W4)
- #23 the pin's own comments `:1975`, `:1988`
- 4b overlap: W1/W2 touch the same lines as 4b's H2 blocks (overlay `:1974-2011`) → merge after 4b phase 2 (note §11)

## Gates in scope
- A1, A2 (`a2.sh` on `AeroDyn.f90`), A4, A5, A6 (`ad_QuadRotor_OLAF`, two-instance driver).
- R: L0 above, class B; R6 `ctest -R 'ad_\|5MW_Land\|MHK_RM1\|AWT_YFix\|OLAF'` identical `.outb` (B: bitwise, not tolerance); R7.
- P2/P4: time per step not slower on any r-test; report the measured saving on `5MW_Land_DLL_WTurb` and `ad_5MW_GSPotent`.
- L, F: not applicable (no kernel); F1 argument recorded per change above.
- Mutations: each skip predicate flipped (FVW on, `CompAA` on, `i = 1` skipped) must change an `.outb` or fail an L0.

## Owner / status / cost
Owner: aerodyn-step lane. Status: draft. Analysis cost: see `tools/cost/ledger.csv` (row written by the orchestrator).

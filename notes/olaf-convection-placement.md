# OLAF wake convection: placement, fusion and audit for the port (unit `wake-convection`)

Drafted 2026-12-20 from a read of `deps/openfast` @ `12fa3fc`; every `file:line` is on that pin. This note follows the structure of [olaf-placement.md](olaf-placement.md) and refers to it instead of repeating it. It is package F of [benchmarks.md](benchmarks.md). Card: [tests/wake-convection/unit.md](../tests/wake-convection/unit.md).

Scope set by the user (2026-12-20): **port this code**. Whether the port pays off in run time is not a question this note answers. The performance gates (P*) still apply to the finished port.

## 0. Summary

**Two findings that shape the port:**
1. **The kernels run in the host execution space in this unit; the device needs wake residency, which is a later, separate unit.**
   - Every routine here is wake-sized and runs every step (L1, L2 hold).
   - L3 fails for the device: InflowWind stays a host library call (decision #14), so the marker positions go to the host every aero step (`SetRequestedWindPoints`, `FVW_Subs.f90:596,603`) and the wind comes back from the host every wake step (`DistributeRequestedWind_NWFW`, `FVW_Subs.f90:686,693`). The circulation solve, `Map_*`, VTK and the glue's state copies also read `x` on the host (§4).
   - Moving the update to the device would replace today's lattice upload with a download every step, not remove it. Residency also brings the A7 obligations (copies, rollback, re-evaluation).
   - So: one Kokkos source per kernel (strict/fast, as every unit), run in `DefaultHostExecutionSpace` on unmanaged views of the Fortran arrays (through the type views, decision #17). Nothing crosses host↔device; **A7 holds by construction.** This matches olaf-placement §0 ("host in month 1; GPU in phase 2").
2. **No r-test case reaches several branches** (§1.3): RK4, a frozen near wake (`nNWPanelsFree < nNWPanels`), `FreeWakeStart` inside the run, a single frozen row (division by zero, audit C4) and MHK ground. L0 must cover them with synthetic inputs, plus one modified deck per branch for the system check (pin vs port on the same modified deck).

| Group | Routines (pin) | Decision | Why |
|---|---|---|---|
| **K1 derivative** | `FVW_CalcContStateDeriv` minus its `WakeInducedVelocities` call (`FVW.f90:801-1017`): 4 mean reductions, frozen-wake fills, `dxdt = Vwnd (+ Vind)`, Eps rates | **Kokkos, host space** | wake-sized (L1), 1× (Euler) or 4× (RK4) per wake step (L2); L3 fails for device (finding 1) |
| **K2 Euler update** | `FVW_Euler1` update (`FVW.f90:1085-1092`) | **Kokkos, host space** | same |
| **K3 RK4 stages** | `FVW_RK4` stage arithmetic (`FVW.f90:1213-1313`); the copies and input interpolation stay Fortran | **Kokkos, host space**; orchestration Fortran | same; `x_tmp` must stay a registry object because `WakeInducedVelocities` takes one (§4) |
| **K4 interpolation** | `FVW_ContStates_Interp` (`FVW.f90:1023-1057`) | **Kokkos, host space** | per aero step when overcycling |
| **K5 propagation** | `PropagateWake` (`FVW_Subs.f90:325-398`) | **Kokkos, host space** | 1× per wake step, 2× when overcycling |
| **K6 ground clamp** | `FakeGroundEffect` (`FVW_Subs.f90:1661-1712`) | **Kokkos, host space**; the two `print*` warnings stay in the Fortran shim | per aero step; L4: I/O stays Fortran |
| **K7 wind-point pack** *(proposed, decision D1)* | `SetRequestedWindPoints` NW/FW part (`FVW_Subs.f90:592-605`), `DistributeRequestedWind_NWFW` (`FVW_Subs.f90:668-696`) | **Kokkos, host space** | wake-sized pack/unpack on the same lattice, per step |
| Glue, stays Fortran here | `FVW_UpdateStates` control flow (`FVW.f90:567-796`), `PrepareNextTimeStep`/`RollBack` (`:768-782`), `Map_LL_NW`, `Map_NW_FW` (`FVW_Subs.f90:191-322`), `FVW_CopyContState` calls | **Fortran now; plain C++ with the `FVW.f90` glue unit** | O(nSpan) or control flow; calls UA, AirfoilInfo, mesh interpolation |

`DEV_VERSION` and `OLAF_PROFILING` are compile-time `.False.` (`FVW_Subs.f90:60-61`): their blocks are not ported.

## 1. Anatomy: who calls the convection, and how often

Per aero step, `FVW_UpdateStates` (`FVW.f90:567`) runs, in order:

```
FVW_UpdateStates(t)                                              FVW.f90:567
 ├─ re-evaluation test |t - OldWakeTime| < 0.25 DTaero → RollBack (nNW--, nFW--), recompute   :597-616
 ├─ Wings_Panelling, Map_LL_NW, Map_NW_FW                         :631-633   O(nSpan)
 ├─ if ComputeWakeInduced (every DTfvw):
 │   ├─ DistributeRequestedWind_NWFW(u(1)%V_wind)  ── K7          :645       O(N) unpack
 │   ├─ [overcycling] FVW_CopyContState(x → m%x1)                 :649       O(N) copy (Fortran)
 │   ├─ Euler: FVW_Euler1 ── K1 ×1 + K2                           :653
 │   │  RK4:   FVW_RK4    ── K1 ×4 + K3, 5 FVW_CopyContState      :655, :1181-1185
 │   ├─ PrepareNextTimeStep (nNW++, nFW++)                        :665
 │   ├─ PropagateWake(x) ── K5                                     :668
 │   └─ [overcycling] PropagateWake(m%x1) ── K5 again; Copy x → m%x2   :675, :680
 ├─ [overcycling] FVW_ContStates_Interp(x1, x2 → x) ── K4          :706       O(N), every aero step
 ├─ Wings_Panelling, Map_LL_NW, Map_NW_FW                         :711-717
 ├─ FVW_CalcConstrStateResidual (circulation solve, ported 4a)    :727
 ├─ Map_LL_NW, Map_NW_FW (again; and again after UA_SetGammaDyn)  :731-743
 ├─ FakeGroundEffect ── K6                                         :750       every aero step
 └─ SetRequestedWindPoints ── K7                                   :753       every aero step
```

Inside K1 (`FVW_CalcContStateDeriv`), when `t >= FreeWakeStart` (`:846`): `WakeInducedVelocities` (`:855`, ported by units 1–3), then the means and fills (`:857-930`) and `dxdt = Vwnd + Vind` (`:951-954`); otherwise `dxdt = Vwnd` (`:962-965`). Then the first NW rows are zeroed (`:968-970`) and the Eps rates set (`:975-1007`).

### 1.1 Calls per step

| Routine | Per aero step | Per wake step (DTfvw) | Multiplier |
|---|---|---|---|
| K1 | — | 1 | ×4 with RK4 (`IntMethod=1`) |
| K2 / K3 | — | 1 | — |
| K5 | — | 1 | ×2 when overcycling (`DTfvw > DTaero`, `:596`) |
| K4 | 1 when overcycling | — | — |
| K6, K7 pack | 1 | — | — |
| K7 unpack | — | 1 | — |
| Re-evaluation (glue `NumCrctn ≥ 1`) | the whole wake step is redone at the same `t` | | ×(1+NumCrctn) |

### 1.2 Options read here, defaults (`FVW_IO.f90`)

`IntMethod` default Euler (`:38`, `idEuler1=5`, `idRK4=1`, `FVW_Subs.f90:22-27`); `DTfvw` default `DTaero` (`:39`), must be ≥ DTaero (`:208`); `FreeWakeStart` default 0 (`:40`); `nNWPanelsFree`/`nFWPanelsFree` default to the totals (`:54`, `:56`); `WakeRegMethod` default Age (`:64`), valid {1 Constant, 3 Age} (`FVW_Subs.f90:37`, checked at `FVW_IO.f90:196`): **Stretching (2) is rejected at input, so its empty branch (`FVW.f90:989-990`) is dead.** `FWnSpan = 1` is a module parameter (`FVW_Subs.f90:59`).

### 1.3 r-test coverage of the branches

| Branch | r-test cases | L0 needed |
|---|---|---|
| Euler, free wake, Age regularization | `ad_BAR_OLAF*`, `ad_B1n2_OLAF`, `ad_Sphere_OLAF`, `ad_QuadRotor_OLAF`, glue 5MW OLAF cases | yes (random) |
| Constant regularization | `ad_Kite_OLAF`, `ad_VerticalAxis_OLAF`, `ad_EllipticalWingInf_OLAF`, `ad_HelicalWakeInf_OLAF` | yes |
| Not free (`t < FreeWakeStart`) | `ad_EllipticalWingInf_OLAF`, `ad_HelicalWakeInf_OLAF` (`FreeWakeStart=99999`) | yes |
| FW partly free (`nFWFree < nFWMax`) | `ad_Kite_OLAF`, `ad_QuadRotor_OLAF`, `ad_VerticalAxis_OLAF` | yes |
| No far wake (`nFWMax = 0`) | `ad_B1n2_OLAF`, `ad_Sphere_OLAF`, glue 5MW OLAF | yes (audit C9) |
| Overcycling | `5MW_Land_QuadRotor_DLL_WSt_OLAF` (DT 0.025, DTfvw 0.05), `5MW_MRSemi_DLL_WSt_WavesIrr` (0.02, 0.1) | yes |
| Re-evaluation (glue correction) | `5MW_Land_QuadRotor_DLL_WSt_OLAF` (`NumCrctn=1`) | system only |
| **RK4** | **none** | **yes + modified deck** |
| **Frozen near wake** | **none** | **yes + modified deck** |
| **`FreeWakeStart` inside the run** | **none** (only 0 or 99999) | **yes + modified deck** |
| **MHK ground** | not checked here | yes |

## 2. Sizes

Markers (points) per wing iW: `(nSpan_iW+1)(nNWMax+1)` near wake, `(FWnSpan+1)(nFWMax+1) = 2(nFWMax+1)` far wake, with `nNWMax = nNWPanels+1`, `nFWMax = nFWPanels` (`FVW.f90:97-98`). Panels: `nSpan_iW·nNWMax` and `nFWMax`. Per marker the unit touches `r` (3), `dxdt%r` (3), `Vwnd` (3), `Vind` (3); per panel `Gamma` (1), `Eps` (3), `dxdt%Eps` (3).

| Case | Wings × nSpan | nNWPanels / nFWPanels | Markers N | State touched per wake step (8-byte reals) |
|---|---|---|---|---|
| Benchmark 3 `bar-180` (`benchmarks/phase-vi-bar/bar/prepare.py`) | 3 × 29 | 140 / 40 | 3·30·142 + 3·2·41 = 13,026 | ≈ 1.9 MB |
| Realistic long wake, 15 MW class (illustration) | 3 × 50 | 600 / 1200 | 3·51·602 + 3·2·1201 = 99,312 | ≈ 14 MB |

## 3. Kernel shapes → pattern (one source, two modes)

All index spaces are closed-form over `(iW, iSpan, iAge, component)`; no `iHead` counters. Wings can have different `nSpan` (ragged): launch per wing, or flatten with a per-wing offset table built once.

| Kernel | Shape | Pattern | Strict order matches Fortran? |
|---|---|---|---|
| K1 means (4) | reduction over ≤ N markers into a 3-vector | strict: one serial loop in Fortran order `iW → j → k`, components accumulated per point (`FVW.f90:861-863` etc.) | B |
| K1 fills, `dxdt`, Eps rates | elementwise | `MDRangePolicy` over (iSpan, iAge) per wing | B |
| K2, K3 | elementwise | same | B (no contraction in strict) |
| K4 | elementwise over the full allocated arrays | same | B |
| K5 | in-place descending shift | **parallel over columns (iW, iSpan, component), serial descending loop over iAge inside**: race-free in place, no second buffer, same writes as the Fortran | B |
| K6 | elementwise + integer count reduction | `parallel_reduce` of two integers (exact in any order) | B |
| K7 | elementwise reshape | `parallel_for`, closed-form offsets | B (copies only) |

**Class per output (decision D2, recommendation: B in both modes).** The unit is copies, one multiply-add per element and short reductions. Fast mode with FMA and a parallel reduction order would be R1, but the reductions feed the frozen-wake and far-wake velocities, which feed every later step (R8 drift), and the memory-bound loops gain nothing from FMA. Recommended: compile both modes without contraction and keep the serial reduction order, as decision #15 did for the circulation solve. Then strict = fast = B and R8 drift is 0 by construction.

## 4. Who owns the state, and who reads it

**Owner: Fortran**, unchanged. The kernels receive unmanaged host views of `x%W(iW)%{r,Gamma,Eps}_{NW,FW}`, `m%dxdt`, `m%W(iW)%{Vind,Vwnd}_{NW,FW}` through the type views (`src/modules/kokkos/src/types/FVW_Views.hpp`). No C++ object keeps wake data between calls, so glue copies, rollback and several instances cannot see stale data (A6, A7 by construction). The unit needs **no handle**: the means are four 3-vectors computed serially (D2).

Readers of `x` outside this unit, every step (all host): `Map_LL_NW`/`Map_NW_FW` (`FVW_Subs.f90:191,257`; `PlaceTipRoot` reads the last NW row, `:290`); the circulation solve (`FVW_Wings.f90:405-441`); the induced-velocity units through `ofk_iv_lattice` (device mirror, re-validated by `memcmp`, `src/modules/kokkos/src/induced-velocities/induced_velocities.cpp:290-312`); `SetRequestedWindPoints` (`FVW_Subs.f90:596,603`); `WriteVTKOutputs` (`FVW_IO.f90:591,601`, also `m%dxdt%r`); the glue's state copy `AD_CopyContState` (`FAST_Funcs.f90:1617`); the overcycling copies (`FVW.f90:649,680`) and RK4's copies (`FVW.f90:1181-1185`).

**RK4 scratch.** `x_tmp` is passed to `FVW_CalcContStateDeriv` → `WakeInducedVelocities(p, x_tmp, m)`, which takes a registry `FVW_ContinuousStateType`. So `x_tmp` and `k1..k4` stay Fortran locals created by `FVW_CopyContState` (host allocation per wake step, pin behaviour; P6 counts device allocations only). K3 does the stage arithmetic on their arrays. Revisit when the `FVW.f90` glue moves to C++.

**What crosses host↔device in this unit: nothing.** For the later residency unit, the per-step crossings that remain whoever owns `x` are: `Vwnd` H2D (24 B × N per wake step, InflowWind is host), `r` D2H (24 B × N per aero step, for `SetRequestedWindPoints`), and the whole state D2H whenever the glue copies or VTK writes. Its design should start from olaf-unit4.md §2.3 (write back at every API exit, validate by content at entry).

## 5. Fusion candidates

Legality per criteria F1–F5; class per §3.

| ID | Fuse what | Where | Gain | Legality | Phase |
|---|---|---|---|---|---|
| **F3** (olaf-placement) | K1 `dxdt` + Eps rates + K2 Euler update → one elementwise kernel writing both `m%dxdt` and `x` | `FVW.f90:951-1007`, `:1085-1092` | 3 passes → 1 | **B**. F1: `m%dxdt` is read by VTK (`FVW_IO.f90:591`) and by `PropagateWake` (`FVW_Subs.f90:380-395`), so it is still written (side output). The 4 means must finish first (they feed the frozen and FW fills): keep them a separate kernel | this unit, behind `OFK_FUSE` (F5) |
| **F4** (olaf-placement) | K5: the 8 shifts → one launch over columns | `FVW_Subs.f90:337-395` | 8 launches → 1 | **B**: column-serial in place (§3) needs no double buffer and keeps the layout | this unit |
| **C1** | K3: `k_i = dt·dxdt` and `x_tmp = x + c·k_i` per stage | `FVW.f90:1213-1268` | 2 passes → 1 per stage | **B**: `k_i` is a local copy no caller reads (F1) | this unit |
| **C2** | K3 final: `comb = (k1+2k2+2k3+k4)/6`, `x += comb`, `dxdt = comb/dt` | `FVW.f90:1286-1313` | 3 passes → 1 | **B** if `comb` is rounded once and reused exactly as the Fortran stores it in `m%dxdt` before dividing | this unit |
| **C3** | K6 ground clamp + K7 pack (adjacent, `FVW.f90:750-753`) | `FVW_Subs.f90:1683-1705`, `:592-605` | 2 passes → 1 | **B**, but the index spaces differ (K6 active rows `1:nNW+1`, K7 all rows `1:nNWMax+1`): a masked kernel. Optional; only if D1 puts K7 in the unit | optional |

**Do not fuse:**
- K1 with `WakeInducedVelocities`' unpack (olaf-placement F2): different unit, and `m%W%Vind_*` sentinels (`-9999`, `2222`, `FVW_Subs.f90:1450-1452`) are written there.
- K5 with K2/K3: `PrepareNextTimeStep` changes `nNW`/`nFW` in between (`FVW.f90:665`), and the overcycling copy to `m%x1` comes before both.
- K6 with K2: `Map_*` and the circulation solve run between them (`FVW.f90:711-743`), and K6 runs every aero step, K2 every wake step.
- Anything across `FVW_UpdateStates` ↔ `FVW_CalcOutput` (F4).

## 6. Audit list (each with its L0 case)

| # | Trap | Where | Action | L0 case |
|---|---|---|---|---|
| C1 | `CoreSpreadAlpha = 1.25643` is a default-kind literal (the only hit of `scripts/literal-kinds.py` on these files): its value depends on `-fdefault-real-8` | `FVW_Subs.f90:56`, used `FVW.f90:992` | pass `visc_fact` (or the constant) from Fortran | `l0_ccsd_regage` in single and double builds |
| C2 | `1_ReKi` is an **integer** literal of kind ReKi; `(1-fact)*s1 + fact*s2` order fixes the rounding | `FVW.f90:1047-1052` | same expression order, real arithmetic | `l0_interp` |
| C3 | `fact` is computed from `DbKi` times, then stored as ReKi | `FVW.f90:1044` | compute in Fortran, pass `fact` | `l0_interp` (single build) |
| C4 | Frozen-NW scale divides by the **integer** `nNWMax+1-(nNWFree+2)`, which is 0 when `nNWPanels = nNWPanelsFree+1` → Inf/NaN in the one frozen row | `FVW.f90:872` | reproduce IEEE result, no guard | `l0_ccsd_frozen_one_row` |
| C5 | `UiScale` mixes integer `j` with ReKi, left to right | `FVW.f90:872` | same order and conversions | `l0_ccsd_frozen` |
| C6 | `VmeanNWFixed` is 0/0 when there is no frozen wake and is never used outside `DEV_VERSION` | `FVW.f90:893-899` | drop; test that no output changes | `l0_ccsd_nofrozen` |
| C7 | Means: Fortran order `iW → j → k`, 3-vector accumulate, division by integer count; `VmeanNWFree` window `max(nNWEff-20,2) .. nNWEff+1` | `FVW.f90:849, 858-909` | serial in strict (and fast, D2) | `l0_ccsd_means` (nNWEff < 22 and > 22) |
| C8 | No free FW (`nFWEff = 0`): `VmeanFWFree` comes from `VmeanNW` or `VmeanNWFree·kFrozenNWEnd`, and FW row 1 is overwritten | `FVW.f90:910-923` | port both arms | `l0_ccsd_nofw`, `l0_ccsd_nofw_frozen` |
| C9 | The non-free FW fill `nFWFree+1 : nFWMax+1` writes row 1 when `nFWMax = 0` | `FVW.f90:926-930` | reproduce | `l0_ccsd_nfwmax0` |
| C10 | `dxdt%r` is written only on active rows `1:nNW+1`, `1:nFW+1`; other rows keep earlier values (`-999999` at init, `FVW.f90:257-260`, then shifted by K5), and VTK reads them | `FVW.f90:951-965` | never touch inactive rows | `l0_ccsd_inactive_rows` (prefilled sentinels) |
| C11 | Eps rates (Age) cover the **whole allocated** Eps arrays from `iNWStart`, not the active rows; `visc_fact/Eps` with Eps = 0 gives Inf; then rows `1:iNWStart` are zeroed, overwriting row `iNWStart` | `FVW.f90:995-996, 1005-1007` | same ranges, same order | `l0_ccsd_eps_fullrange` (zero Eps in an inactive row) |
| C12 | First NW rows `1:iNWStart-1` get zero velocity; with `WakeAtTE` false that range is empty | `FVW.f90:968-970`, `:104-106` | port both `iNWStart` values | `l0_ccsd_inwstart1`, `…2` |
| C13 | `t >= FreeWakeStart` compares DbKi with ReKi | `FVW.f90:846` | evaluate in Fortran, pass a flag | `l0_ccsd_freewakestart` (t just below/at/above) |
| C14 | Euler: r over points `1:nNW+1`, Eps over panels `1:nNW`; FW only if `nFW > 0`; `x + dt·dxdt` with `dt = real(DTfvw, ReKi)` must not contract to FMA in strict | `FVW.f90:1080, 1085-1092` | no contraction | `l0_euler` (nFW = 0 and > 0) |
| C15 | RK4: `0.5` default-kind (exact); `comb = (k1 + 2k2 + 2k3 + k4)/6` left to right; `m%dxdt` stores `comb/dt`, not the last stage; inactive rows of `x_tmp` equal `x` (full copy) | `FVW.f90:1213-1313` | same order; keep the Fortran copies | `l0_rk4` |
| C16 | RK4 uses the same wind `Vwnd` for all four stages (unpacked once from `u(1)`, `FVW.f90:645`); the `u` argument of CCSD is unused (`:1009`) | `FVW.f90:645, 1191-1274` | keep; do not re-query wind per stage | `l0_rk4` (wind fixed across stages) |
| C17 | K5 in-place descending shifts with different ranges: r_FW ages `nFWMax+1..2` always; Gamma/Eps FW `nFWMax..2` only if `nFWMax > 0`; r_NW `nNWMax+1..iNWStart+1`; Gamma/Eps NW only if `nNWMax > 1` | `FVW_Subs.f90:337-376` | column-serial descending | `l0_propagate` (each flag) |
| C18 | Sentinels written by K5: `r_FW(:,:,1)`, `r_NW(:,:,1:iNWStart)`, `Gamma_NW(:,1:iNWStart)` = `-999.9` | `FVW_Subs.f90:343, 364, 374` | reproduce | `l0_propagate` |
| C19 | **Pin quirk**: `Gamma_FW(1, 1:FWnSpan-1) = -999.9` has the indices swapped; with `FWnSpan = 1` the range is empty, so nothing is written. Do not "fix" it | `FVW_Subs.f90:353` | port as a no-op, with a comment | `l0_propagate_fw_gamma` (Gamma_FW(:,1) unchanged) |
| C20 | K5 also shifts `m%dxdt%r` (FW row 1 kept, NW rows `1:iNWStart` zeroed) but not `dxdt%Eps`; with overcycling K5 runs twice (on `x` and `m%x1`), so `m%dxdt` is shifted twice per wake step | `FVW_Subs.f90:380-395`, `FVW.f90:668, 675` | reproduce both calls | `l0_propagate_twice`; system `5MW_Land_QuadRotor_DLL_WSt_OLAF` |
| C21 | K6: `GROUND = 1.e-4_ReKi + zGround` (minus `WtrDpth` for MHK), strict `<`, clamp to `GROUND + zGroundPush`; active rows only; counts feed `print*` | `FVW_Subs.f90:1675-1711` | return counts; print in Fortran with the same list-directed `print*` | `l0_ground` (points exactly at GROUND; MHK on/off) |
| C22 | **Pin quirk**: `FakeGroundEffect` is called with `FVW_UpdateStates`' own `ErrStat, ErrMsg` (`FVW.f90:750`) and resets them to "none" (`FVW_Subs.f90:1672-1673`), hiding an earlier non-fatal error (e.g. `UA_SetGammaDyn`, `:739`) | `FVW.f90:750` | keep the call as is in the shim | `l0_ground_errstat` |
| C23 | K4 runs over the **full allocated** arrays (sentinels interpolate to sentinels); a bad `times` sets `ErrStat` but does not return, so the interpolation still runs | `FVW.f90:1035-1053` | reproduce | `l0_interp_bad_times` |
| C24 | Ragged wings: each wing has its own `nSpan` and array extents (`size(m%W(iW)%Vind_NW,2)`) | `FVW.f90:861, 873` | per-wing extents from the views | `l0_ragged_wings` |
| C25 | Re-evaluation rolls back `nNW`/`nFW` only (`FVW.f90:776-782`), not the lattice; the glue then recomputes from its own copy of `x` | `FVW.f90:597-616` | glue stays Fortran; stateless kernels | system `5MW_Land_QuadRotor_DLL_WSt_OLAF` (`NumCrctn=1`) |
| C26 | K7: the pack passes **all** rows (`1:nNWMax+1`), not only active ones, and puts them at fixed offsets after the LL control points; InflowWind skips points at (0,0,0) (`FVW_Subs.f90:580`); the wake-wind unit's slices depend on those offsets (`ofk_ww_slices`, overlay `FVW_Subs.f90:733`) | `FVW_Subs.f90:585-605, 676-695` | same offsets; keep the GridOut and panel parts in Fortran | `l0_windpack` |
| C27 | `zGroundPush` has the registry default `0.1`, a default-kind literal (`FVW_Types.f90:190`; `scripts/literal-kinds.py` does not scan `*_Types.f90`) | `FVW_Subs.f90:1679` | take it from `p` through the view, never as a C++ constant | `l0_ground` (single and double builds) |

No OpenMP directive is in these routines (`grep -n '!$OMP\|^\s*!OMP'` finds none), so every Fortran oracle build is class B for this unit regardless of `OPENMP`.

## 7. How `scripts/kernel-inventory.py` relates to this note

The script rates `PropagateWake`, `FakeGroundEffect` and `SetRequestedWindPoints` DEVICE (wake loops 6, 2, 3), `FVW_CalcContStateDeriv` HOST (wake 5, 5 allocations) and `FVW_Euler1`, `FVW_RK4`, `FVW_ContStates_Interp` HOST with wake 0. The last three are wrong in kind: their work is in whole-array statements, which the loop counter does not see. This note places all of them by the call graph and L3 (§0), not by the hint.

## 8. Decision points for the user (before the port)

Outcome (2026-12-20): D1 yes (user); D2–D4 as recommended.

| # | Question | Recommendation |
|---|---|---|
| D1 | Unit boundary: K1–K6 only, or also the wind-point pack and unpack (K7)? | **Include K7**: same lattice, same loops, and it removes the last wake-sized Fortran loop from the step besides the glue. `Map_*` and `FVW_UpdateStates` go with the `FVW.f90` glue unit (plain C++). |
| D2 | Fast mode: B (no FMA, serial means, as #15) or R1 (FMA, parallel means)? | **B in both modes.** |
| D3 | Execution space: host now, device with a later residency unit? | **Yes** (finding 1). |
| D4 | RK4 scratch: keep the pin's `FVW_CopyContState` copies? | **Yes** for this unit; revisit with the glue port. |

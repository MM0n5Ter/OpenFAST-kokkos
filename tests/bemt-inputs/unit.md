# bemt-inputs (aerodyn-step sub-unit S4)

Status: **card + kernel + L0 phase (2026-12-11): mesh orientation and sector averaging ported and proven at L0; the rest of the unit is in "Resume".** No shim in `AeroDyn.f90` yet (next phase; design below). Brief: `notes/agent-briefs/2026-12-11-u5-s4-bemt-inputs-kernel.md`. Analysis: `notes/aerodyn-step-placement.md` §2, §6–§10 (row S4, F-A5). Decision #16 (host space, flat pack, BLAS in strict).

## What it is
The code that turns AeroDyn's meshes and disturbed inflow into the BEMT / FVW / AA inputs, called 3 times per step per rotor through `SetInputs` (§3 of the placement note). Pin `AeroDyn.f90` (12fa3fc): `SetInputs` :3323-3354, `SetSectAvgInflow` :3404-3542, `SetInputsForBEMT` :3548-3865, `DiskAvgValues` :3867-3945, `StorePitchAndAzimuth` :3947-3978, `TwistToeCant_FromLocalPolar` :3982-3998, `Calculate_MeshOrientation_{Rel2Hub :4001-4049, NoSweepPitchTwist :4052-4106, LiftingLine :4108-4141}`, `SetInputsForFVW` :4144-4247, `SetInputsForAA` :4250-4282.

Measured share of wall (placement note §2.2, pin, 1 thread): orientations (`EulerExtract` + 3×3 `LAPACK_dgemm` per node, plus `StorePitchAndAzimuth`) 1.5–5.6%; IfW inside `SetSectAvgInflow` 8.3% on `AWT_YFix_WSt` (+2.6% for the per-node `TwrInflArray` OpenMP regions, S2).

## Kernel cut (proposed, and what this phase did)
| # | Kernel | Pin routines | Shape | Status |
|---|---|---|---|---|
| K1 | **orientation** `ofk_bi_pitch_azimuth`, `ofk_bi_nspt_*`, `ofk_bi_ll_*`, `ofk_bi_rel2hub_*`, `ofk_bi_ttc_*` | `StorePitchAndAzimuth`, `Calculate_MeshOrientation_{NoSweepPitchTwist,LiftingLine,Rel2Hub}`, `TwistToeCant_FromLocalPolar` | per blade, per node elementwise; one C call per blade | **done**: L0, mutations, timing |
| K2 | **sector averaging** `ofk_bi_sect_points_*`, `ofk_bi_sect_avg_*`, `ofk_bi_sect_buffers_*` | `SetSectAvgInflow` | sector points of all nodes → **one** wind call → weighted sums → **one** `TwrInflArray` call (F-A5) | **done**: L0 (on wind/tower stand-ins), mutations, timing (stand-ins) |
| K3 | disk averages | `DiskAvgValues` | two serial sums over (k, j), then 3-vector algebra and `atan2` per blade | Resume |
| K4 | BEMT input assembly | `SetInputsForBEMT` (skew angles, `psi_s`, `rLocal`, `drdz`, `theta/toe/cant`, `Vx/Vy/Vz`, `omega_z`, TSR); calls K1, K3 | per node elementwise + one `max` reduction (TSR) | Resume |
| – | `SetInputs` | 3 calls, no arithmetic of its own | stays Fortran (it only dispatches) |
| – | `SetInputsForFVW`, `SetInputsForAA` | copies into another module's inputs (FVW 0.05–0.15% own; AA only with `CompAA`) | stay Fortran: no kernel gains anything (brief). `SetInputsForFVW` reuses K1 through the shimmed routines it calls (:4176-4189), and its `TwrInflArray` (4b H3) is S2's |

K1 entry points follow the pin routines one to one, so each shim replaces one routine body and every caller (including `SetInputsForFVW` and `RotWriteOutputs` :2607) gets the kernel without being edited (A2).

## Files
| Path | Role |
|---|---|
| `src/modules/kokkos/src/bemt-inputs/bemt_inputs.hpp` | C API and environment switches |
| `…/bemt_inputs_body.hpp` | the one body (EulerExtract/EulerConstruct, inline matmul, the routines) |
| `…/bemt_inputs_strict.cpp`, `…_fast.cpp` | the two mode TUs (`ofk_bi::strict`, `ofk_bi::fast`) |
| `…/bemt_inputs.cpp` | mode / gemm selection, weak `dgemm_` binding, sector batch buffers per instance, C entry points |
| `…/bemt_inputs_common.hpp` | declarations shared by the TUs (ODR macro) |
| `…/ofk_bemt_inputs.inc` | Fortran `bind(C)` interface block for the shim |
| `src/modules/kokkos/ofk_kernels.cmake` | the unit's appended block: 3 sources, both TUs FMA-free |
| `tests/bemt-inputs/extract_oracle.py` | oracle: pin :3404-3542 and :3867-4141 verbatim (first/last lines asserted), renamed `*_ref` outside strings and comments |
| `tests/bemt-inputs/bi_types.f90` | reduced registry types (pin names, kinds, ranks) + real ModMesh meshes |
| `tests/bemt-inputs/bi_stubs.f90` | stand-ins for `IfW_FlowField_GetVelAcc`, `WaveField_GetWaveVelAcc_AD`, `TwrInflArray` (pin interfaces; pointwise; warn/fail on request; External field by index) |
| `tests/bemt-inputs/bi_shim_l0.f90` | the PORT side: the shim bodies designed for the overlay, run by L0 |
| `tests/bemt-inputs/l0_bi.f90` | L0 driver (fixed + random cases, A6/A7/P6) and timing (`OFK_L0_PERF=1`) |
| `tests/bemt-inputs/mutate.py`, `r7.sh`, `timing.sbatch`, `gpu_mig.sbatch`, `CMakeLists.txt` | mutation check, R7, timing job, CUDA/AMD job, test tree |

Build trees (standalone test trees, none is an OpenFAST build): `opt/build/u10-bi-omp` (DP), `u10-bi-omp-sp` (SP), `u10-bi-cuda-a100`, `u10-bi-mut`, `u10-bi-mut-sp` (+ copies `u10-bi-mut-root`, `u10-bi-mut-root-sp`). Job logs and binaries: `opt/build/u10-jobs/`.

## Contract (frozen, pin `AeroDyn.f90`; all private to module AeroDyn)
```fortran
subroutine StorePitchAndAzimuth(p, u, m, ErrStat, ErrMsg)                                            ! :3947
subroutine TwistToeCant_FromLocalPolar(secMesh, R_li, twist, toe, cant)                               ! :3982
subroutine Calculate_MeshOrientation_Rel2Hub(Mesh1, HubMotion, x_hat_disk, orientationAnnulus, &
                                             elemPosRelToHub_save, elemPosRotorProj_save)             ! :4001 (3 optionals)
subroutine Calculate_MeshOrientation_NoSweepPitchTwist(p, u, m, twist, toe, cant, ErrStat, ErrMsg)    ! :4052 (twist/toe/cant optional)
subroutine Calculate_MeshOrientation_LiftingLine(p, u, m, twist, toe, cant, ErrStat, ErrMsg)          ! :4108
subroutine SetSectAvgInflow(t, p, p_AD, u, RotInflow, m, errStat, errMsg)                              ! :3404
```
- Outputs are **overwritten** (no accumulation) in all K1 routines: `m%orientationAnnulus(:,:,1:NumBlNds,k)`, `twist/toe/cant(1:NumBlNds,k)` (NSPT, LL), `(1:NNodes)` (Rel2Hub, TTC), `m%AllOuts(BPitch(k))` for `k <= 3`, `m%hub_theta_x_root(k)` for `k <= size(...)`.
- Kinds: `Orientation`, `TranslationDisp`, `orientationAnnulus`, `twist` are R8Ki; `Position`, `toe`, `cant`, `AllOuts`, `hub_theta_x_root`, `SectAvgInflow` are ReKi; `R2D`, `PiBy2` are ReKi run-time variables (NWTC_Num), used only in the shim.
- `SetSectAvgInflow` overwrites `m%SectAvgInflow(:,1:NumBlNds,1:NumBlades)`; with tower influence it adds `TwrInflArray`'s disturbance per node. Its own errors (FlowField not associated, non-uniform weighting) return before any write; a wind error at node (j,k) leaves the nodes before it written.
- Every caller passes all of NSPT's optionals (:3730, :4176). Rel2Hub is called with three optional combinations (:2607, :3683, :3737, :3747, :4180).

C API (`bemt_inputs.hpp`): one call per blade for K1 (the blades' meshes are separate allocations, so no pack is needed), `ofk_bi_sect_points` per blade, `ofk_bi_sect_avg` once for all nodes. Return 0, -3 (strict needs `dgemm_` and the process has none: the shim keeps the Fortran body), -1 (internal error). The kernel fails only before writing anything.

## Classes (declared and measured)
| Output | strict | fast (default gemm = `fma`) | fast, gemm `plain` (not default) |
|---|---|---|---|
| every K1 and K2 output, ErrStat/ErrMsg | **B** vs the pin (OPENMP=OFF): measured 0 differing values, DP and SP | declared **R1** (≤ 1e-14 relative, plus 2π wraps of an angle at the ±π cut); **measured B** on Sapphire Rapids with OpenBLAS 0.3.28 (0 differing values, every seed, DP and SP) | R1: worst 6.0e-15 relative (DP), excluding 2π wraps (9 of 8.1 M values, all at exactly signed-zero DCM entries: twist = π vs −π) |

- Strict calls the process's `dgemm_` for the two `LAPACK_gemm('n','t')` products (decision #16), with the arguments `LAPACK_DGEMM` passes. Intrinsic `matmul` and `dot_product` are reproduced in gfortran's inline order (start from +0, k ascending): the sign of zero entries follows the pin (audit B1).
- Fast replaces only the `dgemm_` call by an inline product: an FMA chain from +0, k ascending (`OFK_BI_GEMM=fma`, default). On this CPU it equals OpenBLAS's kernel bit for bit (the first version, starting from the first product instead of +0, differed in 8 signed zeros: that is how the `+0` start was found). On other CPUs or BLAS builds this is not guaranteed, hence R1; the AMD run is below.
- No FMA contraction anywhere else (both TUs `-ffp-contract=off`); `std::fma` only in the explicit gemm chain.

## Audit list → L0 cases (all pass, DP and SP; `tests/bemt-inputs/l0_bi.f90`)
| # | Trap | L0 case | Status |
|---|---|---|---|
| 6 (placement) | 3×3 `LAPACK_gemm` through OpenBLAS (own order and FMA) | every case; variants `strict` (dgemm_), `fast-blas`, `fast-fma`, `fast-plain` | strict B; fast-fma B on SPR (measured) |
| 21 | `EulerExtract`/`EulerConstruct` re-implemented (NWTC_Num :1743-1993) | every case; `l0_bi_special_angles` (θ ∈ {0, ±π/2, π}), `l0_bi_identity_signed_zero` (cz = 0 exactly, cy = 0: gimbal branch) | pass |
| B1 (new) | intrinsic `matmul`/`dot_product` start from +0: `0 + (−0) = +0` decides `atan2(±0, −1) = ±π` | `l0_bi_identity_signed_zero` (identity and −identity DCMs) | pass; mutations 2, 3, 4 |
| B2 (new) | mixed kinds: `Position (ReKi) + TranslationDisp (R8Ki)` summed in R8, then rounded to ReKi only where the pin assigns to ReKi (`r_A`, `r_H`); Rel2Hub keeps R8; toe/cant are R8 angles rounded to ReKi; `-theta(3)*R2D` is R8×ReKi | every case, SP tree | pass (SP catches mutations 12, 15, 24) |
| B3 (new) | non-orthonormal DCMs (meshes are not re-orthonormalised) | `l0_bi_not_orthonormal` (±1e-6 perturbation) | pass |
| B4 (new) | `EqualRealNos` at its boundary (`cy` in EulerExtract, `|rHA_perp|` in the sector frame) | `l0_bi_eqr_boundary` (t = Tol × {0.5, 1, 1.5, 2, …}) | pass (added after mutations 0, 1, 17 were missed) |
| B5 (new) | node at the hub: Rel2Hub `0/0` (NaN, same bits), sector degenerate frame (:3476) | `l0_bi_node_at_hub` | pass |
| B6 (new) | blade-count guards `k <= size(BPitch)` (3) and `k <= size(hub_theta_x_root)` | `l0_bi_4blades_guards` (4 blades, size 2), `l0_bi_no_blades`, `l0_bi_no_nodes`, `l0_bi_1blade_1node` | pass |
| 5 | `sum(SectVel(i,:)*SectWgt)`: gfortran's inline order | every SectAvg case; `l0_bi_sect_nper11` | pass; mutation 18 |
| 10 | `SectAvg` × `MHK` (0/1/2) × `CompSeaSt` (IfW with `PosOffset` / WaveField) × `TwrPotent`/`TwrShadow` | `l0_bi_sect_mhk_ifw`, `_mhk_seastate`, random cases (all combinations) | pass |
| 22 | per-call allocation of `SectPos/SectVel/SectWgt` | P6: batch buffers per instance, grow-only | pass (`l0_bi_handles`) |
| 12 | optionals and `present()`: NSPT all/none, Rel2Hub 4 combinations | every case | pass |
| B7 (new) | batching needs a **pointwise** wind call: IfW `Point_FieldType` returns velocities by index `IStart + i - 1` (IfW_FlowField.f90:311-315), not by position | `l0_bi_sect_external_field` (stand-in returns values by index): the shim keeps the per-node body | pass; mutation 25 |
| B8 (new) | partial outputs and accumulated messages on wind / tower status: the pin calls `SetErrStat` once per node | `l0_bi_sect_ifw_fails`, `_ifw_warns`, `_wave_fails`, `_twr_fails`, `_weighting2`, `_no_flowfield`, `_nper1` (dpsi = x/0) | pass: any non-`ErrID_None` status re-runs the pin's per-node body from scratch (nothing written before) |
| 17 | `InflowInterp` at `utimes(1)` for both BEMT levels | not in this phase (K4/`SetInputs`, Resume) | – |
| 4 | disk-average sums sequential | not in this phase (K3, Resume) | – |

Random cases (`OFK_L0_SEED`, `OFK_L0_CASES`): 1–4 blades, 1–60 nodes, DCMs random / small-angle / perturbed / special, hub yaw-only 10%, `nPer` 2–9, ψ ranges, MHK 0/1/2, SeaState 30%, tower 50% (potent/shadow combinations), hub_theta_x_root sizes 0–4. **Ref vs ref first: `OFK_BI=fortran` (the shim falls back to the oracle): 0 differing values in every variant** (seed 3; the only failure is the P6 counter, which has no handle in that mode, as expected).

## Gates of this phase
| Gate | Result | Evidence |
|---|---|---|
| L0 claim 1, DP (strict = pin bitwise, every output incl. ErrStat/ErrMsg) | **PASS**: 0 differing values; seeds 1, 3, 7, 11 (≈ 520 cases each, 3.8–4.2 M values per variant) | `u10-bi-omp` ctest (`l0_bi`, `_fma`, `_seed7`, `_seed11`); job 2719252 (med, seed 11) |
| L0 claim 1, SP | **PASS**: 0 differing values, seeds 1, 7 | `u10-bi-omp-sp` ctest (pin `openfast-pin-sp` NWTC library) |
| fast vs strict (claim 3) | **PASS** (declared R1): measured 0 differing values (fast-fma, SPR); fast-plain 6.0e-15 worst | as above; AMD: below |
| R7 at L0 | **PASS**: strict outputs identical across two processes and OMP_NUM_THREADS 1 vs 8 (md5) | ctest `l0_bi_r7` (`r7.sh`) |
| A3 | **PASS**: new C symbols `ofk_bi_*` only; `dgemm_` is a weak undefined reference | `nm` on `u10-bi-omp/ofk_kernels/libofk_kernels.a` |
| A6 at L0 | **PASS**: two instances interleaved 6×, different node counts | `l0_bi_handles` |
| A7 at L0 | **PASS by construction**: no cached parameter tables (all inputs packed by value per call); the only per-instance state is scratch, rewritten every call | `l0_bi_handles` (smaller then larger request on one key) |
| P6 at L0 | **PASS**: one allocation per instance (first call), none after; random cases reuse one key with growing sizes | `l0_bi_handles` (`ofk_bi_stats`); mutation 23 |
| A8 | **PASS**: `-omp` and `-cuda-a100` builds, 0 warnings | `u10-bi-omp.build.log`, `u10-bi-cuda-a100.build.log` |
| Mutations | 30: 24 caught in DP (21 in run 1, +3 after adding B4), 26 in SP; 4 equivalent (#6, #8, #29; #12/15/24 DP-only equivalents caught in SP); **#2 open** (caught once, no fixed case) | `u10-jobs/mutate.*.log`, "Mutation results" |
| P1 (timing vs the pin) | **PASS** at r-test sizes, 1 thread: strict 1.5–2.0×, fast 1.5–2.6× faster | job 2719252 |
| P4 (small calls serial) | **PASS by design**: every call is serial on the host (no parallel path); not measured whether a `parallel_for` would pay at 300 nodes (Q3) | – |

## Timing (P1): `med`, Xeon 8480+, job 2719252; µs per call, best of 5, 1 thread, one rotor of 3 blades × nN nodes
"pin" = the extracted pin routines (OPENMP=OFF build, the oracle). Port times include the shim.

| routine | nN | pin | strict | fast-blas | fast-fma (default) | fast-plain |
|---|---|---|---|---|---|---|
| NSPT + StorePitchAndAzimuth | 19 | 19.9 | 11.8 (1.7×) | 12.1 | **7.7 (2.6×)** | 7.6 |
| | 49 | 49.3 | 28.7 | 29.1 | 18.7 | 18.7 |
| | 100 | 99.8 | 57.6 | 58.4 | 38.4 | 38.4 |
| | 300 | 297.3 | 167.3 (1.8×) | 170.9 | **116.0 (2.6×)** | 116.5 |
| Polar: Rel2Hub + TwistToeCant, 3 blades | 19 | 8.3 | 5.3 (1.6×) | 5.3 | 5.3 | 5.3 |
| | 300 | 148.4 | 97.8 (1.5×) | 97.7 | 97.0 | 97.0 |
| SetSectAvgInflow (nPer 5, tower on; **stand-in wind and tower**) | 19 | 21.2 | 10.8 (2.0×) | 10.7 | 10.7 | 10.7 |
| | 300 | 333.6 | 167.4 (2.0×) | 167.7 | 167.9 | 168.2 |

- Strict is faster although it still calls `dgemm_` per node: the pin pays `LAPACK_DGEMM`'s size checks and the array temporaries of `EulerExtract(·)`/`matmul(·)` on top. Fast removes the `dgemm_` call (≈ 0.05 µs per node).
- The SectAvg row measures only the shim's own work and the call-count reduction on cheap stand-ins (pin: N_b wind calls + N_b tower calls; port: 1 + 1). **The saving on the real IfW (8.3% of wall on AWT) is not measured**: it depends on IfW's per-call cost (Uniform: one time interpolation per call), which only the shim phase's system run can show.
- With 1.5–5.6% of wall in orientations, a 2.6× faster K1 saves about 0.9–3.4% of wall (*estimate*: measured share × measured kernel speed-up, not a system measurement).

## Shim design (next phase; text only, nothing in `AeroDyn.f90` is changed in this phase)
The L0 port side `tests/bemt-inputs/bi_shim_l0.f90` holds the exact bodies; in the overlay the fallback is the routine's own pin body instead of a call to `*_ref`.

1. **Module specification part** (next to S2's block): `use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long, c_ptr, c_f_pointer` and `#include "bemt-inputs/ofk_bemt_inputs.inc"` inside `#ifdef OPENFAST_KOKKOS`, then one `#define OFK_BI_<NAME> ofk_bi_<name>_r8|_r4` per entry point under `OPENFAST_DOUBLE_PRECISION` (gfortran's `-cpp` is traditional: no `##` pasting).
2. **K1 routines** (`StorePitchAndAzimuth`, NSPT, LL, Rel2Hub, TTC): at the top of each body
   ```fortran
   #ifdef OPENFAST_KOKKOS
      if (ofk_bi_enabled() /= 0 [.and. present(twist) .and. present(toe) .and. present(cant)]) then
         ErrStat = ErrID_None; ErrMsg = ""                      ! (routines with a status)
         do k = 1, p%NumBlades
            if (OFK_BI_NSPT(int(p%NumBlNds,c_int), u%HubMotion%Orientation(:,:,1), u%BladeRootMotion(k)%Orientation(:,:,1), &
                            u%BladeMotion(k)%Orientation, m%orientationAnnulus(:,:,:,k), twist(:,k), toe(:,k), cant(:,k)) /= 0) exit
         end do
         if (k > p%NumBlades) return
      end if
   #endif
      <pin body, unchanged>
   ```
   Rel2Hub passes its three optionals straight through (absent → NULL). `StorePitchAndAzimuth` gets `theta` per blade from `ofk_bi_pitch_azimuth` and keeps the two stores (`-theta(3)*R2D`, `theta(1)`) and their guards in Fortran. A kernel failure (only -3, before any write) falls through to the pin body, which overwrites every output.
3. **`SetSectAvgInflow`**: the batched body of `bi_shim_l0.f90`, taken only if `ofk_bi_enabled()`, `associated(p_AD%FlowField)`, `SA_Weighting == SA_Wgt_Uniform`, `nPer > 0`, `NumBlades*NumBlNds > 0`, and the field type is **pointwise: `Uniform_FieldType`, `Grid3D_FieldType` or `Grid4D_FieldType`** (whitelist; `Point_FieldType` indexes by `IStart`, `User_FieldType` is unknown). Buffers from `ofk_bi_sect_buffers_*` keyed by `m` (per rotor instance, P6), mapped with `c_f_pointer`. One `IfW_FlowField_GetVelAcc` call on all `N_b·nPer` points (with `PosOffset`), `ofk_bi_sect_avg`, one `TwrInflArray` call on all `r_A` (S2's kernel), then one store into `m%SectAvgInflow`. **Any** status other than `ErrID_None` from the wind or tower call re-runs the pin's per-node body from scratch (nothing has been written), which reproduces the pin's partial outputs and its per-node message accumulation exactly.
   - **WaveField (MHK + `CompSeaSt`)**: batching was tested on a pointwise stand-in only. `WaveField_GetWaveVelAcc_AD` carries `m%WaveField_m` from point to point; whether its outputs and final state are the same for one call over all points as for N_b calls is **not verified**. Recommendation: keep the per-node body for this branch in the overlay until checked (Q2).
   - `ofk_bi_free(m)` belongs in `AD_End` (per rotor) — or accept the leak of a few kB per instance (Q4).
4. Nothing else in `SetInputs`/`SetInputsForBEMT`/`SetInputsForFVW` changes in that phase: they call the shimmed routines.

## Open questions
- **Q1** Fast mode's gemm = OpenBLAS bit for bit is measured on Sapphire Rapids (login, `med`) only. Accept "declared R1, measured B on SPR" as the record, or ask for the AMD (GPU-node) measurement as a gate? (The AMD run did not run this session: "CUDA build / AMD host".)
- **Q2** WaveField batching in `SetSectAvgInflow`: keep per-node in the overlay (recommended) or verify `WaveField_GetWaveVelAcc_AD` pointwise first?
- **Q3** A `parallel_for` over nodes for K1 at N_b ≈ 300 (116 µs serial) was not tried; P4 rule says small calls stay serial. Worth measuring once the shim is in (OLAF cases call NSPT size(u)+1 times per step)?
- **Q4** `ofk_bi_free`: call it from `AD_End` (one more overlay line) or leave the per-instance buffers to process exit?
- **Q5** The NWTC `EulerExtract`/`EulerConstruct` re-implementation is class B on host here; S5/S6 will need the same helpers. Move them to `src/modules/kokkos/src/common/` when a second unit uses them?

## Mutation results
30 mutations on the final kernel and shim (`mutate.py`; DP run 1 `u10-jobs/mutate.dp.log`, SP `mutate.sp.log`, DP re-runs after adding cases `mutate.dp.run2.log`, `run3.log`). **Every mutation that can change a tested output is caught on at least one tree, except #2 (below).**

| # | Mutation | DP | SP | Note |
|---|---|---|---|---|
| 0 | EqualRealNos tol ×2 | missed run 1, **caught** run 2 | caught | after `l0_bi_eqr_boundary` (B4) |
| 1 | EqualRealNos `<=` → `<` | missed run 1, **caught** run 2 | caught | same |
| 2 | intrinsic matmul from the first product (sign of 0) | caught run 1; **missed** runs 2–3 | missed | caught in run 1 by a random/special-angle case; after the fixed-case list changed (RNG stream shifted) no case shows it. `l0_bi_negzero_identity` was added for it and does not: the −0 is absorbed by the next BLAS product. **Open, fixed case not found** (two tries) |
| 3 | matmul·transpose from the first product | caught | caught | |
| 4 | fma gemm from −0 | caught | caught | fast-fma gated bitwise (`OFK_L0_FMA_BITWISE=1`) |
| 5 | EulerExtract cz branch expression | caught | caught | |
| 6 | EulerExtract `sign(cy, −m21/sz)` dropped | missed | missed | **equivalent**: the branch needs cz ≈ 0, where `sign(sz) = sign(−m21)` by `atan2`, so the ratio is never negative |
| 7 | EulerExtract gimbal branch | caught | caught | |
| 8 | EulerConstruct re-associated | missed | missed | **equivalent for this unit**: the port only constructs with θ3 = 0 (and θ1 = 0), where the re-associated term is exact |
| 9–11 | NSPT: pitch kept, cant ← θ1, product order | caught | caught | |
| 12 | Rel2Hub hub position rounded to ReKi | missed (equivalent in DP) | **caught** | B2 |
| 13, 14 | Rel2Hub cross order, reciprocal | caught | caught | |
| 15 | sector `r_A` rounded per term | missed (equivalent in DP) | **caught** | B2 |
| 16 | sector point re-associated | caught | caught | |
| 17 | sector degenerate test `n == 0` | missed run 1, **caught** run 2 | caught | B4 |
| 18 | sector weight after the sum | caught | caught | |
| 19–21 | LL without transpose, TTC toe/cant swapped, pitch product order | caught | caught | |
| 22 | strict without BLAS (inline product) | caught | caught | |
| 23 | batch buffers never grow | caught | caught | P6 / overflow |
| 24 | shim: pitch rounded to ReKi before `R2D` | missed (equivalent in DP) | **caught** | B2 |
| 25 | shim: batches the index-based (External/Point) field | caught | caught | B7 |
| 26 | shim: ignores wind warnings | caught | caught | B8 |
| 27 | shim: dpsi divisor | caught | caught | |
| 28 | shim: tower only with TwrPotent | caught | caught | |
| 29 | shim: NSPT kernel path with only `present(twist)` | missed | missed | **equivalent**: the kernel accepts NULL toe/cant, so the only legal extra combination (twist present, toe/cant absent) is still exact |

## CUDA build / AMD host
- **A8 PASS**: the test tree builds against Kokkos 5.3.0 `-omp` and `-cuda-a100` (`u10-bi-cuda-a100`, nvcc via `kokkos_compilation(GLOBAL)`); 0 compiler warnings (only Kokkos's CMake note on CXX extensions). The bemt TUs get `-ffp-contract=off;--fmad=false` (strict) and `-ffp-contract=off;-march=x86-64-v3;--fmad=false` (fast) (`flags.make`). There is no device code in this unit (decision #16).
- **AMD-host L0 run: not done.** `interactive_gpu` allows one job per user (QOS `MaxSubmitJobPerUser`) and the slot was held by another lane's job (2718964, 2 h limit) for the whole session; the submission loop was stopped. To run it: `cp opt/build/u10-bi-cuda-a100/l0_bi opt/build/u10-jobs/bin/l0_bi.cuda-a100; sbatch -J ofk-bemt-inputs-cuda tests/bemt-inputs/gpu_mig.sbatch $PWD/opt/build/u10-jobs/bin/l0_bi.cuda-a100` (binary already in place). It answers Q1: strict must stay B on any CPU (same BLAS call); whether fast-fma equals the portable OpenBLAS (Haswell kernel) on Zen3 is unknown.

## Resume
Budget: this phase used about 110 requests. What is done is complete for K1 and K2 at L0; left for the next phases:
1. **K3 `DiskAvgValues`** (:3867-3945): two sequential sums over (k outer, j inner) in ReKi (audit #4: keep the order in both modes), divisions by `real(NumBlades*NumBlNds, ReKi)`, `dot_product`/`cross_product`/`TwoNorm`/`EqualRealNos`, `-1.0*dot_product` (default-kind literal: pass from Fortran or check `-fdefault-real-8`), `atan2` per blade; optional y/z/Azimuth outputs. Small: worth porting only as part of K4.
2. **K4 `SetInputsForBEMT`** (:3548-3865): extend `extract_oracle.py` to :3548-4141 (it calls K1/K3 by name, so the oracle stays self-consistent), add a reduced `BEMT_InputType` (`V0, x_hat_disk, Un_disk, omega, chi0, psi_s, psiSkewOffset, rLocal, drdz, theta, toeAngle, cantAngle, Vx, Vy, Vz, xVelCorr, omega_z, UserProp, TSR`; kinds from BEMT_Types.f90) and `m%Yaw/tilt`, `u%UserProp`. Traps seen while reading: `tmpD(3) = 0.0` (default-kind literal), `sign(yaw, tmp_skewVec(3))` with −0, `PiBy2` (ReKi) added to an R8 θ, `windCrossDiskMag <= 0.01_ReKi`, `WrScr + STOP` for an unknown `AeroProjMod`, `drdz(1,k) = drdz(2,k)` (reads garbage-free only if `NumBlNds >= 2`), the TSR `max` loop over `min(NumBlades, MaxBl)`, and audit #17 (`InflowInterp` at `utimes(1)`, in `SetInputs`' caller).
3. **Shim phase for K1/K2** (design above): overlay edits in `AeroDyn.f90` (S4's lines :3404-3542, :3947-4141; coordinate with 4b/S1 owners per placement §11), then the system gates (R1/R6 r-tests incl. `AWT_YFix_WSt` for SectAvg, 5MW for NSPT, an APM 2 case, OLAF for LL/NSPT via `SetInputsForFVW`), P2 on `med`, and the measured SectAvg saving on real IfW.
4. CUDA: A8 build done; the AMD-host L0 run is still to do (command below, binary in place).
5. Open mutation #2 (above).

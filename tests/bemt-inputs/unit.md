# bemt-inputs (aerodyn-step sub-unit S4)

Status: **K3/K4 phase (2026-12-12, brief `notes/agent-briefs/2026-12-12-u5-s4-bemt-inputs-k3k4.md`): `DiskAvgValues` (K3) and `SetInputsForBEMT` (K4) ported, L0 closed (DP and SP, Intel; AMD: see "K3/K4 phase"), shimmed in the overlay (`OFK_BI` blocks), system gates in "K3/K4 phase".** Shim phase (2026-12-11, brief `notes/agent-briefs/2026-12-11-u5-s4-bemt-inputs-shim.md`): K1 and K2 wired into the overlay; see "Shim phase". Kernel phase: Brief: `notes/agent-briefs/2026-12-11-u5-s4-bemt-inputs-kernel.md`. Analysis: `notes/aerodyn-step-placement.md` §2, §6–§10 (row S4, F-A5). Decision #16 (host space, flat pack, BLAS in strict).

## What it is
The code that turns AeroDyn's meshes and disturbed inflow into the BEMT / FVW / AA inputs, called 3 times per step per rotor through `SetInputs` (§3 of the placement note). Pin `AeroDyn.f90` (12fa3fc): `SetInputs` :3323-3354, `SetSectAvgInflow` :3404-3542, `SetInputsForBEMT` :3548-3865, `DiskAvgValues` :3867-3945, `StorePitchAndAzimuth` :3947-3978, `TwistToeCant_FromLocalPolar` :3982-3998, `Calculate_MeshOrientation_{Rel2Hub :4001-4049, NoSweepPitchTwist :4052-4106, LiftingLine :4108-4141}`, `SetInputsForFVW` :4144-4247, `SetInputsForAA` :4250-4282.

Measured share of wall (placement note §2.2, pin, 1 thread): orientations (`EulerExtract` + 3×3 `LAPACK_dgemm` per node, plus `StorePitchAndAzimuth`) 1.5–5.6%; IfW inside `SetSectAvgInflow` 8.3% on `AWT_YFix_WSt` (+2.6% for the per-node `TwrInflArray` OpenMP regions, S2).

## Kernel cut (proposed, and what this phase did)
| # | Kernel | Pin routines | Shape | Status |
|---|---|---|---|---|
| K1 | **orientation** `ofk_bi_pitch_azimuth`, `ofk_bi_nspt_*`, `ofk_bi_ll_*`, `ofk_bi_rel2hub_*`, `ofk_bi_ttc_*` | `StorePitchAndAzimuth`, `Calculate_MeshOrientation_{NoSweepPitchTwist,LiftingLine,Rel2Hub}`, `TwistToeCant_FromLocalPolar` | per blade, per node elementwise; one C call per blade | **done**: L0, mutations, timing |
| K2 | **sector averaging** `ofk_bi_sect_points_*`, `ofk_bi_sect_avg_*`, `ofk_bi_sect_buffers_*` | `SetSectAvgInflow` | sector points of all nodes → **one** wind call → weighted sums → **one** `TwrInflArray` call (F-A5) | **done**: L0 (on wind/tower stand-ins), mutations, timing (stand-ins) |
| K3 | disk averages `ofk_bi_disk_avg_*` | `DiskAvgValues` | two serial sums over (k, j), then 3-vector algebra and `atan2` per blade; one call per rotor on registered blades (`ofk_bi_blade_*`) | **done** (K3/K4 phase): L0, mutations, shim (reached from `SetInputsForFVW` and the K4 fallback) |
| K4 | BEMT input assembly `ofk_bi_bemt_*` | `SetInputsForBEMT` (skew angles, `psi_s`, `rLocal`, `drdz`, `theta/toe/cant`, `Vx/Vy/Vz`, `omega_z`, TSR); runs the K3 and K1 bodies | one call per rotor: K3, head (yaw, tilt, chi0, skew azimuth), geometry, per node, TSR | **done** (K3/K4 phase): L0, mutations, shim, system gates |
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
| `tests/bemt-inputs/sys_bi.sh`, `cpu_sys.sbatch`, `fast_vs_strict.py`, `mutate_sys.py`, `mutsys.sbatch`, `perf.sbatch` | shim phase: system A/B harness (11 cases; 15 since K3/K4), system gates job, fast-vs-strict per channel, system mutations, P2/P4. K3/K4 phase: scripts point at the `ov12-*` trees |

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
| every K1 and K2 output, ErrStat/ErrMsg | **B** vs the pin (OPENMP=OFF): measured 0 differing values, DP and SP | declared **R1** (≤ 1e-14 relative, plus 2π wraps of an angle at the ±π cut); **measured B** on Sapphire Rapids with OpenBLAS 0.3.28 (0 differing values, every seed, DP and SP) **and on AMD EPYC 7443 with the portable OpenBLAS (Haswell kernel)** (job 2722164, seeds 1 and 7, 0 differing values); at system level fast = strict bitwise for this unit ("Shim phase") | R1: worst 6.0e-15 relative (DP), excluding 2π wraps (9 of 8.1 M values, all at exactly signed-zero DCM entries: twist = π vs −π) |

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

## Shim design (written in the kernel phase; implemented as below, with the changes listed in "Shim phase")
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

## Shim phase (2026-12-11)
**Orchestrator decisions (recorded as such; they still need the user's confirmation):** shim as designed; `OFK_BI=fortran` runs the pin's bodies in the same binary; host, serial; serial calls take neither Kokkos nor a handle; mutation #2 closed first with a fixed L0 case (DP and SP); **Q1** the AMD-host L0 run is a gate for fast mode; **Q2** the SeaState/WaveField branch of `SetSectAvgInflow` stays on the pin's per-node body; **Q3** no `parallel_for` for K1 unless P2 shows a loss or an opening (none: not measured); **Q4** free a remaining handle from `AD_End`; **Q5** no helpers into `common/`; K3/K4 not in this phase.

**Kernel change first (S2/S3 rule):** the kernel never started Kokkos (all K1/K2 calls are plain serial C++), but `ofk_bi_sect_buffers` took a mutex and an `unordered_map` lookup keyed by the rotor's `m` on every call. Now the batch buffers are a **per-thread scratch** (`thread_local`, grow-only; arithmetic unchanged): no handle, no lock. The `key` argument stays in the C API (unused) so the interface include does not change; `ofk_bi_free` releases the calling thread's scratch, `ofk_bi_stats` counts its allocations. **Q4: no handle remains, so nothing goes into `AD_End`** (thread scratch is released at thread exit). L0 change: `l0_bi_handles` resets the scratch, then expects 1 allocation after call 1 and after call 6 (two instances, 15 and 9 nodes) and 0 after `ofk_bi_free`. New L0 mutations 30–32 (avg aliases rA; node buffers grow only with the point buffers; constant P6 counter): caught DP and SP. `mutate.py` now copies with `shutil.copy` (a stale mutant object survived into a baseline with `copy2`'s old mtimes; skill lesson).

**L0 shim change (said here because it is a test edit):** `SetSectAvgInflow` is split into `SectAvgInflow_batched` (a logical function, inserted **verbatim** into the overlay; returns `.false.` without writing `m%SectAvgInflow` when the batch does not apply or any batched call reports a status) and the L0 wrapper `SetSectAvgInflow_ofk` (batched, else the oracle). The batch now (a) excludes MHK + `CompSeaSt` (Q2; L0 mutation 33 caught) and (b) whitelists `Uniform_FieldType`, `Grid3D_FieldType`, `Grid4D_FieldType` (IfW `GetVelAcc` is pointwise for these three: Grid3D/Grid4D loop points independently, fatal errors return early and send the shim to the per-node body; `Point_FieldType` indexes by `IStart`; `User_FieldType` is unknown). L0 stand-ins got the three IfW constants (`bi_types.f90`).

**Overlay change** (`src/modules/aerodyn/src/AeroDyn.f90`, 144 lines added, 0 removed; `OFK_ADW`, `OFK_WW`, `OFK_TWR`, `OFK_GS` blocks untouched): a second `use, intrinsic :: iso_c_binding, only: c_ptr, c_f_pointer` in its own `#ifdef OPENFAST_KOKKOS` block; `#include "bemt-inputs/ofk_bemt_inputs.inc"` + the `OFK_BI_*` macros after S3's block; at the top of `StorePitchAndAzimuth`, `TwistToeCant_FromLocalPolar`, `Calculate_MeshOrientation_Rel2Hub`, `_NoSweepPitchTwist`, `_LiftingLine` the `if (ofk_bi_enabled() /= 0 ...)` blocks of `bi_shim_l0.f90`, **verbatim** (inserted by script from the file's text); at the top of `SetSectAvgInflow` the 2-line switch `if (SectAvgInflow_batched(...)) return`, and `SectAvgInflow_batched` after the routine (verbatim). No CMake change (`ofk_kernels.cmake` untouched in this phase). Callers (`SetInputs`, `SetInputsForBEMT`, `SetInputsForFVW`, `RotWriteOutputs`, `AD_Init`) are not edited.

Build trees (`opt/build/`): `ov10-omp` (all targets, ctest), `ov10-fomp` (`aerodyn_driver openfast`), `ov10-off` (`aerodynlib`), `ov10-sp` (omp, `DOUBLE_PRECISION=OFF`, `aerodyn_driver`), `ov10-cuda-a100` (`aerodyn_driver openfast`), L0 trees `u10-bi-omp`, `u10-bi-omp-sp`, `u10-bi-cuda-a100`: **safe**. `u10-bi-mutsys`, `u10-bi-mutsys-root`, `u10-bi-mut*`: **unsafe** (mutants). Logs `opt/build/u10-jobs/` (`build-ov10.log`, `ofk-bemt-inputs-*.<job>.log`), outputs `opt/build/u10-<what>-<job>/`.

**System cases** (`sys_bi.sh`; each as `OFK_BI=fortran`, all pin paths `OFK_BI=fortran OFK_GS=fortran OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran`, default; every output file + the `OFK_ADW_DUMP` dump, which holds `BEMT_u` theta/toe/cant after every update): `awt` (AWT_YFix_WSt: NSPT; SectAvg on a Uniform field + TwrShadow, the only SectAvg r-test), `awtsa` (ad_AWT_GSShadow + SectAvg 7 points over [−45°, 30°], TwrPotent 1 + TwrShadow 2), `mhk` (ad_MHK_RM1_Fixed), `mhksa` (+ SectAvg: **the driver sets `CompSeaSt = 1`, so this case checks the Q2 fallback, not the batch**), `mhkpolar` (BEM_Mod 2: Rel2Hub + TwistToeCant), `wturbsa` (5MW_Land_DLL_WTurb + SectAvg 3 points: Grid3D, TwrPotent 1, TMax 5), `kite`, `vawt` (LiftingLine, OLAF), `b1n2` (NSPT through `SetInputsForFVW`), `quad` (5MW_Land_QuadRotor_DLL_WSt_OLAF: polar, OLAF, 4 rotors, TMax 2), `combined` (ad_BAR_CombinedCases). Linearization and the regression set: the R6 ctest runs (all files kept). Every default run printed one `[ofk_bi]` banner, no `OFK_BI=fortran` run did.

### Gates (shim phase)
| Gate | Result | Evidence |
|---|---|---|
| Build | **PASS** ov10-omp/fomp/off/sp/cuda-a100, 0 errors, 0 warnings in bemt-inputs | `u10-jobs/build-ov10.log` |
| Unit L0 (after the scratch change and the shim split) | **PASS** 5/5 ctest DP and SP (`u10-bi-omp`, `u10-bi-omp-sp`), 0 warnings | login node |
| Mutation #2 | **closed**: caught DP and SP by `l0_bi_mut2_halfturn_hub` (only that case fails) | `u10-jobs/mutate.dp.shim.log`, `mutate.sp.shim.log` |
| L0 mutations, full list (36) | DP 28 of 34 caught + 34, 35 caught; SP 31 of 34 + 34, 35; the missed are the known equivalents (6, 8, 29; 12, 15, 24 DP only) | `u10-jobs/mutate.{dp,sp}.shimfull.log`, `mutate.l0-34-35.log` |
| Sibling harnesses | **PASS** tower L0 5/5 (`u8-twr-omp`), gs L0 5/5 (`u9-gs-omp`), both rebuilt with the new `ofk_kernels`; `sys_twr.sh` 14/14; `sys_gs.sh` 7/7; `l0_adw.sh` 19/19; `l0_ww.sh` 11/11 (on ov10-omp) | login node; job 2722287 |
| Class B / A, system (R6 outputs, 561 files per run) | **PASS**: default vs `OFK_BI=fortran` strict and fast, vs all pin paths strict, strict 1 vs 8 threads: **2 differ in every pair**, the two `.ModeShapeVTK.chkp` (known volatile); every other file bitwise | job 2722287 (`u10-sys-2722287/cmp.*.log`) |
| Class B / A, `sys_bi.sh` | **PASS** 11/11 at strict 1 thread, strict 8 threads and fast 1 thread, DP: 0 differing files default vs `OFK_BI=fortran` and vs all pin paths, dumps included | job 2722287 |
| R7 | **PASS**: R6 strict 1 vs 8 threads (above); `sys_bi.sh` default strict 1 vs 8 threads: 0 differing files in all 11 cases; perf jobs run 1 = run 2 for every case and config | jobs 2722287, 2722450, 2722625 |
| Fast vs strict (gate 3) | **class B for this unit, measured**: default fast = `OFK_BI=fortran` fast on all 561 R6 files (only the 2 `.chkp` differ), and `sys_bi.sh` fast = strict in all `.out/.outb` of 10 of 11 cases. The fast/strict differences that exist come from other units' fast modes (OLAF): they are present with `OFK_BI=fortran` too (pin-strict vs pin-fast: 13 files). Worst per channel (max-norm relative), default fast vs strict: `HelicalWake_OLAF` `RtAeroMzh` 1.055e-2, `5MW_Land_QuadRotor_DLL_WSt_OLAF` `M1N2RDZe` 4.7e-4, `EllipticalWing_OLAF` 3.3e-15; the pin's `pass_fail` (RTOL 2, ATOL 1.9) passes on every file; 71 of 77 files identical; `py_ad_driver_addedmass.out` not readable by `fast_io` | job 2722287 (`fvs.r6.log`; `fvs.r6.rerun.log` with the fixed script) |
| AMD-host L0 (Q1 gate) | **PASS**: strict 0 and fast-fma 0 differing values on EPYC 7443 + portable OpenBLAS, seeds 1 and 7 (500 random + fixed cases) | job 2722164 |
| A1 | **PASS**: ' T ' `_MOD_` of `libaerodynlib.a`: ov-pin 787 = ov10-off 787 (same set); ov10-omp 790 = ov9-omp's set; `SectAvgInflow_batched` private | `u10-jobs/a1.*.txt` |
| A2 | **PASS**: `AeroDyn.f90` preprocesses to the pin without `OPENFAST_KOKKOS` (853 lines under `#ifdef`) | `tests/circulation-solve/a2.sh` |
| A5 | **PASS**: 76 `.mod` identical, flags identical; `AeroDyn.f90.o` differs in 3 lines, source-line immediates of runtime I/O calls (same class as S1–S3); FVW objects as before (4b) | `u10-jobs/a5.log` |
| A6 | **PASS**: `quad` (4 rotors) and the R6 multi-rotor cases bitwise; no per-instance state exists (thread scratch) | job 2722287 |
| SP build | **PASS**: `ov10-sp`, 8 driver cases (awtsa, mhk, mhksa, mhkpolar, kite, vawt, b1n2, combined): 0 differing files, all three paths | job 2722449 |
| R6 | **PASS**: 63 tests, 61/63 in all six runs (default/fortran × strict/fast, all pin paths strict, default strict 8 threads), same pass/fail set; the 2 failures are the pin's own (`5MW_Land_BD_Linear`, `MHK_RM1_Floating_MR_Linear`) | job 2722287 |
| Shim mutations (system) | **8 of 10 caught**; 7 and 9 are unobservable in these cases and caught at L0 (below) | job 2722288 |
| P2/P4 | **PASS** (no case slower outside the noise; table below). P4 ctest sums default vs fortran 1583.0 vs 1591.4 s strict, 1515.4 vs 1520.3 s fast; the >1.10× tests appear in the strict `-j 8` pair only (`py_ad_*`, `Ideal_Beam_*_Linear`, `WP_Stationary_Linear`, `ad_Sphere_OLAF`: concurrency noise, three without the shimmed routines in their hot path) | jobs 2722287, 2722450, 2722625 |

### System mutations (`mutate_sys.py`, copy `u10-bi-mutsys-root`, tree `u10-bi-mutsys`)
| # | Mutation | Result |
|---|---|---|
| 0 | write-back target: NSPT writes every blade into `orientationAnnulus(:,:,:,1)` | caught (combined) |
| 1 | node index order: `SetSectAvgInflow` stores the nodes reversed | caught (awtsa) |
| 2 | which routine: the LiftingLine shim calls the NSPT kernel | caught (kite) |
| 3 | sector weight 1/(nPer−1) | caught (awtsa) |
| 4 | sector count: nPer−1 points averaged | caught (awtsa) |
| 5 | accumulate vs overwrite: `SectAvgInflow` added to | caught (awtsa) |
| 6 | sector tower influence skipped in the batch | caught (awtsa) |
| 7 | Rel2Hub: the two position outputs swapped | missed on `mhkpolar` (no precone: the blade nodes lie in the rotor plane, so the two vectors agree to the last bits that reach an output); **L0 only** (L0 mutation 34 caught, DP and SP) |
| 8 | TwistToeCant: toe and cant swapped | caught (mhkpolar) |
| 9 | StorePitchAndAzimuth: pitch from θ1 | missed: **unobservable** (no r-test lists AeroDyn's `BPitch` channels; `hub_theta_x_root` goes to FAST.Farm only); L0 mutation 35 caught, DP and SP |
`mhksa` caught nothing: it takes the Q2 per-node path (driver `CompSeaSt = 1`).

### Timing (P2/P4): interleaved, 5 repetitions, `OFK_MODE=fast`, wall s, median [min–max]; "n.d." = ranges overlap
| Case | med `omp` 1 thr: fortran → default | med `fomp` 8 thr: fortran → default | cuda-a100 host, 2 thr (= physical cores): fortran → default |
|---|---|---|---|
| `AWT_YFix_WSt` (SectAvg r-test) | 7.028 [7.005–7.036] → 6.750 [6.740–6.756] **−4.0% sep.** | 7.052 [7.048–7.070] → 6.784 [6.749–6.797] **−3.8% sep.** | 7.083 [7.025–7.123] → 6.705 [6.656–6.851] **−5.3% sep.** |
| `ad_AWT_SectAvg` (constructed, = `awtsa`) | 1.641 [1.633–1.647] → 1.498 [1.491–1.525] **−8.7% sep.** | 1.650 [1.647–1.663] → 1.512 [1.505–1.527] **−8.4% sep.** | 1.744 [1.724–1.760] → 1.565 [1.532–1.602] **−10.3% sep.** |
| `5MW_Land_DLL_WTurb` | 18.478 [18.370–18.584] → 18.169 [18.026–18.355] **−1.7% sep.** | 18.619 [18.583–18.916] → 18.203 [18.080–18.470] **−2.2% sep.** | 17.959 [17.817–18.045] → 17.469 [17.329–17.558] **−2.7% sep.** |
| `ad_MHK_RM1_Fixed` | 4.960 [4.931–5.347] → 4.961 [4.941–5.310] +0.0% n.d. | 5.018 [5.000–5.363] → 5.004 [4.991–5.356] −0.3% n.d. | 4.564 [4.502–4.621] → 4.521 [4.496–4.557] −0.9% n.d. |
| `5MW_Land_QuadRotor_DLL_WSt_OLAF` | 78.19 [78.14–88.52] → 78.52 [77.98–87.22] +0.4% n.d. | 42.32 [39.45–43.77] → 42.50 [40.63–45.09] +0.4% n.d. | 28.52 [28.27–29.77] → 28.56 [28.12–28.85] +0.1% n.d. |

Jobs 2722450 (med, `Cpus_allowed_list 70-73,76,78-80` = 8 physical cores, node load ≈ 65) and 2722625 (interactive_gpu, AMD EPYC 7443, 2 physical cores, load ≈ 14). Every default run bitwise = its fortran run; run 1 = run 2; rc 0. The measured saving on the real IfW (the kernel phase's open point): the SectAvg cases gain 4–10% of wall, the NSPT-only 5MW 1.7–2.7%. The three medians that are higher (+0.4%, +0.4%, +0.1%) are inside overlapping ranges: **not distinguishable**. Q3: no case shows a loss; a `parallel_for` for K1 was not measured (default serial, as decided).

## K3/K4 phase (2026-12-12)
**Orchestrator decisions (recorded as such; they still need the user's confirmation):** host, serial, no Kokkos start, no handle; strict = the pin's order, class B, DP and SP, Intel and AMD; fast = the same arithmetic (no gain measured that would justify a class: K4 reaches the gemm only through the NSPT body, so fast differs from strict exactly as K1 does); K4 calls the K1 bodies and K3, the per-node part one kernel per rotor call; errors and screen output keep the pin's sequencing in the Fortran shim (the `WrScr` + `STOP` branch stays Fortran); `OFK_BI=fortran` covers the new blocks (no finer switch was needed); wire K4 even if L0 shows no gain, unless the system timing gets worse; add the MHK sector-average case without SeaState (Q6).

**Kernel** (`bemt_inputs_body.hpp`, `bemt_inputs.cpp`, C API in `bemt_inputs.hpp`, interfaces in `ofk_bemt_inputs.inc`):
- `ofk_bi_blade_*(k, nB, …)` registers blade k's arrays (pointers only; thread scratch, grow-only, P6; `k = 0` clears the table, so no stale pointer of an earlier rotor reaches a kernel). The blades' meshes are separate allocations, so one call per rotor needs this (no copy, no `c_loc` on non-TARGET dummies).
- `ofk_bi_disk_avg_*` = `DiskAvgValues` :3867-3945 (K3); `ofk_bi_bemt_*` = `SetInputsForBEMT` :3548-3865 without `StorePitchAndAzimuth` and the `UserProp` copy (K4: runs the K3 body, then yaw/tilt/omega/chi0, `psi_s`/`psiSkewOffset`, the K1 bodies `nspt`/`ll` or `rel2hub`+`ttc`, `rLocal`, `drdz`, angles, `Vx/Vy/Vz`, `omega_z`, TSR). Both fail (-1/-3) only before any write.
- Kinds as gfortran evaluates the pin (both reproduced, both caught by SP mutations): `dot_product(ReKi, R8Ki)` and `Cross_ProductR4R8` promote each ReKi operand and sum in double, then round to ReKi (`V_dot_x`, `Un_disk`, `omega`, `Vx/Vy/Vz`, `omega_z`, `SkewVec`, `tmp`); ReKi × ReKi stays ReKi (`TwoNormR4`, `Cross_ProductR4`); `denom` of `drdz` is ReKi; `windCrossDiskMag <= 0.01_ReKi` compares with `real(0.01_ReKi, R8Ki)`; `theta(1) + PiBy2` sums in double (PiBy2 passed from Fortran, it is a run-time ReKi variable); `-1.0*dot_product(...)` (default-kind literal: exact, GCC folds it to a negation in both compilers); `tmpD(3) = 0.0` is +0; `SIGN(a, b)` = `copysign` (−0 → −|a|); `atan2` of ReKi operands (`atan2f` in SP).
- Disk sums sequential, k outer, j inner, in both modes (audit #4); `MaxBl = 3` in the TSR loop.
- **Library calls (brief, M1 check):** `nm`/`objdump` of the oracle object: `SetInputsForBEMT_ref` and `DiskAvgValues_ref` call no libgfortran routine (`dot_product` inline; `TwoNorm`, `Cross_Product`, `EulerExtract` from the pin's NWTC library, plain loops); the `_gfortran_matmul_r8` references are K1's (NSPT, LL, TTC): gfortran's run-time fallback for sizes above the inline limit, never taken for 3×3. So no CPU-dependent summation enters K3/K4; the AMD-host L0 checks it.
- **Not reproduced, declared:** gfortran's `MIN`/`MAX` with a NaN operand (`MIN_EXPR`/`MAX_EXPR`: unspecified, the result depends on the operand order the back end picks). Only NaN inputs reach it; with `nN = 0` the pin divides 0/0, so the shim keeps the pin's body for `nN < 1`.

**Shim** (`bi_shim_l0.f90` between `OFK-BI-K34-BEGIN/END`, inserted verbatim into the overlay after `DiskAvgValues`; 152 lines added to `AeroDyn.f90`, 0 removed; `OFK_ADW`, `OFK_WW`, `OFK_TWR`, `OFK_GS`, `OFK_MHK`, `OFK_RO` blocks untouched):
- `BEMTInputs_ok`: every array the kernels index is allocated with the shape `AD_Init` leaves (audit A-alloc), else the pin's body.
- `DiskAvgValues_kernel` at the top of `DiskAvgValues` (reached from `SetInputsForFVW` :4170 and from the pin's `SetInputsForBEMT` when K4 falls back): optionals all present or all absent; `nB, nN >= 1` (with no blades the pin returns before setting the `intent(out)` `x_hat_disk`).
- `SetInputsForBEMT_kernel` at the top of `SetInputsForBEMT`: `AeroProjMod` in 1..3 (else the pin's `WrScr` + `STOP`), polar needs `nN >= 2` (the pin reads `drdz(2,k)`), `m%BEMT_u(indx)` arrays allocated with their init shapes (`psi_s = Azimuth` reallocates in the pin: a different size takes the pin's body); then `StorePitchAndAzimuth` (the K1 shim; any status: the pin's body from scratch, same messages), blade registration, one `OFK_BI_BEMT` call (with `m%SectAvgInflow` or `m%DisturbedInflow` as the pin chooses), then the pin's `m%BEMT_u(indx)%UserProp = u%UserProp` (Fortran assignment, its allocation semantics). `ErrStat`/`ErrMsg` = None/"" as the pin ends in this path (NSPT's `ErrStat=ErrStat` overwrite included).
- Audit #17 (`InflowInterp` at `utimes(1)` for both BEMT levels): reproduced by construction, the caller (`AD_UpdateStates` :1983-2000) is not edited; at L0 every case runs `indx` 1 and 2 and compares both levels of `m%BEMT_u`.

### K3/K4 audit list → L0 cases (`l0_bi.f90`; every case, every variant, also runs K3 (optionals present and absent) and K4 (AeroProjMod 1, 2, 3; BEM_Mod 2D or not; SectAvg on/off; indx 1/2), comparing every field of `m` it can write and both `m%BEMT_u` levels, allocatables by status and shape first)
| Trap | Case | Status |
|---|---|---|
| #4 disk sums order | every case (random per-node inflows) | pass; mutation 36 |
| `SIGN(yaw, −0)`, `SIGN(tilt, −0)` = −π, chi0 = −0 | `l0_bi_k4_negzero_yaw`, `_negzero_tilt` | pass; mutations 45, 46, 48 |
| `windCrossDiskMag <= 0.01_ReKi` | `l0_bi_k4_crossdisk_threshold_1..7` (both sides), `_crossdisk_exact` (mag = the threshold exactly, DP and SP), `_crossdisk_gap` (SP: mag between `real(0.01_ReKi,R8Ki)` and 0.01d0) | pass; mutations 52 (SP), 53 |
| `PiBy2` (ReKi) + R8 angle | every polar case | pass; mutation 54 (SP) |
| acos clamps active (ratio = 1 + ulp) | `l0_bi_k4_clamp_1..3` (DP yaw/tilt, DP chi0, SP yaw; inputs from a float/double emulation) | pass; mutation 47 |
| zero wind (V_diskAvg = 0 exactly; TSR = 0, tmp_sz = 0 branches) | `l0_bi_k4_zero_wind` | pass |
| Azimuth = 0 branch and the one-zero cases | `l0_bi_k4_azimuth_zero` | pass; mutations 41, 42 |
| EqualRealNos on V_dot_x | `l0_bi_k4_eqr_vdotx_1..5` | pass; mutation 62 |
| Skew_Mod orthogonal (inflow ∥ disk normal) | `l0_bi_k4_skew_orth` | pass |
| optional outputs of `DiskAvgValues` | every case (present, absent) | pass; mutation 43 |
| 1/2/3/4 blades (TSR `min(nB, MaxBl)`) | `l0_bi_1blade_1node`, `_k4_size_2x32`, `_random3x19`, `_4blades_guards` | pass; mutation 61 |
| allocation state (A-alloc) | `l0_bi_k4_alloc_unalloc_badsize` (`psi_s`, `UserProp` unallocated and of other sizes) | pass; mutations 70, 71 |
| polar `nN = 2`, 1; coincident nodes (`drdz = 0`), root at hub (NaN DCM) | `l0_bi_k4_2nodes`, `_coincident_nodes`, every 1-node case (pin body) | pass |
| `AeroProjMod` not 1..3 (`WrScr` + `STOP`) | ctest `l0_bi_apm_invalid` (port path prints the pin's message and stops) | pass |
| MHK | no MHK branch in K3/K4; the SectAvg input they read comes from MHK cases of K2 | argued |
| sizes 5MW 3×19, AWT/RM1 2×32 | `l0_bi_random3x19`, `l0_bi_k4_size_2x32`; random 1–4 blades × 1–60 nodes | pass |

**L0 results.** ctest 6/6 DP (`u10-bi-omp`: seeds 1, 3 with fast-fma gated bitwise, 7, 11, R7, apm_invalid) and 6/6 SP (`u10-bi-omp-sp`, `openfast-pin-sp` NWTC library), 0 differing values in strict, fast-blas and fast-fma (`u10-jobs/ctest.k34d.*.log`); seed 11 × 500 on `med` (job 2737503): strict 0 of 8,769,057 values, fast-fma 0. Ref vs ref (`OFK_BI=fortran`): 0 differing values in every variant (only the P6 counter fails, no handle in that mode, as before; `u10-jobs/l0.k34.refref.dp.log`). AMD host: see "Gates". fast-plain (not default) still shows the known K1 sign-of-zero/±π differences (worst 2.0 relative at `l0_bi_mut2_halfturn_hub:AllOuts`, a ±180° pitch), none from K3/K4.

### Mutations (K3/K4: 36–74 in `mutate.py`; logs `u10-jobs/mutate.{dp,sp}.k34*.log`)
39 mutations. **Every one that can change a tested output is caught in DP and in SP, except the DP-equivalent kind mutations (caught in SP).** Run 1 missed 42, 47, 52, 53 (and 72, see below): fixed cases were added (`_azimuth_zero` blades 2/3, `_clamp_*`, `_crossdisk_exact/_gap`) and run 2–3 caught them.
| # | Mutation | DP | SP |
|---|---|---|---|
| 36–39, 41, 43, 45, 46, 48–51, 55, 57–65, 68–71 | sum order, reciprocal, averages, x_hat column, azimuth sign, optionals, SIGN, tilt component, chi0 test, BEMMod value, transpose, psi sign, y_vec sign, drdz(1,k), drdz degenerate, Vx column, omega_z axis, MaxBl, TSR test exact, Un_disk polar, toeAngle, rLocal source; shim: SectAvgInflow ignored, StorePitchAndAzimuth dropped, UserProp dropped, psi_s size check dropped | caught | caught |
| 40, 44, 54, 56 | ReKi-kind slips (`tmp`, `V_dot_x`, `psiSkewOffset`, `drdz` denominator) | missed: **equivalent in DP** (ReKi = R8Ki) | caught |
| 42 | azimuth zero test `.or.` | caught (run 2) | caught (run 2) |
| 47 | acos clamp dropped | caught (run 2) | caught (run 3, SP clamp case) |
| 52 | threshold literal 0.01d0 | missed: **equivalent in DP** | caught (run 2) |
| 53 | threshold `<=` → `<` | caught (run 2) | caught (run 2) |
| 66 | chi0 ratio from `dot_product` again | missed: **equivalent** (`V_dot_x` is that expression rounded to ReKi) | missed (same) |
| 67 | no-op (sanity) | missed (expected) | missed (expected) |
| 72 | shim K4 registers blade 1's TranslationVel for every blade | caught | caught |
| 73 | shim K4 registers at the wrong index | missed: **guarded** (an entry stays unregistered, the kernel refuses, the pin's body runs: same outputs). Run 1's version of #72 was this one | missed (same) |
| 74 | shim K3 registers blade 1's inflow for every blade | caught | caught |

### Gates (K3/K4 phase)
| Gate | Result | Evidence |
|---|---|---|
| L0 claim 1, DP and SP | **PASS** (above) | `u10-bi-omp`, `u10-bi-omp-sp` ctest; job 2737503 |
| L0, AMD host | **PASS**: EPYC 7443 + portable OpenBLAS (CUDA tree's binary, host kernels), seeds 1 and 7 × 500 random + fixed cases: strict 0 of 8,803,232 / 8,086,908 values, fast-blas 0, fast-fma 0 | job 2737983 |
| R7 at L0 | **PASS** (ctest `l0_bi_r7`: dump incl. K3/K4 outputs, two processes, 1 vs 8 threads) | ctest |
| A3 | **PASS**: new global symbols `ofk_bi_blade_*`, `ofk_bi_disk_avg_*`, `ofk_bi_bemt_*` only; `dgemm_` still a weak reference | `nm` on `u10-bi-omp/ofk_kernels/libofk_kernels.a` |
| A8 | **PASS**: `u10-bi-cuda-a100` and `ov12-cuda-a100` build, 0 warnings from this unit (overlay trees: 168 warnings, the same count as `ov11-fix-omp`, none in bemt-inputs or the new blocks) | `u10-bi-cuda-a100.build3.log`, `ov12-*.build.log` |
| Login-node classes (gate 2) | **PASS 8/8** on `ov12-omp`, default vs `OFK_BI=fortran` vs all pin paths, every file and the per-step `BEMT_u` dump bitwise: `awt` (BEM glue), `mhk` (APM 1), `mhkpolar` (APM 2), `mhkll` (APM 3 through BEMT; stdout `projMod: 3`), `mhkskew` (Skew_Mod −1), `mhksa0` (MHK SectAvg, CompSeaSt 0: Q6), `b1n2` (OLAF: K3 via `SetInputsForFVW`), `lin` (5MW_Land_Linear_Aero) | `opt/build/u10-gate2/` |
| Sibling L0 | **PASS**: tower 5/5, gs 5/5, mhk 5/5, ro 5/5 (new trees `u10-sib-{twr,gs,mhk,ro}` over the new `ofk_kernels`) | `u10-jobs/sib-l0.log` |
| R6 | **PASS**: 63 tests, 61/63 in all six runs (default/`OFK_BI=fortran` × strict/fast, all pin paths incl. `OFK_MHK`/`OFK_RO` strict, default strict 8 threads), same pass/fail set; failures are the pin's own (`5MW_Land_BD_Linear`, `MHK_RM1_Floating_MR_Linear`) | job 2737677 (`u10-sys-2737677/`) |
| Class B / A, R6 outputs (561 files per run) | **PASS**: default vs `OFK_BI=fortran` strict and fast, vs all pin paths, strict 1 vs 8 threads: 2 differ in every pair, the two `.ModeShapeVTK.chkp` (known volatile); every other file bitwise. Pin-strict vs pin-fast 13 (other units' fast modes, as before) | job 2737677 (`cmp.*.log`) |
| Class B / A, `sys_bi.sh` (15 cases) | **PASS** 15/15 at strict 1 thread, strict 8 threads, fast 1 thread: 0 differing files default vs `OFK_BI=fortran` and vs all pin paths, `BEMT_u` dumps included | job 2737677 |
| R7 | **PASS**: R6 strict 1 vs 8 threads (above); `sys_bi.sh` default strict 1 vs 8 threads: 0 differing files in all 15 cases; perf runs 1 = 2 for every case and config | jobs 2737677, 2737969, 2738031 |
| Fast vs strict | **class B for this unit** (as the shim phase): default fast = `OFK_BI=fortran` fast on all R6 files but the 2 `.chkp`; `sys_bi.sh` fast vs strict: 13 of 15 cases identical; `b1n2` (2 files) and `quad` (worst `M2N2RDZe` 2.5e-4) differ through OLAF's fast mode, present with `OFK_BI=fortran` too | job 2737677 (`fvs.r6.log`) |
| Sibling system harnesses | **PASS**: `sys_gs.sh` 7/7, `sys_twr.sh` 14/14, `l0_adw.sh` 19/19, `l0_ww.sh` 11/11, `sys_mhk_ro.sh` 12/12 (on `ov12-omp`) | job 2737677 |
| A6 | **PASS**: `quad` (4 rotors) and the R6 multi-rotor cases bitwise; no per-instance state (thread scratch, table cleared per rotor) | job 2737677 |
| SP build, system | **PASS** `ov12-sp`: `sys_bi.sh` 11/11 (awtsa, mhk, mhksa, mhkpolar, kite, vawt, b1n2, combined, mhkll, mhkskew, mhksa0), 0 differing files on all three paths | job 2737968 |
| A1 | **PASS**: ' T ' `_MOD_` of `libaerodynlib.a`: pin 787 = `ov12-off` 787 (same set); `ov12-omp` 790 = `ov11-fix-omp`'s set; the new functions are local (`t`) | `u10-jobs/a1.k34.*.txt` |
| A2 | **PASS**: `AeroDyn.f90` = the pin without `OPENFAST_KOKKOS` (1498 lines under `#ifdef`) | `tests/circulation-solve/a2.sh` |
| A5 | **PASS**: 76 `.mod` identical; `AeroDyn.f90.o` 3 differing lines (source-line immediates, same class as before), FVW objects as before | `u10-jobs/a5.k34.log` |
| System mutations | **4 of 5 caught** (10 SectAvg input, 11 indx, 12 AeroProjMod, 13 BEM_Mod); 14 (K3 registers blade 1's inflow) **unobservable** in the OLAF cases (uniform wind, `PLExp` 0: every blade's undisturbed inflow is equal), caught at L0 (mutation 74, DP and SP) | job 2737678 |
| P1 (L0 timing) | **PASS**: below | job 2737503 |
| P2/P4 | **PASS**: no case slower outside the noise (table below); K4's shim stays on by default (decision: wired for residency, system timing not worse). P4 ctest sums default vs fortran 1925.0 vs 2166.3 s strict, 1970.3 vs 2005.5 s fast (`-j 8`, noisy) | jobs 2737969, 2738031, 2737677 |

### Timing P1 (`med`, Xeon 8480+, job 2737503; µs per call, best of 5, 1 thread, 3 blades × nN; "pin" = `SetInputsForBEMT_ref` with its K1/K3 callees, port = the shim with K3+K4+K1)
| routine | nN | pin | strict | fast-fma (default gemm) |
|---|---|---|---|---|
| SetInputsForBEMT, APM 1 (NSPT) | 19 | 21.2 | 12.9 (1.6×) | 8.9 (2.4×) |
| | 49 | 51.2 | 30.4 | 20.8 |
| | 100 | 101.8 | 59.3 | 40.7 |
| | 300 | 304.0 | 175.0 (1.7×) | 125.2 (2.4×) |
| SetInputsForBEMT, APM 2 (polar) | 19 | 11.9 | 7.4 (1.6×) | 7.2 (1.7×) |
| | 100 | 54.4 | 34.7 | 34.1 |
| | 300 | 163.8 | 109.8 (1.5×) | 108.3 (1.5×) |
The K1 rows of this job agree with job 2719252 within 5%. The gain includes the K1 part (NSPT dominates APM 1); K4's own work over the pin's is not separated.

### Timing P2/P4: interleaved, 5 repetitions, `OFK_MODE=fast`, wall s, median [min–max]; `OFK_BI=fortran` (all of S4 on the pin: K1–K4) → default; "sep." = ranges separated, "n.d." = overlap
| Case | med `omp` 1 thr | med `fomp` 8 thr | cuda-a100 host (AMD EPYC 7443), 2 thr = physical cores |
|---|---|---|---|
| `AWT_YFix_WSt` | 6.985 [6.980–7.013] → 6.709 [6.693–6.730] **−4.0% sep.** | 7.018 [7.004–7.033] → 6.726 [6.711–6.751] **−4.2% sep.** | 6.927 [6.869–7.161] → 6.551 [6.510–6.690] **−5.4% sep.** |
| `5MW_Land_DLL_WTurb` | 18.459 [18.299–18.541] → 18.063 [18.006–18.131] **−2.1% sep.** | 18.614 [18.526–18.719] → 18.177 [18.093–18.249] **−2.3% sep.** | 17.751 [17.630–20.663] → 17.226 [17.163–20.642] −3.0% n.d. |
| `ad_MHK_RM1_Fixed` | 6.528 [6.487–6.570] → 6.518 [6.507–6.541] −0.2% n.d. | 6.950 [6.912–6.974] → 6.934 [6.927–6.953] −0.2% n.d. | 5.841 [5.250–5.902] → 5.926 [5.357–6.001] +1.5% n.d. |
| `5MW_Land_QuadRotor_DLL_WSt_OLAF` | 77.973 [77.821–78.170] → 77.997 [77.797–78.048] +0.0% n.d. | 39.727 [39.668–39.916] → 39.751 [39.709–40.006] +0.1% n.d. | 34.960 [34.716–36.472] → 35.621 [35.397–36.185] +1.9% n.d. |
| `5MW_Land_Linear_Aero` (linearization) | 3.134 [3.115–3.139] → 3.016 [2.999–3.030] **−3.8% sep.** | 3.154 [3.134–3.190] → 3.051 [3.041–3.072] **−3.3% sep.** | 3.221 [3.202–3.343] → 3.063 [3.042–3.162] **−4.9% sep.** |

Jobs 2737969 (med, 8 physical cores, load ≈ 10) and 2738031 (interactive_gpu, AMD EPYC 7443, 2 physical cores, load ≈ 13). Every default run bitwise = its fortran run, run 1 = run 2, rc 0. The fortran → default difference covers K1–K4 together; the K1/K2-only medians of the shim phase (jobs 2722450, 2722625) were −4.0%/−1.7%/+0.0%/+0.4% (omp 1 thr) for the first four cases, so K3/K4 add at most a few tenths of a percent on these cases (*estimate*: different jobs and node loads). The higher medians (AMD MHK +1.5%, AMD quad +1.9%, med quad +0.0/+0.1%) overlap the fortran ranges: **not distinguishable**.

## Open questions
- **Q6 answered (K3/K4 phase):** system case `mhksa0` (MHK + SectAvg, driver `CompSeaSt = 0`) added to `sys_bi.sh`: bitwise on all paths (gate 2, SP job, system job), and it catches system mutation 10.
- **Q8 (new, K3/K4):** gfortran's `MIN`/`MAX` with a NaN operand are not reproduced (unspecified in gfortran; only NaN inputs reach them; `nN = 0` takes the pin's body). Accept as a declared limit?
- **Q9 (new, K3/K4):** system mutation 14 (the K3 shim on the `SetInputsForFVW` path registering one blade's inflow for all) is unobservable in the r-test OLAF cases (uniform wind); L0 catches it. Accept, or add an OLAF case with shear?
- **Q10 (new, K3/K4):** the K4 gain at L0 includes K1's (NSPT); a split timing (K4 alone vs the pin's own `SetInputsForBEMT` lines) was not measured. Needed?
- **Q7 (new):** system mutations 7 (Rel2Hub outputs swapped) and 9 (pitch from θ1) are observable at L0 only in the cases used (no precone in the polar driver case; no `BPitch` output in any r-test). Accept, or add a polar case with precone (`quad` is polar with precone but costs ~1 min per path)?
- **Q2 follow-up:** WaveField batching stays off (decision); verifying `WaveField_GetWaveVelAcc_AD` pointwise would let the MHK+SeaState sector average batch too.
- **Q5:** `EulerExtract`/`EulerConstruct` into `common/` when S5/S6 need them (not in this phase, as decided).
- Kernel-phase Q1 (AMD) answered: fast = BLAS bitwise on EPYC 7443 too; Q3 answered: no loss, not measured; Q4 answered: no handle left.

## Mutation results
30 mutations on the final kernel and shim (`mutate.py`; DP run 1 `u10-jobs/mutate.dp.log`, SP `mutate.sp.log`, DP re-runs after adding cases `mutate.dp.run2.log`, `run3.log`). **Every mutation that can change a tested output is caught on at least one tree, except #2 (below).**

| # | Mutation | DP | SP | Note |
|---|---|---|---|---|
| 0 | EqualRealNos tol ×2 | missed run 1, **caught** run 2 | caught | after `l0_bi_eqr_boundary` (B4) |
| 1 | EqualRealNos `<=` → `<` | missed run 1, **caught** run 2 | caught | same |
| 2 | intrinsic matmul from the first product (sign of 0) | **caught** (shim phase) | **caught** | closed by the fixed case `l0_bi_mut2_halfturn_hub` (hub = half turn about z with −0 off-diagonals, roots identity): found by an exhaustive search over ±0/±1 DCMs in a Python emulation of both orders (identity hubs never show it: the +0 start makes `onp` free of −0, and with diagonal +1 no `oa` column gets three −0 products). Caught by that case alone, so in every run. Earlier runs: caught run 1, missed runs 2–3 |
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
K3/K4 phase: K3 and K4 done (L0, overlay, system gates: "K3/K4 phase"); S4 is complete apart from the open questions (Q7–Q10). Earlier: the shim phase used about 125 requests (K1, K2 in the overlay); its items 1 (K3/K4) and 2 (Q6) are done, Q7 stays open.

### Kernel-phase Resume (kept for the record; items 1–5 done)
Budget: this phase used about 110 requests. What is done is complete for K1 and K2 at L0; left for the next phases:
1. **K3 `DiskAvgValues`** (:3867-3945): two sequential sums over (k outer, j inner) in ReKi (audit #4: keep the order in both modes), divisions by `real(NumBlades*NumBlNds, ReKi)`, `dot_product`/`cross_product`/`TwoNorm`/`EqualRealNos`, `-1.0*dot_product` (default-kind literal: pass from Fortran or check `-fdefault-real-8`), `atan2` per blade; optional y/z/Azimuth outputs. Small: worth porting only as part of K4.
2. **K4 `SetInputsForBEMT`** (:3548-3865): extend `extract_oracle.py` to :3548-4141 (it calls K1/K3 by name, so the oracle stays self-consistent), add a reduced `BEMT_InputType` (`V0, x_hat_disk, Un_disk, omega, chi0, psi_s, psiSkewOffset, rLocal, drdz, theta, toeAngle, cantAngle, Vx, Vy, Vz, xVelCorr, omega_z, UserProp, TSR`; kinds from BEMT_Types.f90) and `m%Yaw/tilt`, `u%UserProp`. Traps seen while reading: `tmpD(3) = 0.0` (default-kind literal), `sign(yaw, tmp_skewVec(3))` with −0, `PiBy2` (ReKi) added to an R8 θ, `windCrossDiskMag <= 0.01_ReKi`, `WrScr + STOP` for an unknown `AeroProjMod`, `drdz(1,k) = drdz(2,k)` (reads garbage-free only if `NumBlNds >= 2`), the TSR `max` loop over `min(NumBlades, MaxBl)`, and audit #17 (`InflowInterp` at `utimes(1)`, in `SetInputs`' caller).
3. **Shim phase for K1/K2** (design above): overlay edits in `AeroDyn.f90` (S4's lines :3404-3542, :3947-4141; coordinate with 4b/S1 owners per placement §11), then the system gates (R1/R6 r-tests incl. `AWT_YFix_WSt` for SectAvg, 5MW for NSPT, an APM 2 case, OLAF for LL/NSPT via `SetInputsForFVW`), P2 on `med`, and the measured SectAvg saving on real IfW.
4. CUDA: A8 build done; the AMD-host L0 run is still to do (command below, binary in place).
5. Open mutation #2 (above).

## Cost / status
K3/K4 phase: about **131 requests** (counted from this session's tool calls, ±3), under the brief's 170; L0 for K4 closed at about request 90. USD not computed (no ledger row in this phase, by the brief). Jobs: 2737503 (med, L0 timing + seed 11), 2737677 (med, R6/class B/R7/sys_bi/siblings), 2737678 (med, system mutations), 2737968 (med, SP system), 2737969 (med, P2/P4), 2737983 (interactive_gpu, AMD-host L0), 2738031 (interactive_gpu, AMD-host P2/P4). Trees (`opt/build/`): `ov12-omp`, `ov12-fomp`, `ov12-off`, `ov12-sp`, `ov12-cuda-a100`, `u10-bi-omp`, `u10-bi-omp-sp`, `u10-bi-cuda-a100`, `u10-sib-{twr,gs,mhk,ro}`: **safe** (final sources; `ov12-omp` rebuilt incrementally after the registration-table change, the other ov12 trees were configured after it). `u10-bi-mut*`, `u10-bi-mutsys*`: **unsafe** (mutants). Work dirs `u10-gate2/`, `u10-sys-2737677/`, `u10-perf{med,gpu}-<job>/`.

Shim phase jobs: 2722164 (interactive_gpu, AMD-host L0), 2722287 (med, R6/class B/R7/fast-vs-strict/sys_bi/sibling harnesses), 2722288 (med, system mutations), 2722449 (med, SP), 2722450 (med, P2/P4), 2722625 (interactive_gpu, cuda-a100 host P2/P4). No commits, no ledger row (orchestrator).

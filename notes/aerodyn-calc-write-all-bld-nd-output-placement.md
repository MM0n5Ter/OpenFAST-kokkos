# AeroDyn Calc_WriteAllBldNdOutput

Job 4 analysis starting at overlay `eab3880` with OpenFAST pin
`12fa3fc`. Unless an overlay revision is identified explicitly, source
line numbers below refer to the pin. This is an analysis and test plan.

## 0. Summary

Keep the ordinary and all-blade-node output routines as distinct host
units. The latter packs requested channels in **channel → blade → node**
order, with the node varying fastest. It writes directly into a suffix of
`y%WriteOutput`. For example, nodal BEMT `Cl` and `Cd` use the stored
coefficients, while the already ported ordinary output reconstructs them
from `Cx`, `Cy` and `phi`. A shared output name does not imply the same
formula (`AeroDyn_AllBldNdOuts_IO.f90:333–343,697–731`,
`AeroDyn_IO.f90:481–490`).

Two baseline risks need characterization before implementation. Some
nodal channels consume `m%Vind_i` even when the caller skips its ordinary
output producer. In addition, the non-FVW `GeomPhi` fallback refers to
`W2B` before it has been associated. Use initialized state for the
bitwise L0 oracle and track these caller and guard edges separately
(`AeroDyn.f90:2560–2609`,
`AeroDyn_AllBldNdOuts_IO.f90:312,452–466,1017–1046`).

At `eab3880`, the nodal module is supplied by the pinned tree
(`modules/aerodyn/CMakeLists.txt:56`). The overlay
`AeroDyn.f90:2600–2650` still calls it from `RotWriteOutputs`;
the preceding ordinary-output routine is already ported. The
`job4-AeroDyn_IO.patch` under `Aero_Dyn_Setup_Linear/patches/` is
beside the build overlay, whose replacements are selected by the
`src/modules/*/src/*` glob in `src/cmake/ofk_overlay.cmake:61`.

## 1. Interface and output-evaluation anatomy

The module exports `Calc_WriteAllBldNdOutput`,
`AllBldNdOuts_SetParameters` and `AllBldNdOuts_InitOut`
(`AeroDyn_AllBldNdOuts_IO.f90:5–17`). The unit under analysis is:

```fortran
Calc_WriteAllBldNdOutput(p, p_AD, u, m, m_AD, x, y, OtherState, RotInflow, Indx, iRot, ErrStat, ErrMsg)
```

`p`, `p_AD`, `u`, `m`, `m_AD`, `x`, `OtherState` and
`RotInflow` are input-only. The `TARGET` attributes on `p_AD`,
`u` and `m` are part of the signature. `y` is `INOUT`: the
routine reads `y%BladeLoad` and writes only `y%WriteOutput`.
The diagnostic status and text are `OUT`. `Indx` is the one-based
BEMT sample (1 at t, 2 at t+dt). `iRot` is the one-based FVW rotor
selector. FVW resolves the wing as `p_AD%FVW%Bld2Wings(iRot,iB)`.
The pointer association occurs before the blades/channels guard on
the FVW branch, so even a direct no-op FVW call requires a valid rotor
mapping descriptor and row (`AeroDyn_AllBldNdOuts_IO.f90:272–329,416–449,935–954`,
`FVW.f90:425`).

| Phase | Pinned caller | Contract |
| --- | --- | --- |
| Initialization | `AeroDyn.f90:102–109,144,1194,1688`, `AeroDyn_AllBldNdOuts_IO.f90:208–263,1307–1422` | Normalize the node and blade request, resolve channels and allocate the ordinary + AA + nodal buffer. Header and unit generation iterate in the same order as value emission. |
| Physics output | `AeroDyn.f90:2329–2389` | With optional `NeedWriteOutput` default true, prepare inflow and blade loads. For OLAF evaluate and transfer the FVW outputs, then run the cavitation check. Initial per-rotor `RotCalcOutput` calls pass the write flag false. |
| Output collection | `AeroDyn.f90:2395–2399,2547–2612` | Per output-enabled evaluation and qualifying rotor, compute/gather ordinary channels if present, append the four AA output groups, clear the nodal tail, build `m%R_li` across all physical blades, and call the nodal evaluator once when nodal output and blades are present. |
| Re-evaluation | `AeroDyn.f90:2515–2519,7633–7652,7902–7908,8152–8158` | `RotCalcOutput` can also call `RotWriteOutputs` during output or linearization re-evaluation. The unit runs per qualifying output evaluation, with call count governed by the framework. |

The nodal routine has no persistent state and no mesh transfer. It
constructs `R_pi` from hub orientation and azimuth spacing
`TwoPi*(iB-1)/p%NumBlades` for **all physical blades**, even when
the output selects only the first few. The distinct projection bases
are inertial (direct components), polar `R_pi`, local-polar `m%R_li`,
airfoil `u%BladeMotion%Orientation` and the legacy annulus basis
`m%orientationAnnulus`. Keep the caller's `R_li` construction
and preserve matrix/row convention and arithmetic kind. In particular,
`R_pi` is stored as `ReKi` after multiplying by the R8 mesh
orientation, while `R_li`, the annulus basis and orientation stay R8
(`AeroDyn_AllBldNdOuts_IO.f90:296–365`, `AeroDyn.f90:2601–2608`,
`AeroDyn_Types.f90:574–575`, `ModMesh_Types.f90:123–142`).

## 2. Sizes, indexing and validation

Let `C=p%BldNd_NumOuts`, `B=p%BldNd_BladesOut`,
`N=p%BldNd_NumNodesOut` and `H=p%NumOuts+p%AA%numOuts`.
For a valid configured channel `c`, blade `b` and node-list
position `j` (all one-based), the normal mapping is:

```text
physical_node = p%BldNd_BlOutNd(j)
output_slot   = H + ((c - 1)*B + (b - 1))*N + j
```

The nodal suffix has `C*B*N` entries. On three 145-station blades
with 24 requested fields and `ALL`, it contains 10,440 values
(83,520 bytes at R8) per output evaluation. Inputs such as mesh and
FWV wing fields are read at the physical node, so a repeated or
nonmonotone list must emit exactly that list order. Both metadata
and values follow the formula on normal calls. The older header
comment at line 206 disagrees with the actual loops at lines
242–259 and 338–346 (`AeroDyn_AllBldNdOuts_IO.f90:232–259,333–346,1414`).

| Boundary | Pinned behavior |
| --- | --- |
| Blade count | Setup normalizes negative requests to zero. Requests above physical blade count are clamped. With no channels the warning survives. A successful channel lookup clears it (`AeroDyn_AllBldNdOuts_IO.f90:1417,1541–1542`). The evaluator returns success and performs no writes for nonpositive requested blade or channel counts. A zero node count with positive blade and channel counts yields no scalar writes for valid channel IDs, provided descriptors used on entry are valid (`AeroDyn_AllBldNdOuts_IO.f90:304–329,1332–1348,1404–1418`). |
| Node list | Setup handles case-folded `ALL`, `TIP`, `ROOT` and numeric lists. It preserves order and duplicates, uses an internal sentinel to determine the extent of a short list and rejects validated entries outside `1:p%NumBlNds`. The evaluator trusts the prepared list; its array access assumptions belong in the fixture contract (`AeroDyn_AllBldNdOuts_IO.f90:1350–1403`). |
| Header sizes | The actual header prefix is `AB<blade>N<node>` with a three-digit node field. The header routine sets `ErrID_Severe` when the physical node count exceeds 999 and continues its header loop. Preserve that diagnostic and the pinned formatting in the setup/header control (`AeroDyn_AllBldNdOuts_IO.f90:232–256`). |
| Names, duplicates and sign | Lookup has 169 accepted names for 156 distinct positive IDs. Preserve aliases, duplicate requests and their order. Recognized but disabled channels have ID 0 and units `INVALID`, and retain a header while the evaluator writes positive zero. A negative request is normalized with `ErrID_Severe`; an unknown name is fatal during setup. Runtime does not multiply by `SignM` (`AeroDyn_AllBldNdOuts_IO.f90:197,340–343,1460–1524,1628–1656`). |
| Injected unknown ID | A nonzero unrecognized runtime ID calls `SetErrStat(Fatal,...)` and leaves the cursor in place. The outer channel loop continues. A following valid channel writes at the current cursor and the omitted block leaves an unwritten tail. Preserve the exact diagnostic and resulting partial write trace for this direct-call test. This case is different from valid configured ID 0 (`AeroDyn_AllBldNdOuts_IO.f90:340–343,1292–1302`). |

## 3. Inputs, placement and fusion

| Group | Inputs and decision |
| --- | --- |
| Section and flow | BEMT uses the selected `m%BEMT_u` sample, stored `m%BEMT_y`, rotor chord and `m%X/Y/M`. OLAF reads per-wing nodal data and chord via the mapped wing. All of these are already produced on the host. Keep gathering and scalar arithmetic on the host (`AeroDyn_AllBldNdOuts_IO.f90:416–449,471–689,695–928,1137–1251`). |
| Wind and loads | `RotInflow`, disturbed inflow, physical motion and `y%BladeLoad` supply wind, motion and projected loads. `m%BladeBuoyLoad` supplies MHK buoyancy components, spatially distinct from aerodynamic loads. A future C ABI can pass already resolved numeric spans from the Fortran shim. Keep mesh and Registry ownership on the host (`AeroDyn_AllBldNdOuts_IO.f90:345–466,935–977,1257–1283`). |
| Selective state | `OtherState%BEMT%ValidPhi`, `m%BEMT%BEM_weight`, BEMT/FVW UA weights and allocated BEMT states are sampled conditionally. Cavitation channels read already computed `SigmaCavit/SigmaCavitCrit`; the producer runs before output collection. Gate access at the same branch as the pin (`AeroDyn.f90:2388–2397,2617–2664`, `AeroDyn_AllBldNdOuts_IO.f90:1017–1157`). |
| L1–L4 | Work is proportional to the requested `C*B*N` cells plus one fixed-size transform per physical blade. It does not grow with wake markers. It runs during output evaluation, consumes host data and writes the public host buffer. Keep the complete unit on the host. The placement introduces zero H2D or D2H bytes and no device lifetime. |
| F1–F5 | This unit proposes no fusion. Keep the ordinary output, AA prefix, frame preparation, nodal evaluator and header builder as distinct API responsibilities. Even within a future host port, any regrouping needs exact coverage of error dispatch, masked channels, list order and buffer offsets before use. A closed-form offset is sufficient only for the well-formed path. |

`scripts/kernel-inventory.py` reports host placement, zero recognized
wake-sized loops, zero OpenMP directives and zero allocation statements
inside the evaluator. The script can miss inline loops after a CASE,
so the loop shape and `C*B*N` work bound were verified in the source.
No new wake-scale names are needed for this unit. The static case
audit matched all 156 table IDs to the outer dispatcher, plus the
separate ID 0 and default handling. All five selectors in the nested
UA dispatch need coverage. `scripts/literal-kinds.py` found no
nonexact default-kind real literals in this file. Keep exact precision
for `0.5`, `1.0E6`, `R2D`, `TwoPi` and all mixed-kind
conversions nevertheless. The untouched Fortran helpers can serve as
the angle/trigonometry oracle (`AeroDyn_AllBldNdOuts_IO.f90:322–328,490–521,623–654,1094–1133,1460–1524`,
`NWTC_Num.f90:4451–4509,5452–5457`).

## 4. L0 differential audit

Use separately initialized fixtures for the pin and candidate. Exercise
all 156 direct channel IDs across safe configurations. Reference the
public setup and header routines for resolving names, and separately
inject controlled IDs for branches the parser masks. Leave disabled
dependencies absent in targeted cases so bounds-checked tests catch
early reads. Give different nonzero sentinel bits to every prefix and
tail slot. Compare the complete buffer and mesh input state, not just
the selected numbers.

| Proposed L0 case | Required checks |
| --- | --- |
| `layout_and_aliases` | Nonzero ordinary and AA prefix sizes, three physical blades with two requested, channel reorder/duplicates, aliases, nonmonotone nodes with repeats and distinct values. Check the complete write mask, numerical slot formula and header/unit alignment. Repeat with exact-size and oversized buffers (`:238–259,333–346,1628–1656`). |
| `disabled_and_zero_extent` | Zero and negative blade or channel counts. Zero node count with valid descriptors and a nonzero channel count. FVW no-op with a valid rotor map. Require empty diagnostics and no changed bits. Include mixed ID 0 and valid IDs, and all three debug channels, which explicitly write positive zero (`:304–343,1288–1290`). |
| `runtime_unknown_id` | Inject unknown IDs first, in the middle and last around valid IDs. Check the fatal status, exact message aggregation, cursor non-advance, later valid writes and untouched tail. Compare with the setup-rejected unknown-name path separately (`:1292–1302,1649–1656`). |
| `nodal_setup_and_headers` | Exercise `ALL`, `TIP`, `ROOT`, quoted and bare numeric lists, out-of-range entries, short valid lists, negative/zero blade request and clamp. Compare recognized-disabled ID 0, negative channel normalization, unknown-name diagnostics, metadata order and physical node labels 1/999 and the >999 diagnostic. Setup and headers remain Fortran (`:232–259,1332–1422,1548–1656`). |
| `frames_and_load_projection` | Use orthogonal nonsymmetric hub/airfoil bases, differing `R_li` and annulus values, signed/nonuniform motion, wind, induced velocity, force and moment fields. Exercise every component and frame, and set physical blade count larger than requested to detect incorrect polar azimuth scaling. Source `y%BladeLoad` independently of the sectional `m%X/Y` forces (`:322–466,835–954`). |
| `bemt_samples_and_angles` | Distinct initialized samples at `Indx=1,2`. Cover BEMT and a supported no-wake fixture with valid simple inputs. Check the sample-dependent `Vx/Vy/Vindx/Vindy/Theta/Alpha`, BEMT angle wrap at both signed π endpoints and adjacent representable inputs, and nonwrapped `Phi` and `Theta`. Use `NWTC_Init` and the pinned helper (`:416–449,623–674,981–1015`, `NWTC_Num.f90:4451–4509`). |
| `fvw_rotor_and_wing_offsets` | At least two rotor rows with different blade-to-wing permutations and distinct wing and node data. Keep BEMT-only arrays absent where appropriate. Check distinct FVW flow, angle and coefficient sources, projected loads, and other FVW arms. Exercise repeated interleaved calls of the two rotors (`:312,416–449,471–674,697–928,1137–1239`). |
| `section_coefficients_and_flow` | Both wake paths with distinct `Cl/Cd` and `Cx/Cy`, friction/normal/tangent signs, stored circulation coefficient, Reynolds-in-millions, Mach and dynamic pressure. Distinguish the OLAF precomputed Reynolds value from the BEMT chord/viscosity calculation. Use signed zero and finite adversarial values, including inputs where reordering or contraction changes a bit (`:471–543,697–928,1160–1177`). |
| `quasisteady_and_bem_debug` | Compare dynamic vs quasisteady induction on BEMT and the explicit FVW fallback to its current induction. Exercise OLAF static `Cl/Cd/Cm` and the direct BEMT zero branches separately from the public invalid mask. Cover all seven BEM diagnostic channels including the exact `4*F*k*(1-a_qs)**2` order with a finite cancellation fixture (`:548–620,1183–1251,1575–1597`). |
| `clearance_and_geomphi` | Cross allocated/unallocated tower clearance and an independent populated GS clearance fixture. Nodal clearance reads tower only, with zero fallback. For `GeomPhi`, mix true/false `ValidPhi` entries and vary BEM weight. Test the direct FVW zero arm, the `Chi` BEMT angle and FVW zero, and the `Curve`/`Toe` angle sources with the public FVW mask. Characterize the unallocated non-FVW fallback in an isolated subprocess per build before deciding its equivalence expectation (`:678–694,962–978,1017–1064,1580–1586`). |
| `ua_weights_and_states` | UA disabled leaves weights zero with UA data absent. When enabled, differentiate BEMT blade weight from OLAF wing weight column 1. For the five state IDs exercise allocated and absent BEMT state, including the five different components. Verify the setup mask for UA off and FVW without asking FVW for unavailable states through the public path (`:1066–1133,1600–1607`). |
| `mhk_buoyancy_and_cavitation` | For MHK-enabled inputs supply real buoyancy load meshes with distinct force and moment in all four frames, and nonuniform cavitation fields. Test direct `CpMin` on both wake paths. On non-MHK demand the public buoyancy IDs map to 0, with the buoyancy mesh absent and unrelated aerodynamic forces preserved. `SigmaCavit` and `SigmaCavitCrit` are read without a local allocation guard. Also test the upstream initialized zeros when no cavitation check runs (`:1137–1157,1257–1283,1548–1573`, `AeroDyn.f90:765–769`). |
| `caller_prefix_and_induction_owner` | Integration control with ordinary, AA and nodal output together, and separately nodal-only. Lock down the pre-clear, `R_li` calculation and both forms of induced-velocity channels. Use defined `m%Vind_i` data for deterministic replay; distinguish `Vindx/Vindy`, which compute from wake data, from projections of `m%Vind_i`. Test a fourth requested blade in a synthetic caller fixture and record existing producer coverage before any fix (`AeroDyn.f90:814,2560–2609`, `AeroDyn_IO.f90:438–449,530–539`, `AeroDyn_AllBldNdOuts_IO.f90:416–466`). |
| `seeded_layout_and_state` | Seeds 1 and 7, 200 paired fixtures per seed. Vary valid channel lists, frame inputs, masks, rotor row, node order, prefix size and sentinels within valid conditions. Keep the fixed cases for every application guard. |

The non-FVW absent-`ValidPhi` arm contains an unused read
`iW = W2B(iB)`. `W2B` receives an association only on the FVW
branch. A compiler may remove the dead read, while other builds may
diagnose or fault. A successful pinned execution gives a block of
ones. Do not require reproducible behavior when the oracle executes
an invalid dereference. Log it as a baseline exception and settle
the intended fallback before translating that edge
(`AeroDyn_AllBldNdOuts_IO.f90:312,1017–1038`).

Similarly, the pinned `m%Vind_i` writes found in the ordinary
output routine visit at most three blades, and that routine is
called only for `NumOuts>0`. The nodal evaluator independently
permits output of more blades up to the physical count. Treat
undefined cells on these paths as a caller/data-ownership issue,
not evidence for a new value or zero-fill rule
(`AeroDyn.f90:2560–2609`, `AeroDyn_IO.f90:442–449,532–539`,
`AeroDyn_AllBldNdOuts_IO.f90:452–466,1332–1340`).

## 5. Acceptance criteria

1. **Oracle and precision.** Compile the pinned module and a renamed
   copy, leaving shared mesh and Registry types unchanged. Call
   `NWTC_Init`. Require exact self-differential agreement and
   independent expected assertions for offsets, transforms, masks,
   diagnostic text and sign. Use each pin build's own floating-point
   flags and noncontracting arithmetic for strict comparisons. Then
   require class B for matched Serial R4, Serial R8 and OpenMP R8,
   comparing each ON and OFF path with its corresponding pin. Keep
   mixed `ReKi`/R8 dot products, narrowing and expression order.
2. **Observable state.** Compare floating values by integer bits,
   including signed zeros, and align all selected values with the
   original header and unit rows. Require exact diagnostic severity
   and text, bounds, allocation flags, output prefix/tail sentinels,
   and unchanged caller-owned inputs and load meshes. In direct calls
   compare the partial writes after an invalid injected ID. At caller
   level compare the caller's separate pre-clear and any precomputed
   `R_li`.
3. **Coverage and sensitivity.** Run the pinned oracle with bounds
   checks and coverage. Require every positive ID, ID 0, default
   dispatch, five UA selectors and all deterministic branches
   represented by named cases. Record any unresolved undefined
   baseline input separately. Use disposable negative controls for
   changed axis/frame, wrong rotor or wing, reordered nodes, wrong
   prefix, cursor advancement on error and altered unavailable-channel
   handling.
4. **Normal call chain.** Capture and replay BEMT and OLAF real inputs
   via the original Fortran interface. Include MHK, multi-rotor and
   nodal-only cases where the state is defined. Useful pin cases are
   `ad_BAR_SineMotion_UA4_DBEMT3`, `ad_MHK_RM1_Fixed`,
   `ad_B1n2_OLAF` and the multi-turbine drivers at r-test
   `dfb039d`. Compare headers/units and high-precision output
   independently of packed `.outb` evidence. Require a matched
   full Phase 3 comparison with zero added failures before system
   acceptance. Keep API symbols, OFF behavior and prior unit
   regressions checked. A CUDA overlay build and host-path performance
   remain separate gates from the CPU numerical claim.

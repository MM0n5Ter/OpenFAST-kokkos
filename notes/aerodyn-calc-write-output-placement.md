# AeroDyn Calc_WriteOutput

Job 4 analysis on overlay `673acec` with OpenFAST pin `12fa3fc`.
Scope is ordinary channel computation. No new implementation or tests
were run for this analysis.

## Interface and ownership

The public Fortran call at `AeroDyn_IO.f90:86–101` is
`Calc_WriteOutput(p,p_AD,u,RotInflow,x,m,m_AD,y,OtherState,xd,indx,iRot,ErrStat,ErrMsg)`.
All data arguments except `m` and `m_AD` are input-only. The pinned
body does not read `x` or `xd` and reads `m_AD` on the FVW path.
Preserve these arguments and their declared intents. `indx` selects
a BEMT input sample. `iRot` selects the rotor's FVW wing mapping.
Both are one-based. The body assumes valid indices, allocated arrays,
consistent mesh dimensions and initialized geometry. It does not
validate those preconditions.

`RotWriteOutputs` calls the routine once per rotor and output
evaluation when `p%NumOuts>0`, passing `indx=1` (time t).
It then gathers `SignM * m%AllOuts(Indx)` into `y%WriteOutput`.
AeroAcoustics and all-blade-node channels are appended later by
the same caller. Channel selection, signing, the no-output gate,
AeroAcoustics, all-blade-node output, VTK and ADI stay outside
this unit (`AeroDyn.f90:2548–2611`). This is an output-evaluation
call count. The framework can ask for outputs more than once
per simulation step.

The unit mutates `m%AllOuts`, `m%Vind_i`, the hub and blade-root load
meshes and the mesh-map work passed to `Transfer_Line2_to_Point`.
AeroDyn allocates `AllOuts(0:MaxOutPts)` once and initializes it to
zero (`AeroDyn.f90:772–777`). This routine only writes selected
slots and does not clear the whole array. For example pitch is
populated by the inputs path (`AeroDyn.f90:3971`), and this routine
leaves it in place. Unwritten channels, slot 0, and unvisited
induced-velocity locations must preserve their incoming bits.
The input `y` supplies blade loads. It is not an output buffer.

## Call order, dependencies and placement

| Stage | Pinned source | Behavior |
| --- | --- | --- |
| Radius and rotor speed | AeroDyn_IO.f90:43–65,124–141 | Zero blades give zero radius and speed. Other non-FVW runs use `m%BEMT_u(indx)` geometry and speed. FVW uses the blade reference positions projected onto the hub disk and angular velocity projected along the hub axis. |
| Common channels | AeroDyn_IO.f90:161–324 | Gather tower and blade node requests using `TwOutNd` and `BlOutNd`. Rotate velocity and load vectors into the specified mesh or annulus frames. Write dynamic pressure, Reynolds/Mach, curvature, cavitation and optional MHK, nacelle drag and clearance channels. For tower and generalized support clearance, allocation status selects the source and the minimum if both exist. |
| Integrated loads and coefficients | AeroDyn_IO.f90:327–426 | Transfer each blade's loads to the hub and the blade root via NWTC ModMesh. Accumulate hub loads in blade order with the pinned buoyancy seed and coordinate conventions. Compute power and thrust coefficients after the integrated channels. Tail-fin output is gated by `TFinAero`. |
| BEMT or no-wake dispatch | AeroDyn_IO.f90:147–150,431–521 | All non-FVW modes take this branch. Compute global induced velocities from existing induction and annulus orientation. Use the selected BEMT sample and BEMT outputs for node channels, wrapped azimuth, skew and TSR. Read DBEMT tau1 from `OtherState` for nonzero blades. |
| FVW dispatch | AeroDyn_IO.f90:528–601 | Gather wings via `Bld2Wings(iRot,k)`. Copy already computed global induced velocity, gather FVW coefficients and compute rotor skew and TSR. Write zero DBEMT tau1. The path reads existing wake outputs and does not advance the wake. |

The common stage precedes the wake-specific path. The transfer
destination mesh and mapping both have INOUT intent in
`ModMesh_Mapping.f90:452–462`. The two transfer calls in this
routine use local status/message values without propagating them
to the public status (`AeroDyn_IO.f90:120–121,340–343,382–384`).
Do not silently change that behavior. Treat malformed meshes as
outside the normal fixture domain. If a safe injected transfer
failure is needed to document the quirk, use initialized sentinel
destination loads and report it separately.

Let B be the blade count, N the nodes per blade, Q the selected
blade nodes and T the selected tower nodes. Ordinary node channels
visit approximately `min(B,3)*Q+T` slots per group. Both wake branches
also write `3*min(B,3)*N` induced-velocity values, and the common
branch makes two mesh transfers per blade. A three-blade 145-node
example writes 1,305 induced-velocity components and makes six
load transfers, even with only one selected blade node. Channel
tables cap ordinary blade outputs at three
(`AeroDyn_Types.f90:72`). Hub force and moment accumulation still
visits every blade (`AeroDyn_IO.f90:337–358`).

Keep this path on the host. The traversal depends on blade and
mesh size, not wake population, and the mesh transfers run on
host-owned derived types. A future host C++ migration can flatten
only arrays for the computational substage while keeping ModMesh,
generated indices and framework ownership on the Fortran side.
No new device transfer or cross-API fusion is proposed. Do not
alias (or recompute) outputs owned by the earlier physics stages.
`DiskAvgValues` and the BEMT input/geometry preparation supply
disk wind and annulus orientation (`AeroDyn.f90:3747–3749,3867–3945`).

## Edge conditions and proposed L0 cases

Compare the existing pin with a renamed pin first. Use one CMake
or launcher configuration per matching pin build. Construct
independent fixtures for the two runs, including real Fortran
mesh creation and copy semantics. Do not shallow-copy pointer-backed
meshes and then use the resulting aliases as an oracle. Seed the
whole `AllOuts(0:MaxOutPts)`, induced-velocity arrays and output
workspaces. Check immutable inputs and both the written and
unwritten outputs. For initial expected checks, use signed,
nonuniform data and a non-symmetric orientation so an axis swap
or transposed rotation is observable.

| L0 case | Inputs and assertions |
| --- | --- |
| `tower_node_gather` | Zero requested nodes and a nonmonotone selection of interior and endpoint nodes with distinct velocities and diameters. Compare inflow and structural rotations, dynamic pressure, Reynolds/Mach, drag, and unchanged unrequested slots. |
| `blade_gather_and_frames` | Use zero, one and maximum supported requested blade-node counts, nonmonotone indices, and rotated nonuniform arrays. Compare annulus transformations, curvature and cavitation values. Read selected node data by requested index rather than by channel slot. |
| `mhk_nacelle_and_tailfin` | Cross MHK on/off with nacelle drag on/off and toggle tail-fin output. Use nonzero force and moment in all axes. Check buoyancy, drag, the provided inertial total for nacelle, and untouched disabled outputs. |
| `clearance_allocation` | Exercise no clearance arrays, tower only, generalized support only, and both. In the fourth case have the minimum alternate by node and include a tie. |
| `zero_blades_and_output_limits` | Zero-blade fixture with a valid hub and tower/nacelle fields. Check radius, speed and rotor-coefficient zeros, and verify the branches avoid blade access. Use 1, 3 and a synthetic fourth blade to distinguish complete integration from capped per-blade output where these fixtures are structurally supported. |
| `hub_and_root_load_transfer` | Build Line2 blade loads, point destinations, motion/displacement siblings and mappings with the NWTC mesh APIs. Use nonuniform loads, offset roots and nonzero initial destination sentinels. Compare global and rotated forces and moments, blade power, all destination load payloads and relevant mapping work. Include repeat after a motion update with and without the supported remap flag. |
| `rotor_coefficient_threshold` | On each side of the strict `abs(V_dot_x) < 0.04_ReKi` guard, test signed zero, both signs of the threshold, and the nearest representable neighbors on both sides. With finite nonzero area verify the division order and the sign of power normalization. A nonzero blade count with inconsistent zero-radius geometry has no extra guard here and is outside normal fixtures. |
| `bemt_samples_and_angles` | Distinct samples at `indx=1` and 2, BEMT 2D/polar orientations, and a valid no-wake fixture. Exercise azimuth modulo at negative and over-360 degrees and angle wrapping around ±180. Check `Vind_i`, reconstructed Cl/Cd versus stored Cl used for circulation, force signs, and tau1, skew and TSR. |
| `fvw_wing_map_and_skew` | Two rotor indices and a permuted `Bld2Wings` map with distinct wings. Check radius and speed projections, gathered global induction and FVW coefficients. Test zero wind, negative axial flow, ratios just outside ±1 for skew clamping, and small axial values on each side of the pinned `EqualRealNos(REAL(V_dot_x,SiKi),0)` guard. Include a zero-blade case with initialized hub fields. |
| `partial_writes_and_repeat` | Use different nonzero sentinels for every unwritten slot, including slot 0, precomputed pitch and inactive blade/node slots. Verify them after a repeat and interleaved evaluations of independent rotors. Compute `AllOuts` independent of the selected list, and check signing and gather only in caller-level integration. |
| `seeded_valid_fixtures` | Seeds 1 and 7, 200 paired fixtures per seed, with finite inputs and random masks, node order, rotations, loads and angles. Keep geometry and allocation preconditions valid. Retain fixed cases for every application guard. |

Precision-sensitive paths include mixed-kind mesh rotations, position
and angle conversions, default-kind literals, the explicit
`0.04_ReKi` coefficient threshold and the `SiKi` cast in FVW
TSR. Preserve expression and accumulation order and test without
FMA contraction. In particular the BEMT and FVW paths differ in
angle wrapping and sources for coefficients. Shared output names
alone do not justify merging the formulas.

## Acceptance

1. Require class B equality against the frozen Fortran for the
   complete `m%AllOuts` and `m%Vind_i` arrays, written mesh payloads
   and relevant map state. Compare bounds and allocation status,
   integer flags and indexed field data rather than addresses or
   derived-type padding. Compare floating bits, including signed
   zeros, and exact status and diagnostic text. Require exact
   sentinel preservation and no unexpected input changes. The
   Fortran oracle self-check precedes candidate runs.
2. Run fixed and seeded cases on matched Serial R4, Serial R8 and
   OpenMP R8. Add bounds-checked oracle coverage for the application
   branches and targeted mutation checks for node gather, rotation,
   an optional gate and the two rotor thresholds. Use captured
   initialized states or reproducibly initialized mesh fixtures
   if synthetic creation alone cannot preserve valid topology.
3. For integration, retain the public Fortran symbol and OFF bodies.
   Check signed channel gather and headers through `RotWriteOutputs`
   without modifying it. Use ordinary-output comparisons on
   `ad_BAR_SineMotion`, `ad_BAR_SineMotion_UA4_DBEMT3`,
   `ad_MHK_RM1_Fixed`, `ad_B1n2_OLAF` and a multirotor case.
   Compare high-precision numerical outputs for equivalence and
   packed headers and payload for the existing interface checks.
   Full Phase 3 r-test remains the final system gate.

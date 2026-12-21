# Job 4 — AD_SetVTKDefaultBladeParams

## 0. Summary

This is a host initialization fallback. A normal VTK run with supplied
profile coordinates can bypass it completely. Require an observed fallback
call before claiming integration coverage. The second finding affects L0.
The pin reads an undefined output status, so a passing comparison of two
zero-filled fixtures alone cannot establish a defined error contract.

All Fortran locations below refer to OpenFAST `12fa3fc`. AeroDyn filenames
are relative to `modules/aerodyn/src/` and NWTC filenames to
`modules/nwtc-library/src/`. The 67 lines of `AeroDyn_IO.f90:2796-2862`
match overlay `7334d62` at `src/modules/aerodyn/src/AeroDyn_IO.f90:2930-2996`
after line-ending normalization. This is a plan. No tests have run for
this unit. See the [unit card](../tests/aerodyn-set-vtk-default-blade-params/unit.md).

## 1. Call path, frequency and dimensions

- Driver and C binding forward the VTK option
  (`AeroDyn_Driver_Subs.f90:509`, `AeroDyn_Inflow_C_Binding.f90:650-651`).
  The ADI defaults are WrVTK=0 and WrVTK_Type=1
  (`AeroDyn_Inflow_Registry.txt:57-58`). ADI_Init copies WrVTK and calls
  AD_SetVTKSurface for **any** positive value, without testing the output
  type (`AeroDyn_Inflow.f90:35,72,123-128`).
- AD_SetVTKSurface returns if the surface array already exists. Otherwise
  it allocates one entry per rotor and processes its blades
  (`AeroDyn_IO.f90:2627-2638,2668-2683`). An allocated rotor BladeShape
  selects move_alloc for each profile. The condition concerns the parent
  array, not the validity of an individual blade's coordinates.
  AeroDyn prepares actual profiles when the coordinate counts permit it
  and copies blade properties separately (`AeroDyn.f90:151-191,197-207`).
  A positive common count below three returns early at lines 164-166.
  Use missing coordinates with valid blade properties for the fallback.
- Only a rotor lacking BladeShape uses the default builder. Each successful
  fresh setup calls it once per such blade, with tip=n, root=1,
  cyl=min(3,n) and the blade's BlChord actual. The parent propagates
  failure through Failed (`AeroDyn_IO.f90:2674-2690`).
- Zero calls per solver step. Subsequent frames consume stored vertices
  (`AeroDyn_Driver_Subs.f90:351-360,1940`, `AeroDyn_IO.f90:2739-2740`,
  `AeroDyn_Inflow_C_Binding.f90:2732`). The similarly named OpenFAST
  routine with iShape is separate
  (`modules/openfast-library/src/FAST_Subs.f90:4016,4082`).

For n mesh nodes there are n+2 norms and 66n point writes (two components
each). With c nodes inside the cylinder there are 66c angle evaluations.
An illustrative three-blade rotor with 145 nodes per blade stores
3 × 145 × 66 × 2 × 4 = 229,680 coordinate bytes, excluding descriptors.
This is a size example, not a timing result.

## 2. Interface and placement

The public module procedure in `AeroDyn_IO.f90:21,2796-2804` retains
the following positional order, including tip before root.

| Argument | Contract |
| --- | --- |
| M | MeshType IN. Read NNodes and the ReKi position pointer (3,n). Use reference positions only (`ModMesh_Types.f90:109,122`, `AeroDyn_IO.f90:2820-2825`). |
| BladeShape | AD_VTK_BLSurfaceType INOUT. Its sole field is allocatable SiKi AirfoilCoords (`AeroDyn_Types.f90:107-109`). Allocate (2,66,n), lower bounds one. Overwrite every component on a completed fill. |
| tipNode, rootNode, cylNode | IntKi IN, one-based position columns. All must be addressable. The caller's choices are not constants of the helper. |
| errStat, errMsg | IntKi OUT and CHARACTER(*) OUT. Preserve the caller's length. See the undefined-state issue below. |
| BlChord | Optional ReKi IN assumed-shape vector. If present, read elements 1 through n in dummy order. Extra elements are ignored (`AeroDyn_Types.f90:193`, `AeroDyn_IO.f90:2834-2836`). |

| Work | Placement and reason |
| --- | --- |
| Setup, AllocAry, SetErrStat and abort check | HOST Fortran. Preserve allocation ownership, error text and early return (`AeroDyn_IO.f90:2816-2818`). |
| Geometry and two point loops | HOST plain C++. L1 is span-sized work, L2 is initialization only, L3 has host inputs and consumers. L4 keeps the NWTC dependencies on the host. |
| Surface writer | HOST and outside this unit. It consumes the stored geometry later. |

Zero host/device bytes per call and per step. The host reads 3n ReKi
position values and optionally n ReKi chords as logical inputs. The
allocated result occupies 528n bytes. No device handle or persistent copy.

## 3. Arithmetic and loop order

Class B for defined geometry. Preserve assignment boundaries, source
parentheses and noncontracted arithmetic (`AeroDyn_IO.f90:2805-2807,2812-2859`).
Let d(i) be TwoNorm(position(:,i) minus position(:,root)). Compute the
difference and sqrt(dot_product(v,v)) in the selected ReKi kind
(`NWTC_Num.f90:6448-6472`) then assign to SiKi. Let L=d(tip), C=d(cyl),
F=0.22*L and G=L-F. For every node use the following sequence.

1. For d<=F, r=d/F, chord=(0.06+0.02*r)*L and pitch=0.25+0.125*r.
   Otherwise chord=(0.08-0.06*(d-F)/G)*L and pitch=0.375.
   Preserve the subtraction G and the division order.
2. If present, BlChord(i) replaces only chord, after the scaling law.
3. For d<=C, halve chord in SiKi. At each j=1..66 set x=yc(j),
   y=xc(j)-0.5, angle=atan2(y,x). Store half-chord times cos and sin
   respectively. Otherwise use x=yc(j), y=xc(j)-pitch and store
   chord*x, chord*y. Keep both trailing-edge points. The zero-based
   flat offset for component k=1,2 is (k-1)+2*((j-1)+66*(i-1)).

SiKi is always R4, including lengths, pitch, ratio, trig arguments,
results and stored coordinates. ReKi and default real change with build
(`SingPrec.f90:72-82`, `cmake/OpenfastFortranOptions.cmake:139`).
Pass the default-real S809 arrays and sensitive constants from Fortran
in their build kind. In R8 preserve mixed-kind promotions before narrowing.
Avoid replacing atan2 and trig with vector normalization, or using
double intermediates throughout. No parallel reduction is needed.

## 4. Ownership and error semantics

The shim should keep the original Fortran signature and OFF branch.
Use the existing decision #17 views only for the duration of a call.
In overlay 7334d62 see `src/modules/aerodyn/views/AeroDyn_Views.f90:678-689`
and `src/modules/nwtc-library/views/ofk_views_base.f90:125-131`.
Obtain the output view after allocation. Noncontiguous Position has no
direct data pointer in the view. Pack it on the host or retain the
Fortran path. Handle strided BlChord independently with explicit presence
and a contiguous temporary where needed. Do not retain pointers.

AllocAry zeroes a successful allocation. Already allocated storage causes
a fatal allocation status and specific text, with no automatic resize
(`NWTC_IO.f90:973-999`). The helper passes its own INTENT(OUT) status
and message to SetErrStat without initializing either. On local success
SetErrStat writes neither and the helper tests the undefined status.
On failure SetErrStat reads the previous aggregate and can append stale
text (`AeroDyn_IO.f90:2802-2803,2816-2818`, `NWTC_Base.f90:92-109`).
AbortErrLev defaults to fatal and is mutable (NWTC_Base.f90:56).
The parent initializes its own outputs but passes local temporaries
(`AeroDyn_IO.f90:2622-2628,2669,2680,2687-2689`). Seeding the actuals
does not define an INTENT(OUT) value on entry.

Keep these operations in the shim and characterize the raw oracle first.
Do not silently initialize the pin, declare success strings normative,
or turn an early return with only zeroed storage into a numerical pass.
A deterministic error-policy correction would require a separate decision.

## 5. Fusion

No candidate meets F1. The scalar temporaries are already local to each
node and the output remains live across frames. Keep the two original
branches and order (F2, B). There is no serial cursor to replace (F3).
Keep setup, the profile move, mesh construction and later file output
separate (F4). F5 has no new fused implementation to toggle.

## 6. Audit and L0 differential plan

Run all numeric cases against two separately named copies of the pin
first. Share the original NWTC and AeroDyn types, not allocations. Then
compare pin vs overlay through the same public Fortran procedure. Use
independent meshes and fresh shapes except where the fixture requires
reuse. The following are planned cases, not measurements.

| ID | Stimulus | What must be checked |
| --- | --- | --- |
| V01 | Straight n=5, axial distances [0,10,20,50,100], caller indices (5,1,3), asymmetric positive chords | First three cylinders, last two airfoils. Supplied chord is halved only on cylinders. Inspect j=1,33,66 and compare every point. |
| V02 | Same mesh without BlChord, then with an unallocated allocatable actual passed to the optional nonallocatable dummy | Both use the default scaling. Compare all 660 components. Distinguish absent from a present vector of zeros. |
| V03 | L=100, C=0 (cyl=root). Place nodes at nearest(22_SiKi,-1_SiKi), 22 and nearest(22_SiKi,1_SiKi), plus the tip | Both scaling arms, including airfoils inside F. Run with and without chords. Confirm distances after narrowing. Check the <= guard by a branch witness if both expressions round alike. |
| V04 | L=100, C=30. Use neighbors immediately below and above 30 in SiKi and two different nodes exactly 30 away. Shuffle the interior columns | Both ties are cylinders. A lower index may be outside C and a higher index inside. No index cutoff. |
| V05 | Translated 3-D mesh with root in the middle, tip in column 1, an interior point beyond the tip and a repeated root position | Use Euclidean distances from the nominated root. Check all three axes, no radial sorting or clipping. Compare a second mesh with displacement and orientation changed but positions fixed. |
| V06 | n=2 and 3 with increasing radius and caller indices, then n=4 | All cylinders for the first two meshes. For n=4 only the tip is an airfoil. Include a direct call with cyl=tip. |
| V07 | Distinct fractional, positive zero, negative zero and negative chord values, including values between neighboring R4 numbers in R8 | Helper-level robustness only. Preserve sign bits, narrowing and pitch-axis selection. No absolute value, clamp or chord-based pitch. |
| V08 | Longer chord actual with nonunit lower bound, then a strided section. Associate Position with a valid strided (3,n) target | Compare against packed logical copies. Preserve unused elements, input bytes, bounds, association and surrounding guards. |
| V09 | Non-axis-aligned R8 positions with small offsets from a large common translation, plus R4 cases at representable scales | Subtract before rounding lengths. Verify both S809 tables, atan2 argument order, half-chord factor and default-kind literal promotions in each build. |
| V10 | Interleave independent blades A/B/A with different lengths and chords. Deallocate A's coordinates before intentional fresh reuse | Correct allocation bounds and 132n stores on each successful fill. No cross-instance state or stale view. |
| V11 | Seeds 1 and 7, 200 valid meshes per seed per build, including n=145, shuffled indices, repeated radii and both chord modes | Log seed, case and first mismatching (component,j,i) with raw bits. Reject empty dumps. Keep L>0, finite intermediates and addressable columns. |

**Status probes, run separately.** These block a blanket R2 claim
until the oracle behavior is understood.

| ID | Probe | Interpretation |
| --- | --- | --- |
| E01 | Repeat V01 with backing storage initially zero, below abort, at abort and above it. Vary text patterns and lengths including 1 and ErrMsgLen. | Record raw status, full padded bytes, result allocation and whether geometry was filled in each executable. Detect stale reads. No seeded value is a specified result. |
| E02 | Preallocate matching and mismatched bounds with nonzero sentinels. Also call twice on the same object without deallocation. | Check allocation failure, storage retention, unchanged payload and any text truncation. The allocator has a fatal branch. The outer status/message remain diagnostic. |
| E03 | If feasible, inject allocation failure only in an isolated test double, with the object initially unallocated. | Check no fill on fatal return and record the requested-byte path. Do not exhaust memory. Label injection separately from pin evidence. |
| E04 | n=1 or distinct root and tip with coincident positions, with and without a chord | L=F=0 allows 0/0 before optional replacement. Isolate IEEE flags/trap behavior. No promised finite answer. |
| E05 | n=0, disassociated positions, out-of-range indices or a short present chord | Invalid accesses at lines 2820-2825 or 2835. Exclude from ordinary L0. Bounds-check only in isolated negative probes. No invented recovery behavior. |

**Caller checks, separate from direct L0.** I01 covers WrVTK=0 and an
already allocated surface (skip). I02 supplies valid profiles (move,
source unallocated, no default call). I03 supplies missing profiles
and valid properties on a second rotor, counts fallback calls and
checks vertices against direct calls. I04 compares a first frame and
a later frame with WrVTK=2 for stable names, topology and coordinate
payload, checking no regeneration. A line-only output is insufficient
evidence of a surface write.

**Acceptance.** For each CPU configuration require identical allocated
state, rank, lower/upper bounds and all 132n SiKi component bit patterns
including signed zeros for completed valid fills. Verify input preservation
and no writes to other objects. Require independent geometric witnesses
(e.g. nonzero chord at the root gives the expected radius) alongside the
pin so that two zeroed buffers cannot pass. Record all error-field
differences. Undefined observations are neither normative outputs nor
waivers. If the pin self-check is unstable, isolate the case and report
the gap before scoring the port. Never compare R4 against R8.

Mutation controls should detect swapped x/y or atan2 operands (V01),
wrong stride (V08), ignored chord (V01/V02), an index-based cylinder
guard or strict inequality (V04), and premature R4 casts (V09).
For F equality, verify branch coverage even if no bit changes. Log
surviving mutants explicitly.

## 7. Inventory and reproducibility

Run `scripts/kernel-inventory.py --md` on the pin with `--wake-re` extending
the default pattern by `|\bNNodes\b|\bN\b`. This counts the outer node loop
and both fixed 66-point loops. The reported DEVICE hint, depth 2,
three loop sites, one allocation and no OpenMP directives do not imply
wake scaling. The call path above overrides the hint. The literal scan
with `scripts/literal-kinds.py` flags the tables at 2814-2815 and default
real coefficients at 2822,2828,2831. A scoped read at 2796-2862 shows
no epsilon/tiny guard, merge, cursor, recursion or OpenMP reduction.
The fixed N=66 is unrelated to the mesh node count.

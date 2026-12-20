# FVW projected rotor radius

The maximum need not occur at a blade tip. The two disk axes come
from rows 2 and 3 of hub Orientation, narrowed from R8Ki to ReKi
before the projections (ModMesh_Types.f90:122,136 and
AeroDyn_IO.f90:43–59 on 12fa3fc).

AeroDyn.f90:2561 invokes Calc_WriteOutput. With blades and FVW,
AeroDyn_IO.f90:125–141 calls Calc_MaxRadius once per output evaluation.
The BEMT path reads its own radii. Consumers include area, torque
coefficient and tip-speed ratio (328,409,597). The call count per
step follows the solver's output evaluations.

L1–L4. The inventory classifies this as host work. For B blades
of N stations, B synchronous calls each read 3N position components,
the hub point, two axes and the running maximum. Three blades of
100 stations read 7200 bytes of R8 station data per evaluation.
Fortran owns all meshes. There are zero device transfers. Keep
the pure API and avoid forming a new 3 by N by B array.

F1–F5. Compute displacement, two dot products, square root and
running maximum together in the original station order. Class B,
contraction off, no squared-radius shortcut. No fusion with speed
or the BEMT reduction. Empty meshes must not dereference a position
pointer. [Audit probes](../tests/aerodyn-calc-max-radius/unit.md).

## Remaining Job 4 inventory after unit 10

The pinned kernel inventory and source inspection identify these
remaining decisions. Internal helpers are grouped with the caller.

| Pin file and lines | Work remaining |
|---|---|
| AeroDyn_IO.f90:43–82 | Projected radius first. Calc_Omega and Calc_Chi0 are scalar helpers. Preserve the zero-norm test and acos clamp when assessing them. |
| AeroDyn_IO.f90:86–604 | Existing partial output port. Review remaining BEMT radius reduction and rotor calculations separately. |
| AeroDyn_IO.f90:606–1507,1509–1864 | File orchestration, primary parser, blade row conversion and tail-fin input. Retain formatted reads, legacy diagnostics and cleanup in Fortran pending an I/O design. |
| AeroDyn_IO.f90:1866–2302,2695–2793 | Summaries and VTK writer calls. Maintain file formats and name ordering. |
| AeroDyn_IO.f90:2318–2692,2796–2937 | Existing channel, surface and angle work. The general scalar Lagrange helper remains callable. |
| AeroDyn_AllBldNdOuts_IO.f90:208–1660 | Four routines already have port work. Audit residual code with their existing cards. |
| AeroDyn_IO_Params.f90 | No standalone executable procedure in the inventory. |
| AeroAcoustics_IO.f90:58–817 | Coordinate ownership with AeroAcoustics before changing this shared surface. |

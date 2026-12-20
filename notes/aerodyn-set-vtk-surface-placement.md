# VTK tower radii at initialization

The physical top used for scaling is station N-1. The last station
still receives a radius. Even in R8, the distance is rounded to SiKi
before multiplying by the single-precision taper.

On pin 12fa3fc, AeroDyn_Inflow.f90:123–126 calls AD_SetVTKSurface
when WrVTK is positive. A previously allocated surface returns
immediately (AeroDyn_IO.f90:2630–2632). The surface writer consumes
TowerRad at AeroDyn_IO.f90:2723–2725. The inventory classifies
AD_SetVTKSurface (2611–2692) as HOST. This is a setup operation.

L1–L4. Use one synchronous host call per nonempty tower. For a rotor
with N tower stations, read 3N ReKi coordinates (ModMesh_Types.f90:122)
and write N SiKi radii (AeroDyn_Types.f90:114), or 16N logical bytes
in R4 and 28N in R8 plus scalar arguments. A 100-station R8 tower
uses 2800 bytes. Fortran retains the mesh and all output allocations.
There is no device state, handle or per-step transfer.

F1–F5. Keep distance and taper together for each station, class B
(AeroDyn_IO.f90:2654–2657). Reuse the VTK blade distance helper. The pin takes the square root
of the dot product in each precision (NWTC_Num.f90:6448–6472).
Keep the one-time diameter and taper calculations in Fortran
(2646–2653), including default literal kinds and assignment rounding.
Do not combine across rotors or across the profile move and fallback
(2668–2682). Preserve allocation order, messages and ownership.

[Audit and test cases](../tests/aerodyn-set-vtk-surface/unit.md).

# Blade input angle conversion

An override warning does not clear the supplied angle. The exact
all-zero curvature test does, regardless of projection. Pass D2R
from the initialized library, preserving ReKi (NWTC_Num.f90:46,
5436–5453 on 12fa3fc).

ReadInputFiles calls ReadBladeInputs once per blade at setup
(AeroDyn_IO.f90:655). The row conversion and early exits at
1642–1665 must finish before any conversion. The flag computed at
1671 and consumed at AeroDyn.f90:397–407 selects later recalculation.
APM_BEM_Polar is 2 (AeroDyn_Types.f90:69–71).

L1–L4. The inventory places AeroDyn_IO.f90:1509–1698 on the host.
For B blades of N stations, O(BN) work once, zero bytes per step.
Each host call reads two angle arrays and the curvature array and
writes two angles, at most 5N ReKi words before any reset. Three
100-station blades use up to 12,000 logical bytes in R8. Fortran owns
all arrays, units and messages. There are no device buffers.

F1–F5. Use one C binding with separate loops for both degree products
and an exact zero scan, class B. Keep the original order of products,
the flag and warning, then the conditional reset (1667–1680).
No conversion inside the read loop. No fusion with setCantAngle
across validation. Preserve the original OFF block.

[Audit cases](../tests/aerodyn-read-blade-inputs/unit.md).

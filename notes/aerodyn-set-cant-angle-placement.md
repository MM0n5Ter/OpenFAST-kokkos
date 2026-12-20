# Cant angle at blade initialization

Keep the three-point derivative on the host. Both endpoints evaluate
the same kind of polynomial as the interior, at a different abscissa.
Retain the Fortran trigonometric operations to preserve runtime rounding.

The pin 12fa3fc reads the blade columns and selects automatic calculation
for polar projection or a missing angle column (AeroDyn_IO.f90:1668–1674).
AeroDyn.f90:397–407 calls setCantAngle once per selected blade after
validation (4663–4669). Mesh orientation uses BlCrvAng at 1438.
The inventory for AeroDyn_IO.f90:2874–2937 identifies two host routines.
Neither runs per time step. For B selected blades of N stations the cost
is O(BN), e.g. 300 angles for three 100-station blades.

L1–L4. The caller owns all arrays (AeroDyn_Types.f90:188–193).
One synchronous host call reads two N-element vectors and writes one
N-element slope vector, 3N times sizeof(ReKi) logical bytes. There are
zero device transfers, handles or persistent buffers.

F1–F5. Use one host call with separate root and tip evaluations
around a contiguous interior loop (AeroDyn_IO.f90:2897–2914),
class B. This keeps endpoint selection out of the vectorized loop. Evaluate the three terms
in source order (2933–2935), without contraction or precomputed
reciprocals. Keep dfdxOfLagrangeInterpolant callable for arbitrary x.
Do not combine the slope with the array atan2 or fuse across input
validation. The original mid-chord and angle assignments stay in
Fortran (2888–2891, 2917).

[Audit and probes](../tests/aerodyn-set-cant-angle/unit.md).

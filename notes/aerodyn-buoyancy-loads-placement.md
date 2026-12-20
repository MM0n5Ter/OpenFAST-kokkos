# Buoyancy and nacelle drag frame conversions

## Call graph and placement

Pin 12fa3fc. AeroDyn.f90:2561 calls Calc_WriteOutput. The common
output path (AeroDyn_IO.f90:145) covers all wake models.
MHK enables tower (180–194), hub (197–210), nacelle (213–223)
and blade (281–298) buoyancy. NacelleDrag independently enables
nacelle drag (226–237). The combined guard at 240–251 publishes
existing global totals directly.

L1–L4. Reuse the unit 14 host binding. Per MHK output evaluation
there are NTwOuts + 2 + min(numBlades,AD_MaxBl_Out)*NBlOuts
pairs, plus one for drag when enabled. Each call reads a 3 by 3
R8Ki orientation and two ReKi vectors, then returns six ReKi
components. Kinds follow ModMesh_Types.f90:130–138 and
AeroDyn_Types.f90:604–609. No device transfers, scratch arrays
across calls or new ABI entries.

## Fusion and equivalence

F1–F5. Fuse only force and moment with the same frame and guard.
Preserve TwOutNd and BlOutNd order. Use BladeMotion rather than
orientationAnnulus for blade buoyancy. Leave both hub temporaries
live for integration (338–339), including their original zero
initialization without MHK. Never recompute NacFi or NacMi
from local loads. Class B on finite physical inputs with the
same double dot-product order and narrowing as unit 14.

[Checks](../tests/aerodyn-buoyancy-loads/unit.md).

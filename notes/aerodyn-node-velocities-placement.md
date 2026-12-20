# Tower and blade node velocities

Pin 12fa3fc. AeroDyn.f90:2561 invokes Calc_WriteOutput. The common
output path (AeroDyn_IO.f90:145) selects tower nodes via TwOutNd
(163–170) and blade stations via BlOutNd (254–271). Hub and
buoyancy computations are separate. The reverse transform at
447 belongs to the BEMT induction path and is outside this unit.

L1–L4. Host calls per evaluation are NTwOuts plus
min(NumBlades,AD_MaxBl_Out)*NBlOuts. Each selected node uses
nine R8Ki matrix entries and two or three ReKi vectors, with
six or nine local results. No persistent state or device copies.
See ModMesh_Types.f90:136–139 and AeroDyn_Types.f90:379,572–574.

F1–F5. Fuse vectors per selected node. Tower inflow and structural
velocity share TowerMotion orientation. Blade inflow, disturbed
inflow and structural velocity share orientationAnnulus, which
can differ from BladeMotion orientation. Leave selection, index
limits and channel writes in Fortran. Preserve XYZ order, no
contraction and a single ReKi conversion at the end of each
double dot product. Class B on finite physical inputs.

[Evidence](../tests/aerodyn-node-velocities/unit.md).

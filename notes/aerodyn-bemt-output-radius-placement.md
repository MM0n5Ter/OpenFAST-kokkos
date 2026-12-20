# Non-FVW rotor output radius

## Call graph and placement

Pin 12fa3fc. AeroDyn.f90:2561 calls Calc_WriteOutput. In
AeroDyn_IO.f90:125–141 the zero-blade case returns zero speed
and radius. FVW uses projected geometry. All other wake modes
scan BEMT_u(indx)%rLocal, including WakeMod_none. The caller
selects the time sample (98). Rotor area (328) and coefficients
(406–409) depend on the maximum.

L1–L4. BEMT_Types.f90:193 declares an allocatable rank-two ReKi
array. BEMT.f90:447 allocates nodes by blades. For each output
evaluation, one synchronous host call reads B*N values and returns
one scalar. No device copy, new allocation or persistent state.
Use the actual leading dimension and start at (1,1), including
for oversized arrays. Skip the call for empty bounds.

## Fusion and equivalence

F1–F5. Preserve blade-major and then node order, positive zero
initialization and Class B results for finite physical radii.
No squared-radius shortcut. Do not fuse with coefficient evaluation
across the common output routine, or with the FVW mesh calculation.
Leave sample selection, omega and time integration to Fortran.
No dynamic inflow kernel participates.

[Direct and driver probes](../tests/aerodyn-bemt-output-radius/unit.md).

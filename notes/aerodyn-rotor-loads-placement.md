# Hub and blade-root load transformations

## Call graph and placement

Pin 12fa3fc. AeroDyn.f90:2561 invokes Calc_WriteOutput.
AeroDyn_IO.f90:145 calls the common output routine for all
wake modes. Lines 338–359 transfer and sum blade loads in order.
Lines 361–377 publish global loads, transform them to the hub
frame and compute rotor power. Lines 381–398 transfer to every
root before transforming the roots with output slots.

L1–L4. One synchronous host call per hub and one per reported
root per evaluation. Even with zero blades, the hub calculation
must run. Each call reads nine R8Ki matrix entries and six ReKi
components and writes six ReKi values. ModMesh_Types.f90:130–138
defines the mesh kinds. No device copies or persistent storage.

## Fusion and equivalence

F1–F5. Fuse each force and moment pair after the corresponding
mesh transfers. Both use the same direction cosine matrix.
Class B for finite physical inputs. Preserve column-major indexing,
the inner product order and conversion to ReKi after each completed
R8Ki dot product. No contraction. Keep the global frame accumulation,
per-blade power, channel mapping and rotor power in Fortran.
In particular the power calculation consumes the rounded moment.
Do not move work across the mapping calls or merge distinct frames.

[Validation](../tests/aerodyn-rotor-loads/unit.md).

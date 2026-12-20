# Disk-average wind and per-blade power

## Call graph and placement

Pin 12fa3fc. AeroDyn.f90:2561 invokes Calc_WriteOutput.
AeroDyn_IO.f90:125–145 selects speed and calls the common outputs.
Lines 330–333 rotate disk wind once, even without blades. Lines
338–358 transfer each blade load, accumulate global force and
moment and project the current blade moment when a channel exists.
AeroDyn_IO_Params.f90 declares four BAeroPwr slots.

L1–L4. All inputs are on the host. One wind call reads nine R8Ki
matrix elements and three ReKi components, returning three ReKi
components. Each reported blade reads the first matrix row, a
ReKi moment and omega and returns one ReKi scalar. No device work,
mesh ownership changes or persistent state.

## Fusion and equivalence

F1–F5. Keep the wind call separate from the mesh transfers. Fuse
the blade projection with its power multiplication inside the
existing slot guard. Only tmp(1) is read before the next assignment
or the hub transformation at line 367. Do not combine contributions
across blades. Preserve the transfer calls for unreported blades.
The hub matrix is R8Ki, the wind and moment are ReKi
(ModMesh_Types.f90:130–138, AeroDyn_Types.f90:592). Class B for
finite physical inputs. Accumulate in double in column order,
round the axial moment to ReKi and then multiply by signed omega.
Do not contract the dot product.

[Checks](../tests/aerodyn-hub-wind-power/unit.md).

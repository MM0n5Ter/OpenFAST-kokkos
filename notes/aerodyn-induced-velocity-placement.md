# Global induced velocity for BEMT output

Pin 12fa3fc, AeroDyn_IO.f90 lines 440–449 in Calc_WriteOutput_BEMT.
AeroDyn calls Calc_WriteOutput at AeroDyn.f90 line 2561. The non-FVW
path updates Vind_i for every node of the first three blades even
with NBlOuts zero. FVW has a separate wing gather. The local BNVIndx
and BNVIndy channels are independent. No DBEMT state is touched.

L1–L4. Each active blade has N = BladeMotion(k)%NNodes. Its contiguous
arrays contain four ReKi inputs and nine R8Ki orientation elements
per node and three ReKi outputs (AeroDyn_Types.f90 lines 574 and
591). Use one host call per nonempty blade. No persistent allocation,
synchronization or device traffic.

F1–F5. Keep the sample index, blade limit and node count in Fortran.
Compute (-Vx*a, Vy*a', 0) in ReKi then multiply the row vector by
the annulus matrix, reading consecutive rows within each column.
Preserve the zero term and double accumulation with contraction off.
Class B for finite physical inputs. See [unit card](../tests/aerodyn-induced-velocity/unit.md).

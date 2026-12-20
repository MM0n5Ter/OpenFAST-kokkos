# Rotor speed and mean skew • Job 4 placement review

## Call graph and placement

On 12fa3fc AeroDyn.f90:2561 calls Calc_WriteOutput. For nonempty
FVW rotors AeroDyn_IO.f90:125–150 uses Calc_Omega once after the
projected radius. The common outputs consume speed before the FVW
branch (328–409). Calc_WriteOutput_FVW uses Calc_Chi0 once for
RtSkew (591–600). There is no per-node loop in either helper.
The non-FVW path reads omega from the selected BEMT input.

L1–L4. Both helpers belong on the host. The first reads three ReKi
speeds and three R8Ki direction cosines. The second reads four ReKi
values. Each returns a scalar. No persistent storage or transfers.
Separate foreign calls can cost as much as a three-element dot
product. Measure the public boundary before replacing either body.

## Fusion and equivalence

F1–F5. Class B on finite physical inputs. No fusion of the two
calls across common outputs. Combining the speed with the per-blade
radius call would repeat it and alter the existing pure API.
Keep the degree conversion and the separate SiKi check for RtTSR
at the caller (AeroDyn_IO.f90:592–599).

* Calc_Omega (62–65) takes row 1 of the column-major orientation
  matrix. RotationVel is ReKi and Orientation is R8Ki
  (ModMesh_Types.f90:136–138). Accumulate in R8Ki even in R4.
* Calc_Chi0 (68–82) uses sqrt of the ordered dot product
  (NWTC_Num.f90:6448–6474). EqualRealNos4/8 (1613–1678)
  compare with an inclusive, magnitude-dependent tolerance.
  Pass the kind-specific tolerance from Fortran. Clamp both
  signs before acos and skip division entirely near zero.

[Isolated feasibility probe](../tests/aerodyn-rotor-scalars/unit.md).

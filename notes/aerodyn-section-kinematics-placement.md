# Selected blade section velocities and angles

Pin 12fa3fc AeroDyn_IO.f90 lines 467–475 and 554–562. The BEMT
and FVW paths each report the local induced pair and three angles.
These are selected outputs only. Unit 18 computes a separate global
vector over all nodes. Retain the blade cap, station and sample
selection, wing mapping and channel indices in Fortran.

L1–L4. Per evaluation the host visits at most 3 × 9 selected sections.
Pass scalar ReKi inputs by value and write five ReKi outputs per call.
No additional state, allocations or device traffic.

F1–F5. Both paths multiply local speeds by their induction factors
with a negative axial sign. Keep BEMT's phi minus theta, positive
modulo and strict greater-than-pi test (NWTC_Num.f90 lines 4451–4495,
5452–5475). Use the initialized Pi, TwoPi and R2D of the active kind.
FVW uses BN_alpha directly even outside the BEMT range. Class B for
finite physical inputs. [Evidence](../tests/aerodyn-section-kinematics/unit.md).

# Polar frames for all-blade nodal output

Pin 12fa3fc AeroDyn_AllBldNdOuts_IO.f90 lines 298–300 and 322–329.
The public Calc_WriteAllBldNdOutput computes one hub-to-polar rotation
per physical blade. Eight families of polar channels use rows of the
resulting inertial-to-polar matrix. Requested blade count can be smaller
than physical count. Retain the no-output return before reading the hub.

L1–L4. One host call per active rotor evaluation reads the double hub
orientation and ReKi TwoPi, writing nine ReKi values per physical blade
into the existing R_pi temporary. No device traffic or heap allocation.

F1–F5. Compute azimuth, cosine and sine in ReKi. Multiply the full
rotation by the R8Ki orientation in column-major order, accumulating
in double without contraction and converting once per element. Keep
the existing dispatcher and physical blade ordering. Class B for
finite physical inputs. [Evidence](../tests/aerodyn-nodal-frame/unit.md).

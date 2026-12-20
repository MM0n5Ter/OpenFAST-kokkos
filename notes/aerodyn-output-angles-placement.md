# Rotor and blade output angles

Pin 12fa3fc AeroDyn_IO.f90 lines 273, 416, 455, 512 and 592.
AeroDyn.f90 line 2561 calls Calc_WriteOutput. BEMT uses psi_s and
chi0 at indx. FVW leaves blade azimuth alone and derives skew from
Calc_Chi0. Tail angle is optional. Cant uses the existing BlOutNd
order in both paths. AeroDyn_IO_Params defines three azimuth and
27 curvature slots. The zero-blade BEMT branch sets skew to zero.

L1–L4. One host call per rotor with up to 32 ReKi values, one
conversion factor and two counts. Fixed local storage, no device
traffic or persistent state.

F1–F5. Gather only enabled inputs. Convert radians in ReKi with
the NWTC R2D factor before positive modulo by 360 for azimuth.
Other channels keep their sign and turns. Preserve the existing
skew calculation, selection limits and scatter sites. Class B
on finite physical inputs. [Evidence](../tests/aerodyn-output-angles/unit.md).

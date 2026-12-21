# Rotor speed, area, power and FVW tip speed ratio

Pin 12fa3fc AeroDyn_IO.f90 lines 125–140, 327–328, 373–377,
405–408, 513–517 and 594–598. Keep the original radius and speed
sources including the no-blade branch. The blade-to-hub transfers
between the speed and torque writes neither consume the two output
slots nor return early. The first downstream use of area and power
is in the rotor coefficients. The FVW path uses the same omega,
radius and axial speed with no intervening changes.

L1–L4. One host call after hub torque is available per rotor evaluation.
Six ReKi inputs, an integer divide flag and four ReKi outputs.
No allocation, synchronization or device traffic.

F1–F5. Use the NWTC conversion constants, square radius before
multiplying by pi and use the already rounded hub torque. Preserve
the original single precision EqualRealNos decision in Fortran
(NWTC_Num.f90 lines 1613–1644). Avoid division on the inactive
path. Keep the independent BEMT TSR and zero-blade rules. Class B
on finite physical inputs. [Evidence](../tests/aerodyn-rotor-summary/unit.md).

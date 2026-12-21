# Blade station clearance reporting

Pin 12fa3fc AeroDyn_IO.f90 lines 299–325. AeroDyn.f90 line 772
allocates AllOuts with lower bound zero. Lines 788 and 792 allocate
clearance arrays only for active influence models. Tower distance
and nearest support member are determined upstream at 6065 and
6685. This unit handles only selection and the minimum for reporting.

L1–L4. Up to three blades, nine one-based station indices per blade.
Each blade passes the active contiguous column(s), station and output
tables and AllOuts. The output table holds direct zero-based offsets.
No allocation or device transfers.

F1–F5. Keep allocation guards in Fortran and call the host function
only for a nonempty selection with an active model. A single model
copies selected values. With both active, compare tower first and
support second. Preserve signed distances, station order, inactive
channels and the blade cap. Class B for finite physical inputs.
[Evidence](../tests/aerodyn-node-clearance/unit.md).

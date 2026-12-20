# Job 4 · remaining I/O work and nodal channel selection

## 0. Recommendation and inventory

Start with a differential oracle for the private BldNdOuts_SetOutParam
through public AllBldNdOuts_SetParameters. A good first witness is the
difference between a disabled channel and its negative spelling. The
ordinary lookup discards the sign for disabled and unknown requests
(overlay src/modules/kokkos/src/aerodyn-setoutparam/setoutparam.cpp,
ofk_set_out_param_lookup). Nodal processing needs that sign before
applying the mask. Direct substitution would change names and errors.

All unqualified line numbers below refer to 12fa3fc, under
modules/aerodyn/src. IO means AeroDyn_IO.f90 and ND means
AeroDyn_AllBldNdOuts_IO.f90. Overlay review starts at 7334d62 plus
the local VTK and BEMT edits. The progress tracker groups four files
with 7,919 physical lines. The two executable AeroDyn output modules
have 22 top-level procedures, counting internal helpers inside their
parents. Four have ported work, including the local VTK loop. The
other 18 are grouped below. Counts describe scope, not percent complete.

| Pin sites | Count | Placement and decision |
|---|---:|---|
| IO 86–604, 2318–2603, 2796–2862 and ND 272–1302 | 4 | Existing ordinary and nodal output, channel lookup and VTK work. Preserve shims and OFF. |
| ND 1437–1660 | 1 | First choice. Host channel lookup with a bounded table and observable public caller. |
| ND 208–263, 1307–1422 | 2 | Follow with header construction and node selection. Leave internal formatted I/O, list-directed reads, allocations and error propagation in Fortran initially. |
| IO 2611–2692, 2695–2745, 2748–2793 | 3 | Possible later tower-radius loop at 2642–2661. The pin uses NNodes−1 as top even when the guard only requires NNodes>0. Characterize short and coincident towers before any port. Keep move_alloc and NWTC writer calls on host. |
| IO 43–59, 62–65, 68–82 | 3 | FVW output helpers at 139–140 and 592. Radius scans blade nodes, the others are scalar. Preserve PURE contracts and reduction/zero guards. Measure call cost before a separate ABI crossing. |
| IO 2874–2919, 2923–2937 | 2 | Cant and derivative calculations, called conditionally at AeroDyn.f90:404. Coordinate with the setup work first. Overlay Aero_Dyn_Setup_Linear/AeroDynSetup.cpp:7369–7397 already has versions beside the unapplied job4-AeroDyn_IO.patch. |
| IO 606–692, 695–1507, 1509–1698, 1700–1794, 1798–1864 | 5 | Host input parsing, legacy handling and blade/tail-fin setup. Coordinate with the setup patch owner. |
| IO 1866–2200, 2205–2302 | 2 | Host summary writers. Freeze formatted records before any change. |

AeroDyn_IO_Params.f90 (2,497 lines, generation note at 11–12) contains
tables, not an independent kernel. AeroAcoustics_IO.f90 (819 lines,
58–817) needs coordination with the AeroAcoustics implementation in
src/modules/AeroAcoustics. Exclude it from the 22 procedures. Keep
driver, ADI binding, FVW and registry work outside the proposed unit.

## 1. Call path and sizes

AeroDyn.f90:425–428 calls SetParameters per rotor. Line 1688 calls
AllBldNdOuts_SetParameters after ordinary channel selection. ND
1333–1419 clamps blade count, allocates the node array and parses
ALL, TIP, ROOT or a numeric list. Only a positive product of channel,
node and blade counts calls the private routine. It runs at most once
per rotor during this setup and zero times per solver step.

For C requests, B selected blades and N selected nodes, lookup has C
iterations over a 169-name search table and 156 possible positive IDs
(ND 197,1460–1537,1628–1657). IO 754 allocates 312 request slots.
ND 240–255 expands names and units into C×B×N entries after ordinary
and acoustic outputs. ND 333–346 uses the same ordering at evaluation
(AeroDyn.f90:2609). For example C=10, B=3, N=145 gives 10 lookups and
4,350 written channels. No lookup per node is needed.

## 2. Boundary and placement

L1–L4 select the host. Work follows requested names during initialization.
Source strings and consumers are on the host. ND 1618–1622 and 1634–1654
require allocation and ordered SetErrStat handling. Zero device bytes
per call or step. Keep public and private Fortran signatures, generated
tables, ownership, names, units and error aggregation. An initial C++
candidate can return one-based table rows and raw signs in a single
batch. Keep the existing ordinary API untouched. Compare a shared
internal search implementation with the pin before reusing it.

## 3. Kernel shape

Serial fixed-width character comparisons, class B for all defined fields.
ChanLen=20 and OutStrLenM1=19 (nwtc-library/src/NWTC_Base.f90:38–39).
Pass actual widths. Preserve Fortran padding, case conversion and the
full-name attempt before retrying a leading M (NWTC_Num.f90:2437–2480).
Use a packed temporary for non-contiguous actuals if needed. Keep
indices, sign and unknown status separate. No persistent C++ state.

## 4. Ownership

The parent owns p%BldNd_BlOutNd, counts and p%BldNd_OutParam. Allocation
starts at index one. Map table row to ID before indexing InvalidOutput
(1:156). The ordinary C++ routine expects a zero-origin mask. Do not
hand it this array by address without translation. Preserve original
input spelling except the prescribed first-character removal. Disabled
IDs still have headers and produce zeros (ND 252–253,343).

## 5. Fusion

No legal or useful cross-call fusion proposed. F1 and F4 preserve the
caller-visible metadata between setup and evaluation. F2 and F3 keep
the exact sequential error order. F5 has no fused path to switch.
The tower fallback and output writers have independent owners and
lifetimes. Do not combine these with channel selection.

## 6. Audit and handoff

The [unit card](../tests/aerodyn-bld-nd-outs-set-out-param/unit.md)
maps the table, prefix, mask, allocation and error cases to proposed L0
tests. Characterize the parent's warning first. ND 1336 can set a warning
that the private routine subsequently clears at 1541–1542.

## 7. Inventory method

Run scripts/kernel-inventory.py with --md on the four files, using
--wake-re 'NumBlNds|BldNd_NumOuts|BldNd_NumNodesOut|nNd' as a span
and channel probe. The resulting DEVICE hints for setup, headers,
span loops and text output reflect loop bounds only. The call path
overrides them. Count top-level procedures from source because the tool
includes nested procedures and omits short helpers such as Calc_Omega.
scripts/literal-kinds.py found no inexact default-kind real literals in
ND. The parent still uses the exact −9999 sentinel at 1319,1372–1395.

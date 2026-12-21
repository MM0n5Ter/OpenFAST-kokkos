# Job 4 · nodal output headers

## 0. Summary

Select AllBldNdOuts_InitOut for the sixth unit. Node varies fastest,
then blade, then channel. The description at ND 206–207 says channel
varies fastest. Follow the executable loops at ND 242–256 and their
consumer at ND 333–343. Retain the severe diagnostic even when no
headers are requested. It depends on total blade nodes at ND 233,
independently of the selected nodes.

Pin references are to 12fa3fc in modules/aerodyn/src. ND denotes
AeroDyn_AllBldNdOuts_IO.f90 and AD denotes AeroDyn.f90. NWTC references
are in modules/nwtc-library/src.

## 1. Call path

AD 592–594 calls AD_SetInitOut once per rotor during initialization.
AD 102–144 allocates header and unit arrays, fills ordinary and acoustic
entries and calls the public ND 208–263 routine. ND 1307–1422 parses
the selected node list. ND 1630–1654 supplies names and units including
disabled channels. Inputs come from AeroDyn_IO.f90 1335–1360. The
selection and header work runs zero times per integration step.
AD 1194 and 2596 size and dispatch the separate numerical output.
AD 7430–7434 also consumes header text during variable registration.

## 2. CPU/GPU boundary

L1–L4 favor host execution. The work is proportional to channel count
times selected blades times selected nodes. It runs at setup, uses
host strings and calls internal formatted I/O. There is no device
state or transfer. Keep allocation, status and SetErrStat in Fortran.
A host helper could fill contiguous output records, using explicit
lengths and the actual first output element. Avoid passing a derived
type or a strided array of components as a flat string buffer.

## 3. Shape

Class B for every byte. For zero-based channel c, blade b and selected
position j, the relative slot is (c * B + b) * N + j. The first
Fortran index is NumOuts + AA%NumOuts + 1 (ND 240). Use node IDs
from BldNd_BlOutNd, keeping order and duplicates. The prefix depends
only on b and j. Consider formatting it once per blade and selected
node with reuse across channels. Measure scratch and call cost.

## 4. Ownership

AD 102–105 owns the allocation. AeroDyn_Types.f90 215–216 declares
two allocatable ChanLen arrays. NWTC_Base.f90 38 fixes ChanLen at
20. ND 210–214 preserves the input-only records, including the unused
RotInputFile. No pointer survives the call. Empty dimensions must avoid
referencing absent arrays. Prefix, suffix and lower-bound guards matter.

## 5. Fusion

F1 excludes fusing channel selection with header generation. The rotor
keeps the metadata and subsequent calls use it. F2 requires exact bytes.
F3 permits the flat slot above in place of INDX. F4 excludes combining
initialization with the per-step writer. F5 has no fused path to toggle.
Prefix reuse within this procedure is local to one call.

## 6. Audit

The [unit card](../tests/aerodyn-all-bld-nd-outs-init-out/unit.md)
maps H01–H07 to ordering, width, overflow, diagnostics, empty dimensions,
direct-only edge inputs and generated lists. ND 249–253 uses I3.3,
a 16-character prefix and fixed-width assignment. NWTC_IO.f90
2238–2245 left-adjusts the I11 blade index. NWTC_Base.f90 92–111
appends the routine name and truncates to caller length.

## 7. Inventory

Run scripts/kernel-inventory.py with --md on ND and --wake-re
'BldNd_NumOuts|BldNd_NumNodesOut|BldNd_BladesOut'. The 56-line
procedure has three nested loops and no OpenMP directives or
allocations. The DEVICE hint follows the bounds. Call frequency and
data ownership determine host placement. scripts/literal-kinds.py
found no inexact default-kind real literals in ND. Local reports
are in build-headers/inventory.md and build-headers/literals.txt.

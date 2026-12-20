# Job 4 · nodal selection at initialization

## 0. Summary

Keep list-directed input in Fortran. Only an incomplete read makes
−9999 terminate the active prefix. On a successful read the same value
is invalid. A range failure must preserve the count the original loop
would have computed before checking bounds. ND references below denote
AeroDyn_AllBldNdOuts_IO.f90 in modules/aerodyn/src at 12fa3fc.

## 1. Call path

AeroDyn.f90 425–428 and 1688 call this public routine once per rotor
during setup. AeroDyn_IO.f90 1335–1360 reads blade count, node text
and channel requests. ND 1333–1357 clamps blades, allocates the node
array even for disabled output, reads a four-character token and folds
case. ND 1359–1406 fills nodes. ND 1410–1419 computes counts and
delegates positive totals to the channel selector. ND 240–256 and
333–346 rely on order and multiplicity. No calls occur per solver step.

## 2. Boundary

L1–L4 favor the host. The three loops scale with blade nodes, run
only at setup, use host arrays and surround Fortran internal I/O.
Leave allocation, TIP, ROOT, error aggregation and channel selection
in Fortran. Move ALL enumeration and numeric prefix and range checks
to plain C++ with no device transfers.

## 3. Shape

Class B for defined results. Generate IDs 1 through N for ALL. For
numeric lists count entries before the first sentinel only if IOS is
nonzero. Record any invalid entry before that boundary without changing
the array. Preserve full count for invalid complete lists. No reduction
or order dependence across separate calls.

## 4. Ownership

The caller owns p%BldNd_BlOutNd and p%BldNd_OutParam. Only the first
NumNodesOut integers are consumed. Do not inspect uninitialized tails
of TIP and ROOT outputs or reference element one of a zero-sized array.
The pin's TIP and ROOT paths assume at least one physical node.

## 5. Fusion

F1 and F2 allow combining the two numeric scans with an invalid flag
if diagnostics stay in Fortran. F3 uses a zero-based offset as the
one-based prefix length immediately before a sentinel. F4 excludes
merging with header generation or the per-step writer. F5 retains the
original OFF path. No device kernel or cross-procedure fusion is used.

## 6. Audit

The [unit card](../tests/aerodyn-all-bld-nd-outs-set-parameters/unit.md)
maps S01–S09 to caps, warning reset, partial input, null fields, slash
termination, duplicate IDs and early returns. WrongNo at ND 1319 is
exact in R4 and R8. Pass its integer value to C++.

## 7. Inventory

scripts/kernel-inventory.py --md on ND with --wake-re
'NumBlNds|BldNd_NumNodesOut|BldNd_NumOuts' reports 116 lines, three
loops, depth one, no OpenMP directive and one allocation. The DEVICE
hint reflects dimension names only. The earlier literal audit of this
same pin found no inexact default-kind real constants.

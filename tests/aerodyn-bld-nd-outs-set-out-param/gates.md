# Job 4 · nodal selector CPU checkpoint

Evidence and commands are in the [unit card](unit.md). This checkpoint
applies to BldNdOuts_SetOutParam behind AllBldNdOuts_SetParameters.

| Gate | Status | Evidence or limitation |
|---|---|---|
| A1 | CPU pass | Four nodal module symbols match in all six direct builds and the independent R8 build. |
| A2 | Scoped | Fortran overlay, shared C++ resolver, linked tests and records. Other worktree edits predate this unit. OFF preprocessing matched the pin after removing blank and comment lines. |
| A3 | CPU pass | 12 ADI and 22 OpenFAST exports, names and ordinals. |
| A4 | CPU pass on tested cases | Both modes match names and units in 18 R6 binaries. Three modified decks also preserve headers and units. |
| A5 | CPU pass for symbols | Corrected OFF archive matches 1,192 symbols, R4 links. All three OFF .mod files match. Raw object bytes differ as documented. |
| A6 | CPU pass | A/B/A caller and multiple-rotor decks. |
| A7 | Inapplicable | No device-owned state. |
| A8, R1 | Partial | Serial and OpenMP CPU results available. CUDA deferred. |
| R2 | Partial | All 75 executable lines and both outcomes of nine explicit guards hit. Combined gcov coverage is 38/46 edges after the zero-length probes. |
| R3 | CPU pass | No new floating-point computation. The parent retains the original list parsing and sentinel. |
| R4 | CPU pass | Strided requests, guarded tails, allocation and bounds checks. |
| R5 | Limited | One stock B1n2 OLAF initialization capture and exact replay. Wider capture coverage remains open. |
| R6 | CPU pass | [17/17 per mode](cpu-r6.csv), six historical fast payload differences against the pin. |
| R7 | CPU pass | [L0 and B1n2](cpu-r7.csv) reproduced at 1, 1 and 4 threads per mode. |
| R8 | Open | No scaled trajectory claim. |
| P1 | Measured | [Host setup timings](setup-results.csv) include allocation and release. |
| P2 | Partial | Two complete process measurements. No per-step size sweep. |
| P3, P5, P6 | Inapplicable to selector | Host initialization only, independent of wake size. No device traffic or allocation. |
| P4 | CPU pass on tested decks | [40 pairs](driver-pairs.csv), both medians below 1.10, one individual pair above 1.10. |
| L1–L4, F1–F5 | Host, no fusion | [Placement](../../notes/aerodyn-bld-nd-outs-set-out-param-placement.md). The caller owns the selected channel metadata. |

## R2 follow-up

The [edge probe](coverage_edges.py) builds the same renamed R8 pin in
a fresh instrumented directory and uses the saved ON caller and candidate.
Run with the original R8 build, build-selection and a fresh output path.
Use Windows GNU tools and git.exe on PATH.

Three new public request lists used a caller message length of zero.
Alpha returned None, -FBN returned Severe, and BAD followed by MM returned
Fatal while retaining the later entry. Both modules and the independent
model matched all 324 bytes. The probe added edge 1 on pin line 1542.
The original gcov data remain untouched. The union uses matching line
and branch numbers in the two reports for identical oracle source.

The eight unobserved edges are 1542 (3), 1618 (1, 2, 4, 6, 8, 12)
and 1660 (1). These locations are the blank message assignment, ALLOCATE
statement and procedure exit. The allocation error guard at 1619 was
exercised by the original preallocated-array fixture. The edge counts
alone do not establish that every remaining compiler path is unreachable.
Keep the R2 limitation and retain both reports under build-selection
in review/coverage and edges. Cost label nodal-selection-edges.

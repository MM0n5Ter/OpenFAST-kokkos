# VTK default blade geometry · acceptance at 7334d62 plus local edits

2026-12-16. Local CPU evidence is complete for the tested paths. The
unit is still open. Read the [unit card](unit.md) chronologically.
The [separate BEMT correction](../bemt/unit.md#off-critical-induction-threshold-2026-12-16)
supersedes the earlier A5 exception. No remote runs were requested.

| Gate | Verdict | Evidence and boundary |
|---|---|---|
| A1 | Pass | 19 AeroDyn_IO global definitions in each matched object and integrated archive. |
| A2 | Scoped | VTK changes AeroDyn_IO.f90, vtk_blade.cpp and ofk_kernels.cmake. Review BEMT separately. The combined working tree spans both units. |
| A3 | Pass for affected DLLs | ADI 12 and OpenFAST 22 named exports with matching table indices. |
| A4 | Pass for tested files | R5 names and content, 18/18 binary channel names and units in each R6 mode. |
| A5 | Pass with BEMT fix | Fresh R8 OFF driver linked, 1,192/1,192 AeroDyn archive module definitions, R4 ON linked. VTK alone on the original HEAD retains the inherited extra definition. |
| A6 | Pass for tested instances | V10 A/B/A, I03, both four-rotor cases. No static per-instance C++ storage. |
| A7 | Inapplicable | No device state. |
| A8 | Partial | Kokkos 5.3.0 Serial and OpenMP built. CUDA deferred. |
| R1 | CPU pass | Six 433-pair comparisons. Each includes 426 fills and seven diagnostic pairs. CUDA deferred. |
| R2 | Partial | V01–V11 and I01–I04, diagnostic E01–E05. Original undefined OUT fields, exceptional inputs and lack of complete gcov evidence preclude full coverage claims. |
| R3 | CPU pass | R4/R8 constants and assignment boundaries, V03, V07 and V09. |
| R4 | CPU pass | Guards, stride, bounds and sentinel checks. Geometry overwrites the output. |
| R5 | CPU pass | [18 calls, 101,772 real32 components, 192 files](r5-results.csv). Integrated R8 also matched 64 files. |
| R6 | CPU pass | [17/17 in each mode](cpu-r6.csv). Strict matched 25/25 files under the stated comparison rules. Fast matched 19/25 and retained all 18 prior fast binary payloads. |
| R7 | Scoped pass | Nonempty direct dumps and six two-frame Helix runs at one and four threads. |
| R8 | Unmeasured | No solver state or wake update in this helper. No trajectory claim. |
| P1 | Measured | [Setup batches](setup-us.csv) include allocation and release. |
| P2, P4 | Local median pass | [20 pairs per case](driver-pairs.csv). MHK 1.0163, elliptic 0.9142, helix 0.9860. Ten pairs exceeded 1.10. No general speedup claim. |
| P3, P5, P6 | Inapplicable to this helper | No GPU computation, transfer, wake scaling or device allocation. |
| L1–L4 | Host | Initialization only, 66 points per span node, host mesh, allocation and consumers. |
| F1–F5 | No fusion | Preserve allocation and error ordering. Stored vertices remain visible across frames. |
| E1 | Recorded | 67 pin lines in scope, 37 loop lines, 67 C++ lines, Fortran diff +28/−4. |
| E2, E5, E6 | Partial | Ledger estimates wall time. Tokens, USD (API-equivalent), active time, human minutes and CPU core-hours unavailable. No local GPU jobs. |
| E3, E4 | Partial | Prompt counts in ledger. Commands ran individually, no unified gate iteration count. |

## Reproduction boundaries

The primary Windows workspace contains build-vtk-analysis, build-vtk-l0,
build-vtk-port and build-vtk-r5. This checkout holds build-vtk, including
fast, det, perf, fomp, r4, the original off, and a5/off. Preserve all of
them. Historical replay commands in the card are for fresh destinations.
Use Windows Python for Windows CMake paths. The PE inspection below used
WSL GNU nm and objdump. Run from this checkout with P pointing at the
primary workspace and T at this unit directory.

```sh
python3 "$T/check_api.py" "$P/build-vtk-port" "$P/build-bemt-full-resume/pin" \
  "$P/build-nodal-main-omp" build-vtk --off build-vtk/a5/off
```

The optional --prior-off flag checks equality with another OFF archive.
Use it only for the historical discrepancy. The pre-fix and corrected
archives intentionally differ. The archived system runs apply to the
VTK candidate before the independent OFF correction. The ON arithmetic
was separately checked across all three CPU configurations.

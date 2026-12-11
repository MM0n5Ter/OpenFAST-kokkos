# AirfoilInfo results

The double-precision port passed its isolated CPU and CUDA checks, the existing UA tests and seven production-driver cases. The CUDA tests launch the AFI lookups on a real H100. Running every AeroDyn time step on the GPU requires integration in caller modules.

| Verification on 2026-12-11 | Result |
|---|---|
| Pinned Fortran oracle | OpenFAST `12fa3fc`, r-test `dfb039d`. Six differential cases exercised 36 initializations and 14,867 pairs of polar and UA queries. Initialized data, finite CPU outputs and diagnostic strings matched bitwise under matched strict flags. |
| macOS arm64 | Kokkos Serial 12/12, linear-Reynolds variant 12/12, GNU Fortran runtime checks 12/12, pure Fortran control 6/6. |
| Discovery OpenMP | Job `8346748` on `gpu101`, 12/12. Five extra four-thread batch checks passed. |
| Discovery H100 | Job `8346749` on `gpu317`, CUDA 12.8.1, Kokkos 5.3.0, 12/12. Five physical or mixed-table fixtures, each with 1,024 queries, nine polar outputs and 44 UA fields. Maximum observed scaled error was zero. Two launches gave identical bits for each output. |
| Public interface | Six original public entry points retain their argument order. All 24 GNU AFI module symbols are present in the tested libraries. Disabled and single-precision paths preprocess to the pin. The single-precision standalone driver compiled and linked. |
| UA and solver integration | Existing UA suite 16/16. Seven r-tests passed with both the original AFI and the port, including a multi-rotor case and two full OpenFAST linearizations. All 12 decoded output files matched in shape, channel names, units and values. Across the two linearizations the largest absolute A/B/C/D matrix difference was 1.65 × 10⁻⁸. |
| Driver timing sanity check | Six prescribed-motion UA models, 12,000 steps each, seven timed pairs on macOS. All decoded channels matched. Relative to the previous UA-only port, whole-driver median time changed by −2.3% to +2.5%. This includes startup, UA and I/O. |
| Initial failures | The first two Discovery jobs detected last-bit differences in host setup. GNU Fortran used glibc vector sin/cos on x86-64. Selecting the same vector functions for C++ fixed the differences without widening the CPU tolerance. The GPU lookup checks already passed in those runs. |

[Discovery evidence and code hashes](results/2026-12-11-discovery.json) · [Local cases, symbols, timings and channel differences](results/2026-12-11-local.json) · [Reproduction instructions](README.md)

## Pre-push verification of `9e05e3f`

Four fresh local builds passed all 42 AFI tests, including the linear Reynolds axis, Fortran runtime checks and the reference-against-reference control. The API audit matched all six public interfaces and 24 GNU Fortran module symbols. The UA suite passed 16/16. The reference and port each passed the seven driver regressions. All 12 newly generated binary outputs had identical channel names, units and decoded values. The largest absolute linearization matrix difference was 1.65 × 10⁻⁸, within the upstream acceptance limits.

Discovery job `8360665` (OpenMP) and job `8360666` (H100) each passed 12/12 tests and exited with code 0. All 18 build and test input files matched this commit by SHA-256. On the H100, each of 5,120 queries returned 53 values. The maximum observed scaled error against the independent Fortran reference was zero, and two kernel launches produced bitwise-identical outputs. The five additional four-thread OpenMP batches also matched the reference.

## CPU lookup timing

Each sample makes 204,800 pairs of public calls, one polar lookup plus one UA parameter lookup. We used one OpenMP thread on Discovery. Each side warmed up once, then execution order alternated across seven timed pairs. Values below are median nanoseconds per pair. Initialization and file I/O are outside the timer.

| Table selection | Frozen Fortran | Port | Change in elapsed time |
|---|---:|---:|---:|
| Single table | 180.17 | 179.03 | −0.6% |
| Reynolds number | 726.58 | 491.74 | −32.3% |
| Control setting | 657.99 | 435.12 | −33.9% |

These measurements cover the scalar host interface. GPU correctness has been measured. No full-solver GPU speedup or break-even batch size is claimed.

## Scope and contract

| Public entry | Contract |
|---|---|
| `AFI_Init(InitInput,p,ErrStat,ErrMsg,UnEcho)` | Read one airfoil, allocate its tables and prepare interpolation coefficients. `UnEcho` is optional. |
| `AFI_ComputeAirfoilCoefs(AOA,Re,UserProp,p,AFI_interp,errStat,errMsg)` | Angle in radians, Reynolds number and control setting produce nine fields. Clip the final separation fraction to [0,1]. |
| `AFI_ComputeUACoefs(p,Re,UserProp,UA_BL,errMsg,errStat)` | Return 44 parameters. Eight use angular interpolation. The message precedes status. |
| `AFI_WrHeader`, `AFI_WrData`, `AFI_WrTables` | Existing host reporting routines remain available. |

C++ handles ordinary numeric polar records, column mapping, secondary axes, endpoint checks, spline coefficients and UA defaults/separation. File access, echo, registry allocations, legacy syntax and diagnostics remain in the Fortran/NWTC host layer. The host setup still calls NWTC smoothing and LAPACK. The device receives immutable tables from the port. The physical query is checked against separately initialized frozen Fortran.

The `single`, `multi_re`, `multi_user`, `columns`, `errors` and `ua360` cases cover constant and nonuniform data, optional columns, linear and cubic splines, endpoint clamping, angle wrap, separation clipping, nearly coincident coordinates and error text. The extra `guards` case checks two deliberate differences where the pin can access an invalid subscript. A missing mandatory column now returns a fatal diagnostic. In UA8, when no sample lies after the reverse-flow break, the missing left neighbor has value zero. The pin can read `f_st(0)` there, so its output cannot serve as an oracle for that guard. Single precision retains the original implementation.

[Call sites and data placement](../../notes/airfoilinfo-placement.md). The other modules' GPU ports and the shared CMake wiring remain outside this change. The Slurm record includes failed runs and allocated core/GPU hours. No billing rate was available.

# UnsteadyAero production port

The double-precision AeroDyn overlay calls ten C++ numerical routines during real UA calculation. Each routine has a single-station CPU entry and a Kokkos batch entry that share the same equations. The public Fortran entries, OpenFAST-generated types, input formats and caller code keep their pinned interfaces. The project base is `46ebb5d`, OpenFAST is `12fa3fc` and r-test is `dfb039d`. Full hashes are in [the contract](contract.json).

## CPU optimization on Discovery

The final production build and the frozen Fortran driver ran on the Xeon Gold 6248R in gpu101. Both used GNU 13.1, double precision, OpenMP, the same Release flags and the same airfoil and motion inputs. Timing includes process startup and normal file I/O. At 60,000 steps the six models used 14.4%–25.7% less wall time than the pin. Repeating the experiment before the changes reproduced a 6.8%–10.1% slowdown.

**23 of 30 model/configuration pairs met the original performance gates.** P2 requires candidate/reference elapsed time ≤ 1/0.95. P4 allows 1.10. Every pair had zero maximum difference in decoded output. The table reports the median elapsed time ratio for the archived five- or seven-pair protocol. Values in bold exceeded the limit before rounding.

| UA model | 60 steps, 1 thread (P4) | 12,000 / 1 (P2) | 12,000 / 4 (P2) | 12,000 / 8 (P2) | 60,000 / 1 (P2) |
|---:|---:|---:|---:|---:|---:|
| 2 | **1.1001** | 0.9733 | 1.0061 | **1.0711** | 0.8277 |
| 3 | **1.1056** | **1.0762** | 0.9655 | 0.8935 | 0.8559 |
| 4 | **1.1563** | 1.0025 | 0.8363 | 1.0069 | 0.7632 |
| 5 | **1.1349** | 0.9595 | 0.9373 | 0.8491 | 0.7680 |
| 6 | 1.0516 | 0.9633 | **1.0957** | 0.9076 | 0.7433 |
| 7 | 1.0154 | 0.9495 | 0.9021 | 0.8271 | 0.7691 |

The independent 21-pair confirmation met the same limits in 24/24 short and shared-scratch configurations. Two byte-identical copies of the frozen executable gave ratios from 0.895 to 1.093 in the five-pair shared-scratch control and 0.914 to 1.192 in the seven-pair 60-step control. The raw records retain the misses and the longer confirmation separately.

The zero-step process startup medians were 42.7 ms for the pin, 62.1 ms for the previous port and 41.1 ms for the final driver. The earlier port pulled the batch runtime into a process that uses one station. The optimized standalone driver embeds the same C++ arithmetic and loads the same seven shared libraries as the pin. Explicit Kokkos batches still use the selected execution backend.

Airfoil lookups and generated input-copy/interpolation helpers repeatedly cleared 8,196-byte diagnostic buffers during successful steps. The optimized host shim copies numeric-only records directly, reuses identical polar reads within one Kelvin evaluation and uses a short temporary for successful one-table lookup and input interpolation. It delegates errors to the pinned routines for the full diagnostic. Stage-by-stage local measurements, same-node link experiments and an isolated compute-only build are included in the record.

All 16 differential tests passed on Discovery OpenMP and H100. Two standalone and three AeroDyn binary outputs matched in every decoded channel in the local integration checks. The two whole-OpenFAST linearization cases passed the project's tolerances. The single-station timings describe this UA driver. [Raw timings, correctness and controls](results/2026-11-28-cpu-optimization.json) · [Reproduction instructions](README.md)

## Model coverage

| UA mode | Production implementation in this change |
|---|---|
| 2 and 3, Gonzalez and Minnema/Pierce | Kelvin attached flow, separation lags, vortex loading, discrete stall flags and transitions, and all five final load coefficients |
| 4 and 5, continuous Beddoes–Leishman variants | Continuous state derivatives and load coefficients, including the model 5 vortex contribution |
| 6, Øye | Separation-state derivative and load coefficients |
| 7, Boeing–Vertol | Pitch-rate history, lagged/effective angles, stall activation and load coefficients |
| 0, steady | Original steady airfoil path |
| 1, 8 and FLookup=false | The pin rejects these configurations at initialization. The tests explicitly cover model 8 and FLookup=false. |

AeroDyn supplies one station per call. Both BEMT and OLAF therefore use the scalar CPU body in a Kokkos-enabled production build. Explicit batches launch the corresponding body over the configured Kokkos execution space, copy inputs/outputs and preserve the time order of each station. The tests measure this GPU path separately.

Fortran continues to own initialization, error messages, tables, angle/coordinate preparation, history storage, interpolation, the transitions to steady flow, time-integration control (RK4, AB4, ABM4, BDF2), the Jacobian/LAPACK path and file I/O. The guarded original implementation also supplies the single-precision, Kokkos-off and TEST_THEORY paths. These boundaries let the team integrate UA independently. A GPU-resident time loop with batched BEMT or FVW calls and persistent buffers remains separate work.

## Checks

| Check | Result |
|---|---|
| Interface and fallback | All eight public argument lists match the pin. Preprocessed Kokkos-off, single and TEST_THEORY fallback sources match the pin ignoring blank lines and trailing whitespace. The double-precision candidate references ten C++ entry points and the independent Fortran oracle references none. The single-precision production driver built and passed ua_redfreq. |
| Local serial model correctness | 16/16 CTests passed with Kokkos 5.3.0 Serial, GNU Fortran 16.2 and AppleClang 21. The public comparisons require identical finite values, state, derivatives, diagnostics and per-call error metadata. |
| Model and state coverage | 240-step pitch histories, two amplitudes, checkpoint/restore, reinitialization, independent instances, six blade stations, shed effects both ways, all four integrators, and the zero/near-zero speed guard. Tests include real multi-Reynolds and multi-control airfoil tables at the bounds, between tables and outside the tabulated range. They compare full warning and fatal messages, including suppression of repeated Mach warnings. Public state updates cover constant, linear and quadratic input histories and malformed or coincident timestamps. |
| Frozen UA fixture | Original and production double-precision drivers pass ua_redfreq (UA2 and UA3). The native 12° standalone stress cases have identical decoded channel data across models 2–7. Output files quantize coefficients. Full-precision claims use the differential harness. |
| AeroDyn integration | ad_BAR_SineMotion_UA4_DBEMT3 exercises BEMT+DBEMT with UA4. ad_Kite_OLAF exercises FVW with UA3. Their pin and port decoded data agree over 188 × 127 and 50 × 433 samples × channels respectively. |
| Full OpenFAST linearization | Both the original solver and the production overlay pass Fake5MW_AeroLin_B1_UA4_DBEMT3 and Fake5MW_AeroLin_B3_UA6. The maximum absolute matrix differences between builds were 6.73e−9 and 1.92e−8, respectively. |
| Arithmetic mode | Shared UA kernels disable FMA contraction in both OFK_MODE settings. The Fortran shim supplies compiler-sensitive trigonometric projections and the first attached-flow filter sample to preserve native branch decisions. |

See [reproduction instructions](README.md), [the placement analysis](../../notes/unsteadyaero-placement.md), [the CPU evidence](results/2026-11-28-production-serial.json), [integrated driver and linearization results](results/2026-11-28-production-integration.json) and [the archived initial Fortran baseline](results/2026-11-28-macos-arm64.json). The startup baseline predates this port.

## Initial port measurements

The interactive partition assigned one H100 80 GB HBM3 on gpu317 for job 7807418. A fresh sm_90 CUDA 12.8.1 / Kokkos 5.3.0 build passed all 13 CTests. The eleven Fortran entry and lifecycle tests exercise the production host paths; two additional tests launch the device kernels. The largest observed field-scaled difference for the Kelvin family was 1.451e-15 against its host implementation. [H100 record and source fingerprints](results/2026-11-28-discovery-h100.json)

| Independent stations | CPU call, µs | H100 call, µs |
|---:|---:|---:|
| 1 | 0.213 | 49.996 |
| 64 | 7.060 | 61.003 |
| 4,096 | 454.938 | 584.513 |
| 32,768 | 3,606.660 | 1,963.771 |

Each entry is the median of seven warmed attached-flow calls. CPU time is for a serial evaluation on the same compute node. GPU time includes allocation and both transfers. At 32,768 records this kernel ran 1.84× faster. A production AeroDyn call supplies one station. Whole-turbine GPU acceleration and persistent device residency are open integration/performance work.

**Before CPU optimization, P2 and P4 missed their targets on Discovery.** The stock GCC 13.1/OpenMP production driver and frozen driver processed the same prescribed motion and output channels. At 12,000 steps with 1, 4 and 8 configured threads, port elapsed time was 1.059–1.291× the pin. With node-local temporary storage and one thread, the 60-step cases measured 1.296–1.516×; 60,000 steps measured 1.059–1.107×. Each model had zero maximum difference in decoded output. These are single-station driver timings, including process startup and normal file I/O. The number of configured threads does not create independent stations. Neither link-time optimization nor a host-only link experiment consistently met the gates. [CPU trials and raw timings](results/2026-11-28-discovery-cpu.json)

For the initial port, per-job accounting includes failed attempts and reruns. Four H100 allocations totalled 304 device-seconds. Billing, token usage and local CPU core-hours were unavailable; the cost ledger leaves them unspecified.

In two native AeroDyn cases on macOS, matched Release builds gave median OFF/ON times of 0.317/0.323 s for BEMT with UA4 and 1.024/0.655 s for the kite with UA3 and OLAF. The kite timing includes the existing OLAF ports. These whole-driver runs use separate benchmarks from the single-station Discovery measurements.

A separate 72,000-step macOS run gave elapsed ratios 1.005–1.045 across models 2–7, with identical decoded outputs in every case. [Native standalone timings](results/2026-11-28-macos-standalone-timing.json)

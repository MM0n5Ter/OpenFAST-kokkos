# Benchmark 3 results

[Reproduction guide](../README.md) · [Channel errors](precision.csv) · [Bitwise counts](checks.csv) · [Timing records](../perf/perf.csv) · [Solver archives](../runs/)

## Phase VI · Does the simulation reproduce the measurements?

**The largest power difference occurs at 15 m/s.** The original predicts 8.116 kW and the tunnel mean is 9.046 kW, a 10.3% shortfall. The port changes the three-turn mean by at most 1.96 × 10⁻¹⁴ kW on the local CPU. Both builds predict a higher blade 1 flap moment than the tunnel mean at all 21 speeds.

![Power, torque and blade 1 flap moment by wind speed with the differences between builds below](figures/phase-vi.png)

Each red diamond represents the mean of one or two Sequence S trials. Whiskers show the range of the trial means where two exist. They do not quantify sensor uncertainty. Each simulation point averages the last three revolutions of a four-second hold. The comparison uses nominal speeds. Measured air density, pitch, rotor speed and actual tunnel speed vary slightly across trials. The rigid model fixes these quantities. The differences combine aerodynamic modelling, operating conditions and the way the loads were measured.

| Three-turn mean | Original vs tunnel RMSE | Serial strict vs tunnel RMSE | Serial strict vs original maximum absolute difference |
|---|---:|---:|---:|
| Rotor power (kW) | 0.372 | 0.372 | 1.95 × 10⁻¹⁴ |
| Low-speed shaft torque (kN·m) | 0.0493 | 0.0493 | 2.66 × 10⁻¹⁵ |
| Blade 1 root flap moment (kN·m) | 0.317 | 0.317 | 8.88 × 10⁻¹⁶ |

Power and torque are linked through rotor speed. The flap moment uses the tip chord as its reference axis. [Channel and unit definitions](../phase-vi/README.md) explain the transformation. The [trial records](../reference/phase-vi/campaigns.csv), [averaged measurements](../reference/phase-vi/measured.csv) and [signed errors at every speed](loads.csv) let the reader trace an individual point. The separate [original ramp](series/pin-serial-ramp.csv) exercises the upstream wind history, with 201 instantaneous samples.

## BAR · What does a longer vortex wake cost?

The same three-bladed rotor runs at 6 rpm in steady, sheared wind with a reference speed of 8 m/s. OLAF uses its particle tree method. Each increase in wake length also increases the simulated duration to let the wake fill. The comparisons below include startup and the growing wake. A row of the table compares the same physical simulation on each backend.

![Elapsed time per trajectory and per step](figures/cost.png)

**Wall seconds per trajectory** on Discovery node `gpu317` (Intel Xeon Platinum 8592+, NVIDIA H100 80 GB). The plot uses logarithmic time axes. The CPU labels give the OpenMP thread count. The H100 runs use one host thread.

| Wake rows | Segments | Simulated time | OpenFAST ×1 | OpenFAST ×8 | Strict ×1 | Strict ×8 | Strict H100 | Fast ×1 | Fast ×8 | Fast H100 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 45 | 6,432 | 6 s | 8.142 | 6.143 | 2.419 | 0.933 | 2.364 | 1.864 | 0.758 | 1.628 |
| 90 | 12,687 | 12 s | 22.729 | 13.238 | 8.908 | 2.110 | 4.707 | 6.538 | 1.770 | 2.491 |
| 135 | 18,942 | 18 s | 46.252 | 21.988 | 21.233 | 4.333 | 7.438 | 15.707 | 3.438 | 3.503 |
| 180 | 25,197 | 24 s | 78.264 | 32.237 | 39.717 | 7.334 | 12.157 | 29.590 | 5.853 | 4.800 |

**The H100 first beats eight Kokkos CPU threads in fast mode at 25,197 segments.** At 18,942 segments the two runs are within 2% of one another. At 25,197 segments the H100 takes 4.80 s compared with 5.85 s for the eight-thread Kokkos build, 32.24 s for eight-thread OpenFAST and 78.26 s for one-thread OpenFAST. That gives ratios of 1.22×, 6.72× and 16.30× respectively. The strict H100 run takes longer than the strict eight-thread CPU run at all four sizes. A single observation at each size cannot establish a precise crossover.

Each entry is one timed process. Wall time includes initialization, the simulation, writing output and shutdown. Loop time uses the first and last progress messages read from the solver, so it is an estimate. Neither measurement includes building the executables, preparing the inputs, writing wake frames or computing this report. [Timing records](../perf/perf.csv) include wall and loop times, per-step costs, node, thread count, executable hashes and input manifest hashes.

In the [profiling run](../perf/profile.csv), the H100 built 218 of the 240 fast-mode trees on the device. Strict mode built all 240 on the host. The induced-velocity kernel timer recorded 0.466 s in fast mode and 6.709 s in strict mode. Those timers exclude other parts of the solver.

The [second CPU allocation](../perf/cross-check/perf.csv) on a Xeon Gold 6248R gives an independent check. With eight threads at 25,197 segments, the original took 29.63 s and Kokkos fast took 6.74 s. No speed ratio in this report combines runs from two different machines. These runs measure the current mixed Fortran and C++ implementation, including host wake convection. The [published BAR-DRC study](../reference/bar/README.md) used different geometry, structural dynamics and wind conditions.

## How do differences grow over time?

![Largest normalized channel discrepancy by simulated time in strict and fast modes](figures/drift.png)

| Kokkos mode | Identical BAR channels | Maximum BAR error | Identical Phase VI channels | Maximum Phase VI error |
|---|---:|---:|---:|---:|
| Serial strict | 381 / 2,168 | 1.43e-12 | 14 / 56 | 4.08e-15 |
| Serial fast | 380 / 2,168 | 1.74e-12 | 14 / 56 | 4.08e-15 |
| Strict ×1 | 2,168 / 2,168 | 0 | 56 / 56 | 0 |
| Strict ×8 | 2,168 / 2,168 | 0 | — | — |
| Strict H100 | 1,156 / 2,168 | 1.07e-13 | 56 / 56 | 0 |
| Fast ×1 | 195 / 2,168 | 1.25e-12 | 19 / 56 | 3.73e-15 |
| Fast ×8 | 195 / 2,168 | 1.25e-12 | — | — |
| Fast H100 | 197 / 2,168 | 2.24e-12 | 19 / 56 | 3.73e-15 |

A channel counts once per trajectory. BAR covers 542 non-time channels at each of four wake lengths. Phase VI covers 28 at each of two wind histories and uses a single host thread. Each CPU build is compared with the original at the corresponding thread count. Both H100 modes use the one-thread original on the same node. The [second CPU run](../perf/cross-check/checks.csv) independently reproduces the exact strict CPU match on Discovery.

Strict mode on Discovery CPUs reproduced all numerical samples exactly. The H100 and local Serial strict results differ in some low-order digits. **The strict bitwise target remains open on these two backends.** Fast H100 reaches its largest normalized BAR difference, 2.24 × 10⁻¹², on the longest trajectory. This comparison tests the port. The tunnel comparison above tests the physical model.

![BAR segment geometry at three times in the original and Serial fast runs](figures/wake.png)

The visualization uses a separate 90-row run with VTK enabled. At 12 s it contains 6,606 points and 12,687 vortex segments. The positions and circulation agree at the eight significant digits saved in the VTK files, so there are no red highlights. The reader also checks the point order, segment connectivity and time. [Frame checks](wake.csv) include the initial frame. Full-precision loads can differ even when the rounded wake files agree.

## How to read the files

- [precision.csv](precision.csv) compares a model with the stated reference. For each channel, maximum relative difference divides the largest absolute error by the reference's peak absolute value over the trace. This avoids division by small instantaneous loads. RMSE is in the original units. Normalized RMSE divides by the reference population standard deviation. For constant references it is zero for exact agreement and blank otherwise.
- [time.csv](time.csv) reports the maximum of the normalized channel differences at each BAR sample and the rotor power error separately. The driver samples at 0.1 s intervals beginning at zero. Its last time-series sample precedes the final VTK frame by one step.
- [checks.csv](checks.csv) counts identical floating-point channels excluding time. Whole-file SHA-256 comparisons include build and run timestamps, so numerically identical trajectories can have different file hashes. Where maximum error is zero, all channels tie and the first appears in the worst-channel field.
- [loads.csv](loads.csv) uses the signed difference divided by the reference at that speed. This denominator differs from the peak used for a time series. The [DOE workbook and licence](../reference/phase-vi/README.md) document the measurements.
- [profile.csv](../perf/profile.csv) comes from a separate instrumented run of the longest trajectory. The induced-velocity timers introduce synchronization. They report kernel, tree, transfer, packing and host-add times for that unit only. They do not decompose the entire program.

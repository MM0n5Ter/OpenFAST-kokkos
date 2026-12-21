# Benchmark 1 results · Elliptical wing

[Three-page PDF](../../benchmark_elliptical_wing.pdf) · [Reproduction guide](../README.md) · [Analytic reference](../reference/README.md) · [Precision](precision.csv) · [Channel and file checks](checks.csv) · [Timings](../perf/perf.csv)

**Fortran and Kokkos agree on whole-wing lift to eight decimal places.** Both predict about 0.22% less lift than Prandtl's lifting-line solution for the original 40-node wing. At 160 panels, Kokkos reaches 1.98× the original speed in standalone AeroDyn and 1.86× in coupled OpenFAST on a single CPU thread.

## Lift and circulation

![Lifting-line theory, Fortran and Kokkos span profiles with lift and circulation errors by panel count](figures/lifting_line.png)

| Original case | Fortran CL | Kokkos CL | Error vs theory | Largest section Cl difference | Largest circulation difference (m²/s) |
|---|---:|---:|---:|---:|---:|
| AeroDyn driver | 0.47549524 | 0.47549524 | 0.2172% | 1.94 × 10⁻¹⁰ | 2.56 × 10⁻¹¹ |
| Coupled OpenFAST | 0.47549679 | 0.47549679 | 0.2169% | 4.51 × 10⁻¹² | 4.57 × 10⁻¹³ |

Panels (a) and (b) use the 40 original stations. The table and panel (c) use the projected force on the full wing. Weighting local section lift by chord alone gives 0.476704 for the standalone driver. The [span profiles](span.csv) and [time histories](trajectory.csv) preserve these distinct measures.

**Why does the orange curve rise in (d)?** Going from 40 to 80 panels reduces the tip panel width from 7.71 to 1.93 mm. The fixed 1 mm wing and wake cores smooth induced velocity over a larger fraction of each tip panel. The coupled circulation error rises from 0.0351% to 0.1542% in both builds. Nodes within 1% of the span from either tip contribute 97.4% of the squared error at 80 panels. The tips contribute little to total lift, so the error in (c) continues to fall.

In the [paired control](sensitivity.csv), setting both core radii to zero reduces the 80-panel circulation error to 0.0291%. The green crosses nearly overlap the blue AeroDyn circles. The control isolates sensitivity to the core settings. All timings retain the original core radii.

[Vector figure](figures/lifting_line.pdf) · [Channel comparisons](channels.csv) · [Archived r-test comparisons](rtest.csv)

## Wake velocity and numerical differences

![Matched Fortran and Kokkos velocities at five downstream planes and their time histories](figures/wake.png)

The prescribed wake stays fixed against roll-up. Each column samples one downstream plane at 900 s. The driver records ten samples from 0 to 900 s. The coupled case records six samples from 0 to 500 s.

![Locations where the exported vertical velocity differs between Fortran and Kokkos](figures/wake_difference.png)

The selected Kokkos run differs from Fortran at **172 of 126,630** vertical velocity samples at VTK export precision. The largest difference is 10⁻⁸ m/s. Blank locations agree at the precision of the exported files. The [wake table](vtk.csv) covers both port configurations. The [run archives](../runs/) include the VTK files.

The driver uses 17-digit text for the precision check because packed binary output can hide small differences. Coupled OpenFAST uses uncompressed binary output. With these formats, 26 of 314 driver channels and 106 of 416 coupled channels agree at every sample, including Time. The largest relative error can occur on a near-zero signal. For example, the 160-panel coupled RootMzb1 difference is below 10⁻³¹ kN m. The [precision table](precision.csv) reports the absolute magnitude and unit alongside the relative error.

[Wake figure](figures/wake.pdf) · [Difference figure](figures/wake_difference.pdf) · [Figure layout reference, Kinch et al., Figs. 2 and 4](https://arxiv.org/pdf/2604.21101)

## CPU performance

![Wall time on the original cases and the two panel sweeps](figures/cost.png)

| Case | Fortran median | Kokkos median | Speedup | Trials per configuration |
|---|---:|---:|---:|---:|
| AeroDyn, original | 24.79 ms | 23.71 ms | 1.046× | 24 |
| OpenFAST, original | 30.06 ms | 26.92 ms | 1.117× | 24 |
| AeroDyn, 160 panels | 268.64 ms | 135.37 ms | 1.984× | 6 |
| OpenFAST, 160 panels | 234.11 ms | 125.91 ms | 1.859× | 6 |

Times include process startup, integration, ordinary output and exit. The driver advances 10 steps and the coupled model advances 5. Each timed series excludes one warmup per configuration and rotates the execution order. The curves and tables use the lower Kokkos median for each case and grid. Accuracy and time histories use the same selection. The [summary](../perf/summary.csv) retains both configurations. The [instrumented runs](../perf/profile.csv) measure selected kernel, transfer and host operations separately. No GPU timings enter this study.

The original decks have 40 nodes and 39 panels. The sweep uses 20, 40, 80 and 160 cosine-spaced panels with one more node than panels and a 10⁻⁵ m minimum tip chord. Both 160-panel cases hit the 200-iteration limit with the original relaxation of 0.1. The diagnostic rows remain in the data. The reported sweep uses 0.05 for both builds at every resolution, with the original tolerance and iteration cap. Neither Kokkos configuration reached the cap in that series.

[Vector figure](figures/cost.pdf) · [Trial order](../runs/timings.csv) · [Build and machine metadata](../runs/metadata.json)

## Token accounting

The PDF reports [historical migration counts](migration_tokens.json). Three AeroAcoustics turns cover TIPNOIS, small procedures and full-module integration. One AeroDyn turn covers setup, input processing and linearization. Counts include cached reads and validation in those turns. Separate planning, later optimization and this benchmark are excluded. Code generation alone cannot be isolated.

The [evaluation counters](tokens.json) cover the original evaluation through the recorded UTC cutoff. They exclude the initial repository tour and subsequent reporting work. Cached reads are a subset of total input. The scripts [migration_usage.py](../migration_usage.py) and [tokens.py](../tokens.py) accept local session logs. Only aggregate counts are included here.

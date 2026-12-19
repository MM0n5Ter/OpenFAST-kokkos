# Benchmark 2 results · Local CPU

[PDF](../../benchmark_cylinder.pdf) · [Reproduction](../README.md) · [Precision](precision.csv) · [Channel counts](checks.csv) · [Timings](../perf/perf.csv)

**Both port modes reproduce every recorded numeric channel of the original.** The wind tunnel comparison reveals model discrepancies shared by all three configurations.

## Flow around the tower

![Cylinder velocity and vector error](figures/field.png)

All three solvers match the analytical doublet at [1,040 exterior points](field.csv). Maximum absolute errors are 3.55 × 10⁻¹⁵ m/s axially and 8.88 × 10⁻¹⁶ m/s laterally. The fourth panel shows the magnitude of strict minus analytic velocity. Port minus original is zero across the grid. This checks inviscid potential flow outside the cylinder.

## Downwind rotor

![Measured and predicted normal forces](figures/shadow.png)

At 7 m/s the [digitized tunnel curve](../reference/README.md) reaches about 0.49 at 176°. Powles reaches 0.72 at 190° and Eames 0.71 at 188°. At 17 m/s the measured minimum is about 1.26 at 189°. Powles reaches 1.19 at 187° and Eames 1.09 at 186°. The original and both ports give the following RMSE over [130°–230°](shadow.csv).

| Speed | Shadow off | Powles | Eames |
|---|---:|---:|---:|
| 7 m/s | 0.2141 | 0.1811 | 0.1857 |
| 17 m/s | 0.1116 | 0.1135 | 0.1238 |

Both models improve the full-window RMSE at 7 m/s. At 17 m/s the flat control has slightly lower RMSE than Powles despite missing the dip. The rigid rotor approximation, assumed tower drag and turbulence, sectional aerodynamics and digitization all limit the comparison. We did not tune model inputs or shift the curves to the measurements.

![Window RMSE and azimuth of minimum normal force](figures/tunnel-errors.png)

## Precision and cost

![Elapsed time and drift](figures/cost.png)

Each mode matches 2,737 of 2,737 non-time case channels and 39 of 39 numeric tables after parsing high-precision text as binary64. Complete text files match 0 of 39 because headers include run metadata. This comparison covers recorded outputs only. The precision table reports maximum absolute error, that error divided by peak reference magnitude, RMSE and RMSE divided by population standard deviation. Undefined ratios are blank. The channel comparison includes startup. The field and tunnel rows use their respective spatial and azimuth grids.

The six rotor trajectories took 16.63 s for the original, 14.76 s for strict and 14.28 s for fast. One run per configuration includes process launch and output. The loop CPU time reported by OpenFAST is separate from elapsed wall time. The driver does not report a loop timer. No kernel, transfer or device time is inferred. The tower log confirms serial host execution. These samples do not establish a reproducible speedup or GPU performance.

[Additional OpenMP verification](../staged/README.md) exercised the Kokkos tower kernel in both modes. The main timing chart retains the default host path.

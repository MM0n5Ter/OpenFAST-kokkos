# Phase VI data and calibration

The [measured series](measured.csv) comes from D. Simms, S. Schreck, M. Hand and L. J. Fingersh, [NREL/TP-500-29494](https://docs.nlr.gov/docs/fy01osti/29494.pdf), June 2001. Figures 30 and 31 on printed pages 43–44 show downwind zero yaw in the upper right. The thick trace with solid symbols denotes the tunnel data. The 15 m/s exception in Figure 31 concerns the upwind panel. The paper labels the instrumented blade “Blade 3”. We compare it at the same physical azimuth to simulated blade 1. These curves are digitized measurements, with no raw pressure records or confidence intervals.

The report is publicly accessible. We found no explicit open redistribution licence in its notice. This package includes numerical readings with attribution. The original PDF downloaded for this run is retained locally in `build-cylinder/ref.pdf`. To retrieve and verify the same source from the benchmark directory, run

```sh
curl -fLsS https://docs.nlr.gov/docs/fy01osti/29494.pdf -o 29494.pdf
python reference/extract.py 29494.pdf
```

The extractor checks SHA-256, rotates the PDF coordinates, selects the unique wide stroke over the panel and maps page points to the plot axes. Horizontal endpoints 431.88 and 693.36 correspond to 130° and 230°. Vertical endpoints 100.68 and 276.72 correspond to 3 and −0.5. Linear interpolation yields 101 samples per speed at one-degree spacing. The exported digits preserve the interpolation. The grid and trace resolution limit useful precision to roughly hundredths of a coefficient and degrees of azimuth.

Operating conditions follow the downwind baseline in [Hand et al., NREL/TP-500-29955](https://docs.nlr.gov/docs/fy02osti/29955.pdf), Table 1 and Appendix A, p. 86. We approximate the teetered experiment with a rigid rotor. The test-specific flow turbulence, nacelle effects and teeter are unresolved. The chosen drag coefficient and turbulence intensity are deck assumptions. Benchmark 3 uses upwind Sequence S campaign statistics, which have no downwind azimuth trace.

# Phase VI wind-tunnel measurements

The comparison uses all 37 fixed, nominally zero-yaw **Sequence S** campaigns in the DOE wind-tunnel load statistics workbook. They cover every integer speed from 5 to 25 m/s. At 5–20 m/s each point averages two campaigns. At 21–25 m/s each point uses the one available campaign. The original campaign IDs, Excel row numbers, measured conditions and standard deviations are in [campaigns.csv](campaigns.csv). The 21-point comparison table is [measured.csv](measured.csv).

## Source and reuse

Lee Fingersh, *UAE6 – Wind Tunnel Tests Data – UAE6 – Sequence S – Raw Data* (2018), Wind Energy Technologies Office, U.S. Department of Energy. The Phase VI experiment took place in the NASA Ames wind tunnel. The Wind Data Hub lists the [load statistics workbook](https://wdh.energy.gov/docs/projects/uae6/wt_loads_statistics.xls) under external references on its [Sequence S page](https://wdh.energy.gov/data/uae6/uae6.z18.00). The [OEDI record](https://data.openei.org/submissions/4214) links the [CC BY 4.0 licence](https://creativecommons.org/licenses/by/4.0/). Dataset DOI [10.21947/1483833](https://doi.org/10.21947/1483833).

[The archive](wt_loads_statistics.xls.gz) contains the complete DOE workbook downloaded on 2026-12-15, compressed losslessly. It includes campaigns from other sequences as supplied. This benchmark uses the workbook's precomputed channel statistics. The two CSV files select records, convert units and aggregate repeat campaigns. The uncompressed SHA-256 is `8e1cfad21574aca8963b1eb73fc8c2e0c620006e81e6ee6ad733980da861d5f9`.

## Match to the OpenFAST case

Hand et al. describe Sequence S on printed p. 21 of [NREL/TP-500-29955](https://wdh.energy.gov/docs/projects/uae6/phase_vi_test_report.pdf#page=31). The rigid upwind rotor had zero coning, nominal 72 rpm and 3° tip pitch, with plugs in the five-hole probe locations. The upwind r-test case fixes rotor speed at 71.9 rpm and pitch at 4.815° relative to the blade reference axis. Adding the blade's −1.815° tip twist gives 3° tip pitch. The experimental campaigns each lasted 30 seconds at fixed nominal speed. The stock OpenFAST case uses a continuous wind ramp. A comparison with the ramp therefore includes differences in wind history.

| Table field | Workbook channel | Interpretation |
|---|---|---|
| `wind_ms` | Filename and Windspeed | Nominal tunnel setpoint in m/s, used to group repeat campaigns |
| `vtun_ms`, `rho_kg_m3` | VTUN, RHOTUN | Observed tunnel speed in m/s and air density in kg/m³ |
| `rpm`, `yaw_deg`, `pitch_deg` | RPM, YAWERR, B1PITCH | Observed rotor speed, yaw error and blade 1 tip pitch |
| `torque_knm` | LSSTQCOR | Gravity-corrected low-speed shaft torque, converted from N m to kN m. The source applies a sinusoidal correction using blade 3 azimuth. |
| `power_kw` | ROTPOW | Rotor mechanical power in kW. The experiment computes it from simultaneous corrected torque and speed. Power and torque are physically related, so these two curves share the same torque measurement. |
| `flap_knm` | B1RFB | Blade 1 root flap bending moment measured on the pitch shaft at 8.6% of the rotor radius. The sign is positive for a downwind load. The source values in N m are divided by 1,000. |

For torque and rotor power see [Hand et al., pp. 58–59, equations 27 and 30](https://wdh.energy.gov/docs/projects/uae6/phase_vi_test_report.pdf#page=68). The workbook reports the mean of the instantaneous power `LSSTQCOR × RPM × π / 30000` with torque in N m. Multiplying the two campaign means gives a cross-check with a small covariance difference. The extraction retains the published power.

The gauge's moment axis is parallel to the tip chord. The corresponding projection of the OpenFAST coned-frame moments is `sin(3°) × RootMIP1 + cos(3°) × RootMOoP1`. The ElastoDyn hub radius of 0.432 m is 8.59% of the 5.029 m tip radius. The source used static azimuthal calibrations for the gauges, so the extractor applies the published sign and offsets directly. See [Hand et al., pp. 114–116](https://wdh.energy.gov/docs/projects/uae6/phase_vi_test_report.pdf#page=124) and the pinned ElastoDyn [moment projection](https://github.com/OpenFAST/openfast/blob/12fa3fc671502a40f1071d323c4dbfb522e29b3f/modules/elastodyn/src/ElastoDyn.f90#L1156-L1160) and [pitch and twist rotations](https://github.com/OpenFAST/openfast/blob/12fa3fc671502a40f1071d323c4dbfb522e29b3f/modules/elastodyn/src/ElastoDyn.f90#L6264-L6275).

## Regenerate

In this directory, use Python 3 and run the following commands.

```sh
python3 -m pip install xlrd==2.0.2
python3 extract.py
```

The default reads the archived workbook offline. Run `python3 extract.py --download` to fetch the workbook directly from DOE and verify its digest before replacing the archive. The extractor selects filenames matching `sWW0000R`, where `WW` is the two-digit speed and `R` the one-digit repetition. This excludes yawed cases and the two moving yaw sweeps. It checks the workbook metadata and pairs the rows in `ldsmean` and `ldsstdev` by campaign ID.

Each point in `measured.csv` is the equally weighted mean of campaign means at the nominal setpoint. The suffixes `_min` and `_max` give the range of those means. They coincide at single-campaign points. The `_sd` fields in `campaigns.csv` are the source's within-campaign standard deviations. The summary `_sd` is their root mean square at each setpoint. This measures temporal variation within the runs. Estimating a confidence interval or instrument uncertainty requires additional assumptions about sampling and calibration.

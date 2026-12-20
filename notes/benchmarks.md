# Benchmark plan: three applications, original against port

Plan of 2026-12-15 (user direction). The final presentation of this project is three benchmark applications run with the original OpenFAST (the pin, `deps/openfast` at `12fa3fc`) and with this port, reporting precision and performance. This note fixes the cases, what each must deliver, the metrics, and the work packages that can be handed out. Sources for every number and dataset below are in [validation-literature.md](validation-literature.md) (benchmark table B1–B8, campaigns A1–A10).

Status (2026-12-20): first results for all three benchmarks are on `main`. Benchmark 1 is a PDF only (`benchmarks/benchmark_elliptical_wing.pdf`), not yet in the layout of §2. Benchmark 2 is in `benchmarks/cylinder/` (CPU only) and benchmark 3 in `benchmarks/phase-vi-bar/` (CPU and H100); their reports are `report/README.md`. Still open: package E (`plot.py`, reference comparison, layout check), F (wake convection on the GPU), G (the AirfoilInfo, UnsteadyAero and BEMT gates), strict bitwise agreement on H100 and Serial (benchmark 3), and the full system gate on `main` (`tests/overlay/gate_main.sbatch`).

## 1. The three benchmarks

AeroDyn computes rotor loads with blade-element momentum theory (BEM) or a free vortex wake (OLAF). It is not a grid flow solver, so the cases are the classical ones of this kind of model.

| # | Benchmark | Role | Reference to measure precision against | Real-world data | Deck in the r-test |
|---|---|---|---|---|---|
| 1 | **Elliptical wing** (Prandtl lifting line), vortex wake | simple, textbook | analytic: Cl = 2πα/(1 + 2/AR) = 0.4765 at α = 5.7106°, AR = 6.3662; elliptic circulation along the span | none (analytic) | `ad_EllipticalWingInf_OLAF`, `EllipticalWing_OLAF` (with `AnalyticalResults/Elliptic_Reference.csv`) |
| 2 | **Flow past a cylinder**: the tower's potential flow and its shadow on the blades | simple, textbook | analytic doublet: u = (−x̄² + ȳ²)/r̄⁴, v = −2x̄ȳ/r̄⁴ (potential flow); Powles and Eames wake deficit (shadow) | UAE Phase VI normal-force coefficient against azimuth at 0.47R, 7 and 17 m/s (Simms et al. 2001, Figs. 30–31) | `ad_5MW_GSPotent`, `ad_AWT_GSShadow`; `UAE_Dnwind_YRamp_WSt` for the measured case |
| 3 | **NREL Phase VI rotor** (Unsteady Aerodynamics Experiment, NASA Ames tunnel) and, for scale, the **BAR rotor with OLAF** | specific to the module | measured power, torque and blade loads against wind speed (Phase VI); OLAF, BEM and large-eddy simulation results of Shaler et al. 2023 (BAR) | Phase VI: public, CC BY 4.0, DOE Wind Data Hub | `UAE_Upwind_Rigid_WRamp_PwrCurve`, `UAE_Dnwind_YRamp_WSt` (shared inputs `UAE_VI/`); `ad_BAR_OLAF` |

Why two decks in benchmark 3: Phase VI has the measurements but is small (two blades, BEM), so it shows precision and not speed. The BAR case with a long vortex wake is where the GPU kernels matter, and it has published code-to-code data but no measurement. Reported together they give the module's precision against reality and its performance at scale.

Not chosen: the NREL 5 MW (definition only, no measurement; kept as a regression case), MEXICO and DanAero (data access restricted), IEA 15 MW (code-to-code only).

**Confirmed by the user (2026-12-15):** benchmark 2 is the "cylinder flow" case. It is the literal potential flow past a cylinder, evaluated at the blade nodes; it is not a viscous wake simulation, which this code cannot do.

## 2. What each benchmark delivers

One directory per benchmark, `benchmarks/<name>/`, same layout for all three:

| Item (user list) | Content | Where |
|---|---|---|
| (1) Original version's input and output | the deck as run, the pin's commit, build flags, all output files, stdout | `input/`, `runs/pin-<config>/` |
| (2) Our version's input and output | the same deck (byte-identical; a checksum file proves it), our commit, outputs for CPU strict, CPU fast, GPU strict, GPU fast | `input/`, `runs/port-<config>/` |
| (3) Performance | wall time per run and per step, split into kernel, transfer and host parts where the unit timers give them; hardware and thread count stated per row | `perf/perf.csv`, `report/` |
| (4) Visualization | curves (reference, pin, port on one plot; difference on a second axis); for vortex-wake cases the wake as VTK frames, pin and port side by side with a difference panel | `report/figures/` |
| (5) Real-world data | the measured dataset as downloaded, with its source URL, licence and the processing script that makes the comparison table | `reference/` |
| (6) Precision | port against pin; and, where a reference exists, pin against reference and port against reference, in the same table | `report/precision.csv`, `report/README.md` |

Rules:
- The pin and the port run the **same input files** on the **same node type**; a performance row names CPU model, thread count and GPU.
- Every number in a report comes from a script in the benchmark directory.
- A run directory is self-contained: `cmd.txt` (exact command and environment), `rc`, `stdout.log`, outputs.

## 3. Metrics

From the reference paper (arXiv:2604.21101, a neural surrogate for CFD) we take the reporting style, not the tolerances: one table that lists each dataset and what generated it, error as a function of time into the run, and cost stated per trajectory. Two things it does not do and we must: it compares CPU-hours with wall-clock minutes on unstated hardware, and it uses no measured data.

Precision, per output channel c with samples x(t):

| Metric | Definition | Used for |
|---|---|---|
| maximum relative difference | max_t \|x_port − x_pin\| / max_t \|x_pin\| | port against pin (the gate tool `cmp_outb.py` prints this) |
| variance-normalised RMSE | sqrt(mean_t (x_a − x_b)²) / std_t(x_b) | both comparisons; comparable across channels of different units |
| error against time | \|x_port(t) − x_pin(t)\| / max \|x_pin\| per step, plotted | drift of the vortex wake over the run (criteria R8) |
| relative error of a scalar | (value − reference) / reference | Cl, power, thrust, torque against analytic or measured values |
| bitwise count | number of channels and files identical | strict mode |

Reference bands, to read the numbers against (validation-literature.md §1.1): port against original should be bitwise in strict mode and near round-off in fast mode; OpenFAST's own regression tolerance is 1e-2 relative; codes against measurement agree to a few percent at best and tens of percent in stall.

Performance: wall time of the whole run and of the time loop; speed-up = pin time / port time on the same node; for the BAR case a sweep over wake length (number of vortex elements) with the CPU–GPU crossover.

## 4. Work packages

Packages A–D are the application jobs and are independent of each other. Each needs only a built pin tree and a built port tree (paths in §5) until the common harness (E) exists; the layout of §2 is the interface.

### A. Elliptical wing (benchmark 1)

- **Do:** run `ad_EllipticalWingInf_OLAF` and `EllipticalWing_OLAF` with pin and port; compare spanwise circulation and Cl with the analytic solution and with each other; refine the span discretisation (e.g. 20, 40, 80, 160 panels) to show convergence toward the analytic value for both codes.
- **Resources:** r-test decks and `AnalyticalResults/Elliptic_Reference.csv`, `Elliptic_NumReference40.csv`, `Main_PostPro.py` in the case directories (`deps/openfast/reg_tests/r-test/…`); van Garrel 2003, §4.1, https://publications.tno.nl/publication/34628334/xt4R73/c03079.pdf ; Branlard et al. 2022, §3.2.1, https://doi.org/10.5194/wes-7-455-2022 .
- **Done when:** the six items of §2 exist; the precision table has Cl error against analytic for pin and port at each resolution.
- **Size:** small. No new data to obtain.

### B. Flow past a cylinder (benchmark 2)

- **Do:** (i) potential flow: sample the tower-disturbed velocity on a grid of points around the tower with `TwrPotent = 1` and compare with the analytic doublet field (pin, port, analytic); a driver deck with a stationary "blade" of sample points is enough. (ii) tower shadow: run the downwind Phase VI case with the shadow model switched on in a copy of the deck (the r-test deck has `TwrPotent = 0`, `TwrShadow = 0`) and compare normal force against azimuth at 0.47R with the measured curves at 7 and 17 m/s.
- **Resources:** theory and formulas in `deps/openfast/docs/source/user/aerodyn/theory.rst:125-177`; decks `ad_5MW_GSPotent`, `ad_AWT_GSShadow`, `UAE_Dnwind_YRamp_WSt`; measured curves in Simms et al. 2001, Figs. 30–31, https://docs.nlr.gov/docs/fy01osti/29494.pdf (digitise the figures, or take the same quantity from the Phase VI data of package C); Simpson et al. 2022, https://doi.org/10.1002/we.2703 .
- **Done when:** a velocity-field figure (analytic, pin, port, difference) and the Cn-against-azimuth figure with measurement exist, with the six items of §2.
- **Size:** medium. Part (ii) shares data with C.

### C. NREL Phase VI rotor against measurement (benchmark 3, precision)

- **Do:** obtain the measured data for the upwind, zero-yaw wind-speed sweep (which sequence that is must be read from Hand et al. 2001; I believe Sequence S, not verified) and, if used by B, the downwind sequences; run `UAE_Upwind_Rigid_WRamp_PwrCurve` with pin and port; compare power, low-speed-shaft torque and root flap moment against wind speed with the measurement.
- **Resources:** DOE Wind Data Hub, project `uae6`, e.g. https://a2e.energy.gov/data/uae6/uae6.z23.00 (that link is Sequence X, DOI 10.21947/1483944; CC BY 4.0; whether a download needs an account has not been checked); test description: Hand et al. 2001, NREL/TP-500-29955; blind-comparison results and measurement uncertainty: Simms et al. 2001, https://docs.nlr.gov/docs/fy01osti/29494.pdf ; decks in `r-test/glue-codes/openfast/UAE_*` and `UAE_VI/`.
- **Done when:** `reference/` holds the downloaded files, their URL and licence, and a script that produces the measured table; the precision table has pin against measurement, port against measurement and port against pin.
- **Risk:** the download needs a person (account, data-use terms). Do not copy numbers by hand from a paper without recording the page and figure.
- **Size:** medium; the data handling is most of it.

### D. BAR rotor with OLAF (benchmark 3, performance and wake visualisation)

- **Do:** build a long-wake variant of `ad_BAR_OLAF` (more wake panels, longer run) and two or three sizes around it; run pin (1 and 8 threads) and port (CPU 1 and 8 threads, H100); report time, speed-up, the error-against-time curves, and wake VTK frames pin against port.
- **Resources:** deck `r-test/modules/aerodyn/ad_BAR_OLAF`; models https://github.com/NatLabRockies/BAR_Designs ; published OLAF, BEM and LES results: Shaler et al. 2023, https://doi.org/10.5194/wes-8-383-2023 , data https://doi.org/10.5281/zenodo.7697586 ; existing per-unit timings in `tests/biotsavart-direct/unit.md`, `tests/treecode/unit.md`; wake VTK output is switched on with `WrVTk` in `OLAF.dat`.
- **Depends on:** package F for the final speed-up (the unported wake convection limits it); the runs themselves can start now.
- **Size:** medium; GPU queue waits of hours to days.

### E. Common harness (this repo's agent)

`benchmarks/run.sh` (one case, one tree, one configuration → a run directory) and `benchmarks/compare.py` (the port-against-pin metrics of §3 from two run directories) exist and were tried on one case. Still to write: the comparison against a reference table, `plot.py` (the standard figures) and the layout check. Packages A–D then only add decks, reference data and case-specific plots.

### F. Wake convection on the GPU (this repo's agent)

The one piece of unported code on the benchmark's time-step path (`FVW.f90` convection and its glue). Needed for the end-to-end speed-up of D.

Analysis (2026-12-20): [olaf-convection-placement.md](olaf-convection-placement.md), card `tests/wake-convection/unit.md`. The port runs in the Kokkos **host** execution space on the Fortran-owned state; running it on the GPU needs a later wake-residency unit, because the marker positions go to InflowWind on the host every step (decision #14).

### G. Gates and colleagues' kernels (owners of those units)

Benchmarks 2 and 3 run through AirfoilInfo, UnsteadyAero and BEMT. AirfoilInfo is opt-in in the build; some UnsteadyAero and BEMT gates are open. Either they are wired in and gated before the final runs, or the report states that those parts ran as Fortran.

## 5. Where things are

| What | Path |
|---|---|
| Gate trees of `main` (`4a74044`): pin, off, omp, fomp, cuda-h100 | `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/main1-<config>` |
| Build a tree | `tools/openfast-build.sh <config> <dir>` |
| r-test decks | `deps/openfast/reg_tests/r-test/` (never edit; copy a case before changing it) |
| Compare `.outb` channel data | `tests/biotsavart-direct/cmp_outb.py` |
| Python for the r-test tools | `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest` |
| GPU job template | `tests/overlay/gate_main.sbatch` (H100; the portable OpenBLAS line is required on the GPU nodes) |

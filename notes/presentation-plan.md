# Presentation plan: what we show, what we already have, what still needs a run

2026-12-21. The final presentation is due in about one day.

**Rule (user): no duplicate runs.** A run is repeated only when the code it measures has changed since it was recorded, or when the recorded run cannot support the claim (for example, a timing from a single run).

Inputs to this plan:
- `benchmarks/benchmark_elliptical_wing.pdf` (3 pages);
- `benchmarks/benchmark_cylinder.pdf` (4 pages);
- `benchmarks/phase-vi-bar/report/README.md` and its figures (benchmark 3 has no PDF yet);
- `notes/benchmarks.md` §2–3 (deliverables and metrics);
- the dry-runs of 2026-12-21 on the final tree.

## 1. What changed since the recorded runs

| Benchmark | Recorded with | Code on its path changed since then? |
|---|---|---|
| 1 Elliptical wing (OLAF) | overlay `afd8249` (2026-12-15), Apple M4, 1 thread | **Yes.** Ported since then: OLAF step glue, wake convection, wake packers, OLAF per-step host routines, setup, driver step. |
| 2 Cylinder (BEM, tower) | `codex/nodal-main` `7334d62` (2026-12-16), Intel Core Ultra 7 255H laptop, 1 thread | **Slightly.** Setup, driver step and ADI changed. The tower and BEM kernels that dominate this benchmark did not change. |
| 3 Phase VI (BEM) + BAR (OLAF) | an older port: Apple M5 Pro (serial), plus Discovery node `gpu317` (Xeon 8592+ and H100, job 8537717) | **Yes for BAR** (the same OLAF changes as benchmark 1). Phase VI changed only slightly, like benchmark 2. |

Strict mode is byte-identical to the original OpenFAST in every check, both in the recorded runs and in today's dry-runs on the final tree:
- benchmark 1: 7/7 outputs identical;
- benchmark 2: 39/39 outputs identical in strict mode, and 39/39 in fast mode too.

So **every accuracy result** (against theory, tunnel data and measurements) is still valid for the final code. Only **timings** have gone stale.

## 2. Slide-by-slide: content, source, status

Status codes:
- **REUSE**: exists as is.
- **REDRAW**: exists, but needs re-rendering from existing data or a short script.
- **RUN**: needs new runs (§3).
- **NEW**: needs a new script or figure.

| # | Slide | Statistics | Visualization | Source | Status |
|---|---|---|---|---|---|
| 1 | What was migrated | Units ported. AeroDyn lines in C++ vs Fortran. Per-routine verification counts (L0 cases, mutations caught). Bitwise claims. | Module map coloured by state (done / kernels / Fortran); routine counts per file | `notes/progress.md`, unit cards `tests/*/unit.md`. A script must produce the counts (numbers in notes come from scripts). | NEW (script + figure) |
| 2 | How we verify | Gate list: API, regression, performance. The equivalence chain: strict mode bitwise against the original, then fast mode against strict. | One diagram: original → strict → fast → GPU | `notes/criteria.md`, `notes/architecture.md` | NEW (diagram only) |
| 3 | Cost of the migration | Total USD (API-equivalent), active hours, tokens, CPU-h and GPU-h per unit and phase | Bar chart by unit; cumulative cost over time | `tools/cost/ledger.csv`. The token table on page 3 of the benchmark 1 PDF covers only two migrations; replace it with ledger totals. | NEW (script from ledger) |
| 4 | B1: lift and circulation against Prandtl | CL from the original and from Kokkos (0.47549524 both); error against theory 0.217%; max \|ΔCl\| 1.9e-10; error against panel count | PDF fig. 1 (span circulation, Cl, CL error, Γ error vs panels) | `elliptical-wing/report/figures/lifting_line.*` | REUSE |
| 5 | B1: the wake | Max vertical-velocity difference 1.0e-8 m/s; 172 of 126,630 samples differ at VTK precision | PDF figs. 2–3 (velocity slices, difference map) | `wake.*`, `wake_difference.*` | REUSE |
| 6 | B2: potential flow around the tower | Max error against analytic: 3.55e-15 axial, 8.88e-16 transverse; port equal to the original everywhere | PDF page 1 (analytic, original, strict, error field) | `cylinder/report/figures/field.png` | REUSE |
| 7 | B2: tower shadow against the tunnel | RMSE: off, Powles, Eames at 7 and 17 m/s; dip minimum and azimuth | PDF pages 2–3 | `shadow.png`, `tunnel-errors.png` | REUSE |
| 8 | B3: Phase VI against measurement | Power, torque and flap-moment RMSE against the tunnel; port vs original ≤ 2e-14 | `phase-vi.png` | `phase-vi-bar/report/` | REUSE |
| 9 | Precision summary, all benchmarks | Per benchmark and mode: channels identical / total; max relative difference; error against time | One table plus the drift plot (BAR `drift.png`, B2 page 4) | `report/precision.csv`, `checks.csv` of each benchmark, and today's dry-run checks | REDRAW (one combined table; add the final-tree counts) |
| 10 | B1 run time vs panel count | Median and IQR per configuration; speed-up | PDF fig. 4 | timings from `afd8249` on an M4 | **RUN** (code changed): CPU, final tree, same node as B3 |
| 11 | B2 CPU cost | Per-step time, original vs strict vs fast | PDF page 4 | single runs on a laptop ("single observations do not establish a speedup") | **RUN** (statistics): repeats on the same node |
| 12 | BAR: cost of a longer wake, CPU vs GPU | Time per trajectory and per step vs segment count; CPU 1 and 8 threads; H100; crossover point | `cost.png` | older port, `gpu317`, single runs | **RUN** (code changed + statistics). GPU part: §4. |
| 13 | BAR: wake geometry | Segment geometry at 3 times, original vs port | `wake.png` (4 VTK frames per run) | `phase-vi-bar/runs/*/evidence.tar.xz` | REUSE as a still |
| 14 | **Animation: BAR wake roll-up**, original vs port side by side, plus a difference panel | Max segment-position difference per frame (text overlay) | MP4/GIF, about 10 s | **Missing:** the archives hold only 4 frames (BAR) and 11 frames (B1), too few for motion | **RUN** (new VTK output, CPU only) + NEW render script |
| 15 | Summary | Speed-up range, bitwise status, cost | one table | from slides 9–12 and 3 | NEW (after the runs) |

## 3. Runs still needed (none duplicates a recorded run)

**One timing campaign on one CPU node type** (`med`, Intel Sapphire Rapids, which bills 48/min for 8 cores, about 40× less than an H100). The final trees are `final-omp` and `main1-pin`, at main 9cea513.

| Run | Why it is not a duplicate | Content | Estimated cost |
|---|---|---|---|
| R1: B1 timing | OLAF code changed; the old numbers came from an M4 | `elliptical-wing/run.py`, original vs strict vs fast, 1 thread, default repeats (24 on the stock grids, 6 on the panel sweep) | under 30 min on `med` (the dry-run with 3 repeats took 4 min on the overloaded login node) |
| R2: B2 timing | the recorded runs are single observations | `cylinder/run.py`, original vs strict vs fast, **5 repeats** (5 output directories) | about 15 min |
| R3: BAR + Phase VI CPU timing | BAR code changed; the recorded runs are single and on another cluster | `phase-vi-bar/run.py --device cpu`, 1 and 8 threads, **3 repeats** | about 45 min |
| R4: BAR wake animation frames | no recorded run has enough frames | one BAR case (`bar-90`, 120 steps), original and strict port, VTK every step; 2 runs | a few minutes on `med` or the login node |

Total: about 2 h on `med` at 8 cores, about 6,000 billing-minutes. That is 3% of one 45-minute H100 job.

## 4. GPU (open decision)

**The constraint:**
- The group's billing budget is 98.5% used.
- About 36,600 billing-minutes are left; one H100 bills 1,876/min, so that is about 19 min of one H100 for the whole group.
- The three submitted H100 jobs are on hold (3015276, 3015713, 3015714).

| Option | What the slide shows | Cost |
|---|---|---|
| G1: reuse | the recorded BAR H100 numbers (older port, `gpu317`), labelled as such. Today's ports changed host-side code; the GPU kernels are the same. | none |
| G2: one GPU-only job | BAR CUDA strict + fast only (the CPU numbers come from R3); about 5–10 min | 10,000–19,000 billing-minutes: up to half or all of the group's remainder |
| G3: budget raised by the PI or admins | release the held jobs as submitted | as submitted |

## 5. What is not shown (say so on a slide)

- Mutation testing and the full regression suite of the units ported on 2026-12-20/21 (deferred; cluster jobs skipped).
- GPU correctness of the host-side ports (they run on the host by design).
- Off the benchmark path, still Fortran: the C binding, the linearization Jacobians, the rest of OLAF (VTK output, source panels, init, input file), driver setup, the UnsteadyAero remainder, and the AeroAcoustics layout.
- Open item: the `init_dump` differences in u/y/m after setup (`tests/ad-setup-linear/unit.md` §4/§6).

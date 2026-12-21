# Presentation plan (course project): show what we built

2026-12-21. The presentation is due in about one day. It is a course presentation, not a paper: show the results, keep it short.

**Rule (user): no duplicate runs.** We reuse everything already in the benchmark PDFs and reports. A new run is made only where today's code is faster than the recorded numbers show, or where nothing exists yet (the animation).

Why the accuracy results stay valid: strict mode is byte-identical to the original OpenFAST in the recorded runs and in today's dry-runs on the final tree (benchmark 1: 7/7 outputs; benchmark 2: 39/39). So every accuracy figure still holds for the final code.

## Slides

| # | Slide | Headline | Figure | Status |
|---|---|---|---|---|
| 1 | What we did | AeroDyn (Fortran) migrated to C++/Kokkos behind its unchanged API, one unit at a time, by AI agents with automatic verification | module map coloured by state; counts of units and routines | NEW (small script over `notes/progress.md`) |
| 2 | How we know it's right | every unit is checked against the original: byte-identical in strict mode | one diagram: original → strict → fast → GPU | NEW (diagram) |
| 3 | B1 Elliptical wing vs Prandtl | Fortran and Kokkos give CL = 0.47549524, identical to 8 decimals; 0.22% from theory | PDF fig. 1 (circulation and Cl along the span) | REUSE |
| 4 | B1 the wake | velocity field across the wake, original vs Kokkos: max difference 1e-8 m/s | PDF fig. 2 | REUSE |
| 5 | B2 Flow past a cylinder | matches the analytic potential flow to 3.6e-15 m/s; tower shadow against wind-tunnel data | PDF pages 1–2 | REUSE |
| 6 | B3 NREL Phase VI vs measurement | power, torque and flap moment against tunnel data at 21 wind speeds; port = original to 2e-14 | `phase-vi.png` | REUSE |
| 7 | **Speed** | B1 up to about 3× on one CPU thread (today's code; it was 1.98× in the PDF); BAR on CPU threads and on an H100 | B1 fig. 4 and BAR `cost.png`, redrawn with the new numbers | RUN (R1, R2) |
| 8 | **Animation: BAR vortex wake** | the wake rolling up behind the rotor, original and Kokkos side by side | MP4/GIF, about 10 s | RUN (R3) + render script |
| 9 | Cost of the migration | total USD (API-equivalent), hours and tokens for the whole migration | bar chart by unit from the ledger | NEW (script over `tools/cost/ledger.csv`) |
| 10 | Summary | speed-ups, bitwise agreement, cost | — | NEW |

## Runs (CPU only, cheap)

Run on `med`, which bills about 48/min for 8 cores, roughly 40× less than an H100. Trees: `final-omp` against `main1-pin`.

| Run | Why | Content |
|---|---|---|
| R1 | today's OLAF ports make B1 faster than the PDF shows | `elliptical-wing/run.py`, default repeats, 1 thread |
| R2 | same reason for the BAR case | `phase-vi-bar/run.py --device cpu`, 1 and 8 threads |
| R3 | no recorded run has enough frames for an animation (BAR has 4, B1 has 11) | one BAR case, original and port, VTK output every step |

Together: about 1.5 h of one `med` job.

**GPU:** reuse the recorded BAR H100 result (`gpu317`). The group's billing budget has about 19 H100-minutes left, so the held jobs (3015276, 3015713, 3015714) stay on hold unless the budget is raised.

**B2 timing:** reuse the PDF's page 4 as is; B2 isn't a speed showcase.

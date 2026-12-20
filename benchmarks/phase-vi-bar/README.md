# Benchmark 3 · Phase VI and BAR

[Results and figures](report/README.md) · [Team plan, packages C and D](../../notes/benchmarks.md) · [Per-run timings](perf/perf.csv) · [Precision](report/precision.csv)

Two rotors answer two questions. The NREL Phase VI experiment measures how closely a simulated turbine reproduces real loads. The BAR case measures the cost and numerical effect of running the OLAF vortex wake through the Kokkos overlay. The original version in this report is the team's frozen OpenFAST revision, called the *pin*.

![Phase VI tunnel, original and Kokkos results with absolute port differences](report/figures/phase-vi.png)

![Full-wake sizes and costs](report/figures/cost.png)

## Check the results offline

Run from this directory, with Python 3.10+ and the [project submodules](../../README.md#getting-started) initialized. The checks do not run a solver, fetch measurements or require a GPU.

```sh
python3 -m pip install -r requirements.txt
python3 check.py
```

The check regenerates both DOE tables from the archived workbook and prepares the inputs again from r-test. It verifies deck hashes, compares the archived Serial runs, checks the coordinate and circulation data in the VTK frames, then verifies the published timings, power and load errors and per-step maxima. For the cluster runs it checks the logs, manifests, metadata, timing ratios and measured targets. Recomputing those trajectories requires the solver outputs from Discovery or a new run.

To inspect the files or recreate the figures, use a fresh directory.

```sh
work=$(mktemp -d)
python3 pack.py unpack . "$work/raw"
python3 metrics.py "$work/raw" "$work/serial"
python3 render.py "$work/raw"
```

The unpack command restores the input decks and all Serial case directories, including text and binary outputs, VTK, standard output, command lines, run metadata, return codes and input checksums. The figure script reads the published tables and the restored VTK files. To change the data, first use the collection step below.

## What produced the tables

| Dataset | Generator | What is compared |
|---|---|---|
| [Sequence S](reference/phase-vi/README.md) | [DOE statistics workbook and extraction](reference/phase-vi/extract.py) | 37 nominal zero-yaw trials grouped at 21 wind speeds |
| [Phase VI](phase-vi/README.md) | [Wind and output settings](phase-vi/prepare.py) and [three-turn averages](phase-vi/extract.py) | Original ramp and a stepped sweep, with power, shaft torque and blade 1 root flap moment |
| [BAR](reference/bar/README.md) | [AeroDyn driver and OLAF configuration](bar/prepare.py) | Original and Kokkos at each of four wake lengths |
| [Wake geometry](report/wake.csv) | [VTK reader](bar/extract.py) and [projection](bar/plot.py) | Global coordinates, segment endpoints and circulation at four times |
| [Timings](perf/perf.csv) and [errors](report/precision.csv) | [Run matrix](run.py) and [reduction](metrics.py) | Same inputs, source revisions, node, job and time grid for each pair |

Source revisions are [overlay afd8249](https://github.com/MM0n5Ter/OpenFAST-kokkos/commit/afd824960d544bcb6416795ef01f71c146ccb2bb), [OpenFAST 12fa3fc](https://github.com/OpenFAST/openfast/commit/12fa3fc671502a40f1071d323c4dbfb522e29b3f) and [r-test dfb039d](https://github.com/OpenFAST/r-test/commit/dfb039d20845b292c2df21fdf2dcbe1b1eb499b3). All builds used Release, double precision, OpenBLAS, Kokkos 5.3.0 for the port and a single BLAS thread. Local Serial used Apple M5 Pro, AppleClang 21, GNU Fortran 16.2 and OpenMP off. [Discovery build flags](build-discovery.sh) use GCC 13.1, OpenMP for both CPU trees and CUDA 12.8 for the H100 tree.

Both decks set `UA_Mod=0`. The experiment's name includes “Unsteady Aerodynamics”, but these runs use steady airfoil coefficients. The default overlay retains the Fortran AirfoilInfo path (`OFK_AFI_ENABLED` unset), the Fortran BEMT driver with ported routines in BEMTUncoupled, and host wake convection. No claim is made here about passing individual module gates or the entire OpenFAST regression suite.

## Repeat the runs

Use the [project build instructions](../../notes/overlay.md) or the Discovery example below. The runner expects sibling build directories under `$BUILDS`. The original is `build-pin`. The overlay uses `build-serial`, `build-omp` or `build-cuda`. A Serial comparison requires a Serial pin. For the Discovery matrix, the CPU pin is OpenMP-enabled.

```sh
work=$(mktemp -d)
python3 run.py "$work/local" --builds "$BUILDS" --device serial
python3 metrics.py "$work/local" "$work/serial"
python3 pack.py pack "$work/local" "$work/archive"
```

On Discovery, submit from an empty working directory with `B3_SOURCE` set to this repository's root and `B3_KOKKOS` set to the parent of the `kokkos-omp` and `kokkos-cuda` installs. The optional `B3_PIN` points to a separate checkout at the same OpenFAST and r-test pins. Export these variables before submitting. Python and NumPy must be available in the batch environment.

```sh
scripts="$B3_SOURCE/benchmarks/phase-vi-bar"
p=$(sbatch --parsable -p cpu "$scripts/build-discovery.sh" pin)
o=$(sbatch --parsable -p cpu "$scripts/build-discovery.sh" omp)
g=$(sbatch --parsable -p cpu "$scripts/build-discovery.sh" cuda)
sbatch -p interactive --gres=gpu:H100:1 --dependency=afterok:$p:$o:$g \
  "$scripts/run-discovery.sh" both
```

The job runs the 1- and 8-thread CPU cases and both H100 modes sequentially on the same node. For CPU-only use `-p cpu`, omit the GPU resource request and use `cpu` as the final argument. A separate CPU-only job serves as a cross-check and is excluded from the same-node speedups.

For an existing job with results at `$JOB`, the following commands reproduce the tables, save complete evidence and write a new report tree under `$work/review`. Run them from this benchmark directory. Use a directory with no previous results.

```sh
python3 metrics.py "$JOB" "$work/discovery"
python3 pack.py records "$JOB" "$work/discovery"
python3 pack.py pack "$JOB" "$work/full-cluster-archive"
python3 collect.py "$work/serial" "$work/discovery" --home "$work/review"
python3 render.py "$work/local" --home "$work/review"
```

## Evidence and scope

- [Inputs](input/decks.tar.xz) and [Serial evidence](runs/) contain the complete solver files. The archives replace machine-specific build and working directories with `$BUILDS` and `$WORK` and the local computer name with `local`. Numerical outputs retain their original bytes.
- For Discovery, each `records.tar.xz` contains command lines, environment settings, logs, build and input hashes, timings and exit codes. The full remote solver files remain in the job directory on Discovery. The public comparison tables cover every output channel. The full matched job was `8537717` and the independent CPU job was `8538056`. The matching raw archive is `ofk-b3-dec15/both-8537717.tar.xz` under the submitter’s scratch directory (SHA-256 `387ae488a33ce999a98403def511d2509761c7fa099ab133182896992f9d8581`). Scratch storage is temporary. The cluster file manager had downloads disabled at publication.
- The case runner uses the team's [command file layout](../run.sh) with a separate working directory for each case. Its nested decks preserve relative paths to shared airfoil and blade files. The runner never edits r-test. Separate VTK and profiling runs are excluded from timing comparisons.
- A new timing is a new observation. Each table entry is a single process run on shared hardware. Use repeated allocations and a larger sweep before drawing conclusions beyond these cases.

# Tower dispatch check · Kokkos OpenMP

[New runs and counts](active.csv) · [Port archives](openmp.tar.xz) · [Original CPU report](../report/README.md)

The default tower path for these small cases uses a serial host loop. We enabled the staging buffers and Kokkos DefaultExecutionSpace kernel with OFK_TWR_NMIN=1 and requested final counters with OFK_TWR_PROFILE=1. The backend was **OpenMP, one CPU thread**. The counter named device in the code records dispatch through that kernel even on CPU. It does not prove GPU execution or host-to-GPU transfer.

| Mode | New processes | Tower calls through Kokkos | Identical case channels vs original |
|---|---:|---:|---:|
| Strict | 37 | 30,235 / 30,235 | 2,683 / 2,683 |
| Fast | 37 | 30,235 / 30,235 | 2,683 / 2,683 |

Each mode covers 33 field slices with 7 calls each and four active shadow cases with 7,501 calls each. The 39 original runs and four port controls with tower effects off were reused. The full numeric comparisons include both controls per mode. The field, shadow, precision and channel-count tables agree with the original CPU report. Wall times in active.csv include profiling and process launch. This check provides no speedup estimate.

## Audit without a solver

From benchmarks/cylinder with the [analysis dependencies](../README.md), run

```sh
sha256sum -c archives.sha256
d=$(mktemp -d)
tar -xf runs/pin.tar.xz -C "$d"
tar -xf staged/openmp.tar.xz -C "$d"
python check_staged.py "$d" "$d/audit"
cmp staged/active.csv "$d/audit/active.csv"
```

The checker verifies the recorded r8 counters and rejects an OpenMP log presented as CUDA, the wrong mode, partial dispatch and missing counters. The solver runner can reproduce this local check by appending `--tower-backend OpenMP --reuse-host PATH` to the run command in the guide. PATH must contain the three original CPU run directories. The runner checks the host, executable, environment settings and input hashes before reuse.

## Future CUDA run

Only use this on an authorized GPU node with a matching original build and CUDA port, after the integration gate. No cluster run has been made here. Set CPU_MODEL and GPU_MODEL from the allocated node and set PIN and CUDA_PORT to the corresponding build roots. Use a fresh scratch directory. These commands run a new baseline on the same node and keep the output separate from CPU results.

```sh
d=$(mktemp -d)
tar -xf input/decks.tar.xz -C "$d"
python run.py "$d/input" "$d/runs" "$PIN" "$CUDA_PORT" --cpu "$CPU_MODEL" --gpu "$GPU_MODEL" --tower-backend Cuda
python analyze.py "$d/runs" --backend Cuda --output "$d/results"
```

Review report/dispatch.csv, report/checks.csv and report/precision.csv in the new results. The CUDA path requires a Cuda banner and positive matching counters in all active cases. The two controls per mode have no tower calls. Record the node allocation and driver version separately. The forced threshold tests correctness and includes GPU initialization. It does not represent default production placement.

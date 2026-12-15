# UnsteadyAero differential tests

The oracle compiles the original pinned UA module under the name
`UnsteadyAero_ref`. The reference and candidate use the same unchanged
Fortran types, AirfoilInfo code and NWTC libraries. Each simulation keeps its
own input, output, state, parameters and mutable workspace.

## Reproduce the tests

From the repository root, with both nested reference checkouts initialized:

```sh
git submodule update --init deps/openfast
git -C deps/openfast submodule update --init reg_tests/r-test
python3 tests/unsteadyaero/run_local.py \
  --toolchain-prefix "$HOME/.cache/openfast-kokkos/ua-env" \
  --kokkos-root "$HOME/.cache/openfast-kokkos/kokkos-5.3-serial"
```

This command builds the pinned UA driver, runs its original `ua_redfreq`
regression, and builds the L0 harness. The production candidate is the
overlay in `src/modules/aerodyn/src/UnsteadyAero.f90`, compiled with
`OPENFAST_KOKKOS` and linked to the same `ofk_kernels` library as AeroDyn.
`--kokkos-root` must point to an installed Kokkos 5.3 series. Omit it to
exercise the Fortran-only oracle. `--baseline-only` runs just the upstream
driver and numerical output checks.

On a CUDA compute node, activate the project's C++/Fortran/CUDA toolchain and
supply its installed CUDA Kokkos prefix. Use `--require-cuda` to reject a CPU
installation. The batch test prints the execution space and compares results
after the synchronous device-to-host copy. AeroDyn's existing per-node calls
use the host path even in a CUDA build. The standalone batches exercise the
default execution space across independent nodes.

On Discovery, from the checkout with the prebuilt double-precision baseline
and Hopper Kokkos under `$UA_ROOT`, use:

```sh
sbatch --export=ALL,UA_ROOT="$UA_ROOT" tests/unsteadyaero/discovery-h100.sh
```

To repeat the CPU acceptance sweep on Discovery, use two Release builds of the
same frozen source with GNU 13.1, double precision, OpenMP and the same BLAS.
Build the reference directly from the submodule. Enable the production overlay
and the Kokkos OpenMP installation in the second build.

```sh
module load gcc/13.1.0 cmake/4.4.3 openblas/dynamic/0.3.18
export CMAKE_POLICY_VERSION_MINIMUM=3.5
common=(-DCMAKE_BUILD_TYPE=Release -DDOUBLE_PRECISION=ON -DOPENMP=ON
        -DBUILD_TESTING=OFF -DBUILD_UNIT_TESTING=OFF -DBLA_VENDOR=OpenBLAS)
cmake -S deps/openfast -B "$UA_ROOT/omp-pin" "${common[@]}"
cmake -S deps/openfast -B "$UA_ROOT/ua-port" "${common[@]}" \
  -DOPENFAST_KOKKOS=ON -DKokkos_ROOT="$UA_ROOT/kokkos-omp" \
  -DCMAKE_PROJECT_INCLUDE="$PWD/src/cmake/ofk_overlay.cmake"
for build in omp-pin ua-port; do
  cmake --build "$UA_ROOT/$build" --target unsteadyaero_driver --parallel 8
done
sbatch tests/unsteadyaero/discovery-cpu.sh \
  "$UA_ROOT/omp-pin/modules/aerodyn/unsteadyaero_driver" \
  "$UA_ROOT/ua-port/modules/aerodyn/unsteadyaero_driver" "$UA_ROOT/ua-cpu-results"
```

The job runs all six dynamic models in the original 60-, 12,000- and 60,000-step
cases. One warm-up pair precedes each set of five or seven recorded pairs.
The executables alternate order. Each JSON file records both sets of timings,
executable hashes, maximum differences across decoded channels, the threshold
and any models that exceeded it. A failed case gives the Slurm job a nonzero exit.
For the longer confirmation on the same allocation, call `time_drivers.py`
with `--repeats 21`, the same drivers, models and amplitude. Use
`--cycles 1 --threads 1 --gate P4` on node-local storage and
`--cycles 200 --threads N --gate P2` on shared scratch for N = 1, 4 and 8.
Pass `--require-identical` and a separate `--output` for each run.

For an optional timing sweep on the allocated GPU node, run
`l0_ua_attached_batch --timings` from the built harness directory. For each
of 1, 64, 4096 and 32768 stations it times seven complete calls after warmup
and reports the median elapsed time. The CUDA batch includes allocation and
both transfers. The comparison covers attached flow only.

The optional `--toolchain-prefix` supplies CMake, Python/NumPy, Fortran and
OpenBLAS. Omit it when those are already on the path. On macOS arm64 the
local toolchain can be reproduced with:

```sh
micromamba create -y -p "$HOME/.cache/openfast-kokkos/ua-env" \
  -f tests/unsteadyaero/environment-osx-arm64.yml
```

Builds and logs go to `~/.cache/openfast-kokkos/ua-<project-commit>/`.
`--build-root` supplies an alternative directory without whitespace. A
source symlink there works around upstream shell and CMake quoting. The
runner verifies both frozen commits and rejects tracked changes. It writes
`baseline-results.json` for the original UA2 and UA3 trajectories, plus
`summary-kokkos.json` or `summary.json` for the selected run.

To reuse a separately built double-precision pin with the same GNU Fortran
compiler:

```sh
cmake -S tests/unsteadyaero -B /path/without/spaces/ua-oracle \
  -DOPENFAST_SOURCE=/path/to/deps/openfast \
  -DOPENFAST_BUILD=/path/to/built/pin \
  -DUA_TEST_KOKKOS=ON -DKokkos_ROOT=/path/to/kokkos-install
cmake --build /path/without/spaces/ua-oracle --parallel 4
ctest --test-dir /path/without/spaces/ua-oracle --output-on-failure
```

For CUDA-only verification, also pass `-DUA_REQUIRE_CUDA=ON`. For a pure
Fortran comparison, omit both Kokkos options. The CMake harness checks the
pin's compiler path and `DOUBLE_PRECISION` before sharing its `.mod` files.
Both UA Fortran modules compile with `-ffp-contract=off` and
`-fstack-reuse=none`.

## What each case tests

| Test | Input and check |
|---|---|
| `ua_redfreq` (original driver) | Upstream UA2 and UA3, including stored reference data, channel names and units |
| `l0_ua_ref_repeat` | Independently initialize two frozen-model instances and compare their histories |
| `l0_ua_current` | Models 2 and 3, varying speed, 2° and 12° pitch amplitudes, `ShedEffect=true` |
| `l0_ua_shed_off` | Models 2 and 3 with `ShedEffect=false`, as used by OLAF |
| `l0_ua_multi_instance` | Interleave two independent model instances and inputs in one process |
| `l0_ua_mutation` | Reject perturbations of each coefficient, one discrete state, a status alone and a message alone |
| `l0_ua_other_models` | Models 4 through 7, both pitch amplitudes, full state and diagnostic outputs |
| `l0_ua_derivative_methods` | Models 4–6 with shed off, all four integration methods and direct public derivative calls |
| `l0_ua_multi_node` | Models 2–7 on two blades and three unequal stations per blade, including all-node initialization and full-grid state checks after each node |
| `l0_ua_multi_re` | Models 2 and 3 on the five measured Reynolds-number tables in `Polars.dat`, including every table, interpolation interval and both clamps |
| `l0_ua_input_history` | Public model 4 RK4 updates with one, two and three input samples. Invalid history lengths and coincident times must produce identical full diagnostics and preserve state |
| `l0_ua_multi_user` | Models 2–6 on both control-setting tables in `NACA64_A17_2Prop.dat`. Model 2 also checks one-time Mach warnings, fatal errors and complete diagnostic text for failed polar and UA parameter interpolation |
| `l0_ua_low_speed` | Models 2–7 at zero and one floating-point step below, exactly at and above the public speed guard |
| `l0_ua_disabled` | Steady-only mode 0 |
| `l0_ua_invalid` | Frozen and candidate reject model 8 and disabled lookup with the same error status and text |
| `l0_ua_attached_batch` | Default-space Kelvin chain, separation, vortex, transition and load kernels against their scalar paths. Seeds 1 and 7, 257 mixed stations per seed, every returned field, bounds sentinels and repeated execution |
| `l0_ua_model_batch` | Default-space continuous-family and Boeing–Vertol numerics against their scalar paths |

The frozen DU21 `ua_redfreq` fixture supplies models 0 and 2–6. Model 7
uses the frozen NACA 0018 `ad_VerticalAxis_OLAF/Polars.dat` fixture, which
supplies the relative thickness required by Boeing–Vertol. The public-entry
tests verify that the requested dynamic model remains enabled. They simulate
240 steps at `dt=1/120 s`. At each step, the harness computes the output at
`t` and then advances state to `t+dt`, in upstream driver order.

The public-entry comparisons require finite and bitwise-identical five force
and moment coefficients, allocated diagnostic output channels, all captured
states and history buffers, shape and allocation markers and mutable flags.
For continuous models the comparison includes the directly evaluated state
derivative following the first step. Status codes and messages are compared
separately for each routine. The harness restores the saved step-64 context,
replays steps 65–96, then reinitializes and replays the full trajectory.
Mutation tests change the same observations used in the real comparison.

## Interpretation

The production public-entry checks measure CPU arithmetic agreement. The batch
checks compare portable kernels on the configured execution space with the CPU
kernels using independent station records. Serial Kelvin batches require bit
equality. CUDA Kelvin batches must agree to within `1e-12` of the maximum
absolute reference for each field and repeat bitwise within a process.
Neither run measures whole-turbine speedup. The UA harness targets GNU
Fortran double precision. A production single-precision or Kokkos-off
build uses the original formulas.

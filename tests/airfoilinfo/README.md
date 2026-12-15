# AirfoilInfo port and verification

AirfoilInfo reads the airfoil tables that AeroDyn uses. Given an angle of attack and, for some tables, a Reynolds number or a control setting, it returns the aerodynamic coefficients and parameters needed by UnsteadyAero. Existing Fortran callers keep the same interface.

**Start with the [unit results](unit.md).** The [H100 and OpenMP record](results/2026-12-11-discovery.json) contains the Slurm job IDs, numerical errors, CPU timings and source hashes. The [local record](results/2026-12-11-local.json) lists the integration cases and the measured differences in their outputs.

## Run the differential tests

Use the repository's pinned OpenFAST and r-test checkouts. The example assumes GNU Fortran, a double-precision frozen build and an installed Kokkos 5.3.x. Use the same Fortran compiler for the reference libraries and the tests. Build the frozen libraries separately with the normal OpenFAST options for the platform.

```sh
git submodule update --init deps/openfast
git -C deps/openfast submodule update --init reg_tests/r-test
cmake -S deps/openfast -B "$WORK/pin" -DCMAKE_BUILD_TYPE=Release -DDOUBLE_PRECISION=ON
cmake --build "$WORK/pin" --target unsteadyaero_driver --parallel

cmake -S tests/airfoilinfo -B "$WORK/afi" -DCMAKE_BUILD_TYPE=Release \
  -DOPENFAST_BUILD="$WORK/pin" -DKokkos_ROOT="$KOKKOS_PREFIX"
cmake --build "$WORK/afi" --parallel
ctest --test-dir "$WORK/afi" --output-on-failure
"$WORK/afi/time_afi" "$PWD/deps/openfast/reg_tests/r-test"
```

Set `WORK` to a build directory and `KOKKOS_PREFIX` to your installation. For a CUDA L0 build use the CUDA Kokkos installation, `-DCMAKE_CXX_COMPILER="$KOKKOS_PREFIX/bin/nvcc_wrapper"` and `-DAFI_REQUIRE_CUDA=ON`. A build that would execute the tests on the CPU then fails configuration or compilation. To repeat the linear-Reynolds variant or pin-against-pin control, configure a separate tree with `-DAFI_LINEAR_RE=ON` or `-DAFI_TEST_PORT=OFF`.

The original AFI is compiled under a different module name. The reference and candidate each initialize their own parameter record. The test build also compiles the unchanged registry and NWTC interpolation sources with matching floating-point flags. This avoids one-sided fused multiply-add on machines that enable it in their cached release library.

## Run the H100 and OpenMP checks on Discovery

From this checkout, point `AFI_BASE` at the directory holding `baseline`, `kokkos-omp` and `kokkos-cuda` built using GNU 13.1. The script checks the OpenFAST and r-test revisions. Each submission gets a separate build directory.

```sh
export AFI_BASE=/path/to/discovery/builds
sbatch tests/airfoilinfo/discovery.sh omp
sbatch --gres=gpu:H100:1 tests/airfoilinfo/discovery.sh cuda
```

The OpenMP job also times three paired public lookups and runs five batch cases with four threads. The CUDA job launches two kernels per fixture, compares against the independent Fortran answers and checks that repeated output is bitwise identical.

## Build the production driver before the shared CMake change

The AFI-specific [overlay](overlay.cmake) extends the existing project overlay after its targets exist. It attaches the host and lookup objects to `basicaerolib`. Use an absolute path when configuring from the repository root.

```sh
cmake -S deps/openfast -B "$WORK/afi-on" -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=ON -DDOUBLE_PRECISION=ON -DOPENFAST_KOKKOS=ON \
  -DKokkos_ROOT="$KOKKOS_PREFIX" -DCMAKE_PROJECT_INCLUDE="$PWD/tests/airfoilinfo/overlay.cmake"
cmake --build "$WORK/afi-on" --target unsteadyaero_driver aerodyn_driver openfast --parallel
ctest --test-dir "$WORK/afi-on" --output-on-failure \
  -R '^(ua_redfreq|ad_(QuadRotor_OLAF|Kite_OLAF|VerticalAxis_OLAF|BAR_SineMotion_UA4_DBEMT3)|Fake5MW_AeroLin_(B1_UA4_DBEMT3|B3_UA6))$'
```

Use the same upstream test Python environment as the project, including Bokeh, pandas, NumPy and SciPy. Set `-DPython_EXECUTABLE=/path/to/python` when several environments are installed. For an API audit, run `python3 tests/airfoilinfo/check_api.py --help` after building the pin, L0 and fallback configurations.

## Integration handoff

The common build list and caller loops are owned by job 1. Until AFI is enabled there, the standard shared overlay retains the upstream AFI body. The AFI overlay above enables the production port now. The device implementation is in [device.hpp](../../src/modules/kokkos/src/airfoilinfo/device.hpp). A caller constructs one `DeviceAirfoil` per initialized airfoil, retains the owner while kernels use it, and captures its lightweight `lookup()` handle. Rebuild a snapshot if its source tables change. Inside the kernel, call `find(re,user)`, check `degenerate(bracket)`, then call `coefficients(bracket,angle)` and/or `ua_coefficients(bracket)`. This performs no per-query host transfer or launch. Existing scalar Fortran calls still execute on the CPU.

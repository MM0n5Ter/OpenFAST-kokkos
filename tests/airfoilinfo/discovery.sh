#!/bin/bash -l
#SBATCH --job-name=ofk-afi
#SBATCH --partition=interactive
#SBATCH --cpus-per-task=6
#SBATCH --mem=12G
#SBATCH --time=00:15:00
# Submit from the repository. Add --gres=gpu:H100:1 for the cuda argument.
set -eo pipefail
: "${AFI_BASE:?Set AFI_BASE to the directory containing baseline and kokkos-{omp,cuda}}"
repo="${AFI_REPO:-$SLURM_SUBMIT_DIR}"
source_dir="$repo/deps/openfast"
build="${AFI_BUILD:-$SLURM_SUBMIT_DIR/afi-$1-$SLURM_JOB_ID}"
module load gcc/13.1.0 cmake/4.4.3 openblas/dynamic/0.3.18
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMP_PROC_BIND=false CMAKE_POLICY_VERSION_MINIMUM=3.5
case "$1" in
  cuda)
    module load cuda12.8/toolkit/12.8.1
    export NVCC_WRAPPER_DEFAULT_COMPILER="$(command -v g++)"
    compiler="$AFI_BASE/kokkos-cuda/bin/nvcc_wrapper"
    cuda=ON
    backend=Cuda
    nvidia-smi --query-gpu=name,compute_cap,driver_version --format=csv
    ;;
  omp)
    compiler="$(command -v g++)"
    cuda=OFF
    backend=OpenMP
    ;;
  *) echo "usage: sbatch [--gres=gpu:H100:1] tests/airfoilinfo/discovery.sh omp|cuda" >&2; exit 2 ;;
esac
test "$(git -C "$source_dir" rev-parse HEAD)" = 12fa3fc671502a40f1071d323c4dbfb522e29b3f
test "$(git -C "$source_dir/reg_tests/r-test" rev-parse HEAD)" = dfb039d20845b292c2df21fdf2dcbe1b1eb499b3
for checkout in "$source_dir" "$source_dir/reg_tests/r-test"; do
    test -z "$(git -C "$checkout" status --porcelain --untracked-files=no)"
done
echo "AFI job=$SLURM_JOB_ID node=$(hostname) backend=$backend"
cmake -S "$repo/tests/airfoilinfo" -B "$build" -DCMAKE_BUILD_TYPE=Release \
    -DOPENFAST_SOURCE="$source_dir" -DOPENFAST_BUILD="$AFI_BASE/baseline" \
    -DAFI_TEST_PORT=ON -DAFI_REQUIRE_CUDA="$cuda" -DKokkos_ROOT="$AFI_BASE/kokkos-$1" \
    -DCMAKE_CXX_COMPILER="$compiler" -DCMAKE_Fortran_COMPILER="$(command -v gfortran)" \
    -DBLA_VENDOR=OpenBLAS
cmake --build "$build" --parallel "$SLURM_CPUS_PER_TASK"
ctest --test-dir "$build" --no-tests=error --output-on-failure
log="$build/Testing/Temporary/LastTest.log"
grep -E '^PASS |^AFI backend=' "$log"
test "$(grep -c "^AFI backend=$backend " "$log")" -eq 5
if [[ "$1" == omp ]]; then
    "$build/time_afi" "$source_dir/reg_tests/r-test"
    for test in single multi_re multi_user columns ua360; do
        OMP_NUM_THREADS=4 "$build/l0_afi_device" "$source_dir/reg_tests/r-test" "$test" "$repo/tests/airfoilinfo/mixed.dat"
    done
fi

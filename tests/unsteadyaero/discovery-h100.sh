#!/bin/bash -l
#SBATCH --job-name=ofk-ua-h100
#SBATCH --partition=interactive
#SBATCH --gres=gpu:H100:1
#SBATCH --cpus-per-task=8
#SBATCH --mem=20G
#SBATCH --time=00:30:00

# Submit from the repo. UA_ROOT contains a double-precision OpenFAST baseline and
# the Kokkos CUDA (Hopper90) installation. Override UA_REPO when submitting elsewhere.
set -eo pipefail
: "${UA_ROOT:?Set UA_ROOT to your UA build directory}"
repo="${UA_REPO:-$SLURM_SUBMIT_DIR}"
baseline="${UA_BASELINE:-$UA_ROOT/baseline}"
kokkos="${UA_KOKKOS:-$UA_ROOT/kokkos-cuda}"
# Content-derived build directories also handle snapshots copied with preserved old mtimes.
source_id=$(cd "$repo" && {
    find src/modules/kokkos -type f \( -name '*.cpp' -o -name '*.hpp' -o -name '*.cmake' -o -name CMakeLists.txt \)
    find tests/unsteadyaero -maxdepth 1 -type f \( -name '*.f90' -o -name '*.cpp' -o -name CMakeLists.txt \)
    echo src/modules/aerodyn/src/UnsteadyAero.f90
    echo src/cmake/ofk_options.cmake
    echo examples/fortran-kokkos/rename_modules.py
} | LC_ALL=C sort | xargs sha256sum | sha256sum | cut -c1-16)
candidate="${UA_CUDA_BUILD:-$UA_ROOT/cuda-ua-$source_id}"
module load gcc/13.1.0 cmake/4.4.3 cuda12.8/toolkit/12.8.1 openblas/dynamic/0.3.18
export NVCC_WRAPPER_DEFAULT_COMPILER="$(command -v g++)"
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OFK_MODE=strict CMAKE_POLICY_VERSION_MINIMUM=3.5
source_dir="$repo/deps/openfast"
test "$(git -C "$source_dir" rev-parse HEAD)" = 12fa3fc671502a40f1071d323c4dbfb522e29b3f
test "$(git -C "$source_dir/reg_tests/r-test" rev-parse HEAD)" = dfb039d20845b292c2df21fdf2dcbe1b1eb499b3
for checkout in "$source_dir" "$source_dir/reg_tests/r-test"; do
    test -z "$(git -C "$checkout" status --porcelain --untracked-files=no)"
done
test -x "$baseline/modules/aerodyn/unsteadyaero_driver"
nvidia-smi --query-gpu=name,compute_cap,driver_version --format=csv
cmake -S "$repo/tests/unsteadyaero" -B "$candidate" -DCMAKE_BUILD_TYPE=Release \
    -DOPENFAST_SOURCE="$source_dir" -DOPENFAST_BUILD="$baseline" \
    -DUA_TEST_KOKKOS=ON -DUA_REQUIRE_CUDA=ON -DKokkos_ROOT="$kokkos" \
    -DCMAKE_CXX_COMPILER="$kokkos/bin/nvcc_wrapper" -DCMAKE_Fortran_COMPILER="$(command -v gfortran)" \
    -DBLA_VENDOR=OpenBLAS
build_options=()
if [[ -e "$candidate/Makefile" || -e "$candidate/build.ninja" ]]; then
    if [[ ! -e "$candidate/.ua-source-id" || "$(cat "$candidate/.ua-source-id")" != "$source_id" ]]; then
        build_options+=(--clean-first)
    fi
fi
cmake --build "$candidate" "${build_options[@]}" --parallel "$SLURM_CPUS_PER_TASK"
echo "$source_id" > "$candidate/.ua-source-id"
ctest --test-dir "$candidate" --no-tests=error --output-on-failure
grep -E '^PASS .*backend=Cuda' "$candidate/Testing/Temporary/LastTest.log"
"$candidate/l0_ua_attached_batch" --timings

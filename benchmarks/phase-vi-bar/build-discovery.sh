#!/bin/bash -l
#SBATCH --partition=interactive
#SBATCH --cpus-per-task=8
#SBATCH --mem=25G
#SBATCH --time=01:00:00
#SBATCH --job-name=b3-build
set -eo pipefail
module load gcc/13.1.0 cmake/4.4.3 openblas/dynamic/0.3.18
repo=${B3_SOURCE:-"$PWD/source"}
pin=${B3_PIN:-"$repo/deps/openfast"}
build=$PWD/build-$1
test "$(git -C "$pin" rev-parse HEAD)" = 12fa3fc671502a40f1071d323c4dbfb522e29b3f
test "$(git -C "$pin/reg_tests/r-test" rev-parse HEAD)" = dfb039d20845b292c2df21fdf2dcbe1b1eb499b3
git -C "$repo" rev-parse HEAD
export CMAKE_POLICY_VERSION_MINIMUM=3.5 OPENBLAS_NUM_THREADS=1
flags=(-DCMAKE_BUILD_TYPE=Release -DDOUBLE_PRECISION=ON -DBLA_VENDOR=OpenBLAS -DBUILD_TESTING=ON
       -DBUILD_UNIT_TESTING=OFF -DCMAKE_Fortran_COMPILER=gfortran -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc)
case "$1" in
    pin) flags+=(-DOPENMP=ON) ;;
    omp|cuda)
        flags+=(-DCMAKE_PROJECT_INCLUDE="$repo/src/cmake/ofk_overlay.cmake" -DOPENFAST_KOKKOS=ON
                -DKokkos_ROOT="${B3_KOKKOS:?Set B3_KOKKOS to parent of kokkos-omp and kokkos-cuda}/kokkos-$1")
        if [[ $1 == cuda ]]; then
            module load cuda12.8/toolkit/12.8.1
            export NVCC_WRAPPER_DEFAULT_COMPILER="$(command -v g++)"
            flags+=(-DOPENMP=OFF)
        else
            flags+=(-DOPENMP=ON)
        fi ;;
    *) exit 2 ;;
esac
set -x
cmake -S "$pin" -B "$build" "${flags[@]}"
cmake --build "$build" --target aerodyn_driver openfast --parallel "${SLURM_CPUS_PER_TASK:-8}"

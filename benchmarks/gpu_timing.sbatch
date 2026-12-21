#!/bin/bash
#SBATCH -p h100
#SBATCH --gres=gpu:1
#SBATCH -c 8
#SBATCH --mem=16G
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/bench-gpu/%x.%j.log
# One benchmark per job (argument b1, b2 or b3), small requests and a tight -t so the scheduler can
# backfill it between large jobs. Submit:
#   sbatch -J ofk-bench-b3 -t 0:45:00 benchmarks/gpu_timing.sbatch b3
#   sbatch -J ofk-bench-b1 -t 0:30:00 benchmarks/gpu_timing.sbatch b1
#   sbatch -J ofk-bench-b2 -t 0:20:00 benchmarks/gpu_timing.sbatch b2
# The step is timed (wall, exit code, peak RSS).
# Trees: PIN (pin), OMP (port, OpenMP), CUDA (port, cuda-h100). Override by environment.
set -u
T=/weka/scratch/jhu/zli426/zzhan381/Transformation
REPO=$T/OpenFAST-kokkos
PIN=${PIN:-$T/opt/build/main1-pin}
OMP=${OMP:-$T/opt/build/main3-omp}
CUDA=${CUDA:-$T/opt/build/main2-cuda-h100}
REPEATS=${REPEATS:-5}
B=${1:?b1, b2 or b3}
W=$T/opt/build/bench-gpu/$B-${SLURM_JOB_ID:-local}
PY=$T/opt/venv-rtest/bin/python
source /etc/profile.d/zz-dsai_lmod.sh >/dev/null 2>&1
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=$T/opt/openblas-0.3.28-portable/lib:${LD_LIBRARY_PATH:-}
mkdir -p $W/builds
ln -sfn $PIN $W/builds/build-pin; ln -sfn $OMP $W/builds/build-omp; ln -sfn $CUDA $W/builds/build-cuda
CPU=$(grep -m1 'model name' /proc/cpuinfo | sed 's/.*: //')
echo "node $(hostname) cpu '$CPU' cores $(nproc) mem $(free -g | awk '/Mem:/{print $2}')G gpu $(nvidia-smi --query-gpu=name --format=csv,noheader | head -1)"
echo "trees pin=$PIN omp=$OMP cuda=$CUDA repeats=$REPEATS"
cd $REPO/benchmarks
step() {  # step <name> <command...>: wall time, exit code and peak RSS of the step
  local name=$1; shift; local t0=$(date +%s)
  /usr/bin/time -f "$name maxrss_kb=%M" "$@" > $W/$name.out 2> $W/$name.err
  local rc=$?
  echo "STEP $name rc=$rc wall_s=$(( $(date +%s) - t0 )) $(grep -h maxrss_kb $W/$name.err | tail -1)"
}
# Benchmark 3: BAR + Phase VI; pin and OpenMP port at 1 and 8 threads, CUDA port strict and fast.
[ $B = b3 ] && step b3 $PY phase-vi-bar/run.py $W/b3 --builds $W/builds --device both
# Benchmark 1: elliptical wing, pin vs CUDA port (strict and fast), REPEATS trials.
[ $B = b1 ] && step b1 $PY elliptical-wing/run.py --pin $PIN --port $CUDA --repeats $REPEATS --out $W/b1
# Benchmark 2: cylinder, pin vs CUDA port (tower kernels on the device).
[ $B = b2 ] && mkdir -p $W/b2 && tar -xJf cylinder/input/decks.tar.xz -C $W/b2 &&
  step b2 $PY cylinder/run.py $W/b2/input $W/b2/runs $PIN $CUDA --cpu "$CPU" --tower-backend Cuda --gpu "NVIDIA H100"
echo "DONE $(date)"

#!/bin/bash
# P1/P4 of unit tower-influence on med (Sapphire Rapids, 8 cores): TwrInflArray / TwrInfl, the pin (OPENMP=OFF
# oracle and the -fopenmp copy) vs the kernel (host serial, host parallel_for, fast with the default threshold,
# and the device code path of a host build = staging cost), threads 1 and 8, nT 12 and 50, n 16 .. 1e6.
#   cp <tree>/l0_twr <bin>; sbatch -J ofk-tower-influence-timing timing.sbatch <bin>
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 01:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u8-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
hostname; lscpu | grep "Model name"; date
export OMP_PROC_BIND=spread OMP_PLACES=threads OFK_L0_PERF=1 OFK_PERF_DEVICE=1
for t in 1 8; do
  OMP_NUM_THREADS=$t $1 2>&1 | grep -E '^perf'
done
echo "=== L0 on the timing node (8 threads)"
OMP_NUM_THREADS=8 OFK_L0_PERF=0 OFK_L0_SEED=11 $1 2>&1 | grep -E '^l0_twr'
date

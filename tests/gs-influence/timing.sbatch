#!/bin/bash
# Timing of unit gs-influence on med (Sapphire Rapids, 8 cores): GSInfl and ADGS_CalcOutput, the pin (oracle, as
# OPENFAST builds it: the routines have no OpenMP) vs the port (strict serial, strict parallel_for, default
# dispatch = serial), at the r-test sizes (5MW, AWT) and larger, threads 1 and 8; then L0 on the node.
#   cp <tree>/l0_gs <bin>; sbatch -J ofk-gs-influence-timing timing.sbatch <bin>
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 00:40:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u9-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
hostname; lscpu | grep "Model name"; date
export OMP_PROC_BIND=spread OMP_PLACES=threads OFK_L0_PERF=1
for t in 1 8; do
  echo "=== OMP_NUM_THREADS=$t"
  OMP_NUM_THREADS=$t $1 2>&1 | grep -E '^perf'
done
echo "=== L0 on the timing node (8 threads, seed 11)"
OMP_NUM_THREADS=8 OFK_L0_PERF=0 OFK_L0_SEED=11 $1 2>&1 | grep -E '^l0_gs|^case'
date

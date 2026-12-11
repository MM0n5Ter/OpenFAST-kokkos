#!/bin/bash
# P1/P4 of unit bemt-inputs on med (Sapphire Rapids): the pin routines vs the shim + kernel, us per call, best of 5,
# one rotor of 3 blades x nN nodes (nN 19 .. 300), 1 thread (the kernels are serial by design); then L0 on the node.
#   cp <tree>/l0_bi <bin>; sbatch -J ofk-bemt-inputs-timing timing.sbatch <bin>
#SBATCH -p med
#SBATCH -c 4
#SBATCH -t 00:30:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u10-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
hostname; lscpu | grep "Model name"; date
export OMP_PROC_BIND=false OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
OFK_L0_PERF=1 $1 2>&1 | grep -v '^\['
echo "=== L0 on the timing node (fast-fma gated bitwise)"
OFK_L0_SEED=11 OFK_L0_CASES=500 OFK_L0_FMA_BITWISE=1 $1 2>&1 | grep -E '^variant|^l0_bi'
date

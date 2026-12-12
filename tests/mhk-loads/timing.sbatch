#!/bin/bash
# Timing of unit mhk-loads on med (Sapphire Rapids): RotCalcBuoyantLoads and RotCalcAddedMassInertiaLoads, the pin
# (oracle, as OpenFAST builds it) vs the port (shim + kernels, strict and fast, serial host path), at the r-test sizes
# (MHK_RM1_Fixed, MHK_RM1_Floating) and one larger rotor; the ModMesh Transfer calls alone; then L0 on the node.
#   cp <tree>/l0_mhk <bin>; sbatch -J ofk-mhk-loads-timing timing.sbatch <bin>
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 00:30:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u11-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
hostname; lscpu | grep "Model name"; grep Cpus_allowed_list /proc/self/status; date
export OMP_PROC_BIND=false
for r in 1 2; do echo "=== run $r"; OMP_NUM_THREADS=1 OFK_L0_PERF=1 $1 2>&1 | grep -E '^perf'; done
echo "=== L0 on the timing node (8 threads, seed 11)"
OMP_NUM_THREADS=8 OFK_L0_SEED=11 $1 2>&1 | grep -E '^l0_mhk|^case'
date

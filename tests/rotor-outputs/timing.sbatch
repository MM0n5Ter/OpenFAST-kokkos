#!/bin/bash
# Timing of unit rotor-outputs on med (Sapphire Rapids): the five routines, the pin (oracle, pin flags) vs the port
# (shim + kernels, strict and fast, serial host path), at the r-test sizes (5MW, AWT27, RM1) and one larger rotor;
# then L0 on the node (DP; seed 11).
#   cp <tree>/l0_ro <bin>; sbatch -J ofk-rotor-outputs-timing timing.sbatch <bin>
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 00:40:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u12-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
hostname; lscpu | grep "Model name"; grep Cpus_allowed_list /proc/self/status; date
export OMP_PROC_BIND=false
for r in 1 2; do echo "=== run $r"; OMP_NUM_THREADS=1 OFK_L0_PERF=1 $1 2>&1 | grep -E '^perf'; done
echo "=== L0 on the timing node (8 threads, seed 11)"
OMP_NUM_THREADS=8 OFK_L0_SEED=11 $1 2>&1 | grep -E '^l0_ro|^case'
date

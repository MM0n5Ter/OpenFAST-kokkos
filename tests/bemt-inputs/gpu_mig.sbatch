#!/bin/bash
# Unit bemt-inputs on an interactive_gpu node (A100 MIG; AMD EPYC host): the CUDA build's L0 (host kernels: decision
# #16, nothing runs on the GPU) with the PORTABLE OpenBLAS (Haswell kernel; the cluster's zen4 build dies there).
# Measures whether fast-fma still equals dgemm_ bit for bit on this CPU/BLAS (strict must, any CPU).
#   cp <u10-bi-cuda-a100>/l0_bi <bin>; sbatch -J ofk-bemt-inputs-cuda gpu_mig.sbatch <bin>
#SBATCH -p interactive_gpu
#SBATCH --gres=gpu:1
#SBATCH -c 4
#SBATCH -t 00:30:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u10-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
export OMP_PROC_BIND=false OMP_NUM_THREADS=4
hostname; nvidia-smi -L; lscpu | grep "Model name"; ldd $1 | grep -i blas; date
for seed in 1 7; do
  OFK_L0_SEED=$seed OFK_L0_CASES=500 $1 > /tmp/l0bi.$SLURM_JOB_ID.$seed.log 2>&1; echo "L0 seed $seed rc=$?"
  grep -E '^variant|^l0_bi|^FAIL' /tmp/l0bi.$SLURM_JOB_ID.$seed.log | head -12
done
date

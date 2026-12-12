#!/bin/bash
# Unit rotor-outputs on the CUDA build (A100 MIG slice, interactive_gpu; not a timing partition):
#  1. L0 with the node kernels on the GPU (variants strict-device, fast-device): <= OFK_L0_RTOL = 1e-12 relative to
#     each array's max |value|; the host variants stay bitwise vs the pin (on this node's CPU); seeds 1 and 7;
#  2. determinism of the device path: two runs, dumps compared (md5).
#   cp <u12-ro-cuda-a100>/l0_ro <bin>; sbatch -J ofk-rotor-outputs-cuda gpu_mig.sbatch <bin> [<SP omp l0_ro bin>]
#SBATCH -p interactive_gpu
#SBATCH --gres=gpu:1
#SBATCH -c 4
#SBATCH -t 00:45:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u12-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
# the module's OpenBLAS is built for the Intel login nodes (Illegal instruction on the EPYC host: job 2722395)
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
OUT=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u12-jobs/cuda-$SLURM_JOB_ID; mkdir -p $OUT
export OMP_PROC_BIND=false OMP_NUM_THREADS=2
hostname; nvidia-smi -L; lscpu | grep "Model name"; date
for seed in 1 7; do
  OFK_L0_SEED=$seed OFK_L0_RTOL=1e-12 $1 > $OUT/l0.s$seed.log 2>&1; echo "L0 seed $seed rc=$?"
  grep -E '^l0_ro|^case' $OUT/l0.s$seed.log | head -20
  OFK_L0_SKIP=l0_ro_nonfinite OFK_L0_SEED=$seed OFK_L0_RTOL=1e-12 $1 > $OUT/l0.s$seed.finite.log 2>&1; echo "L0 seed $seed without l0_ro_nonfinite rc=$?"
  grep -E '^l0_ro|^case' $OUT/l0.s$seed.finite.log | head -20
done
OFK_L0_ONLY=l0_ro_nonfinite OFK_L0_INFO=1 OFK_L0_RTOL=1e-12 $1 2>&1 | grep -E '^    |^case|^l0_ro: cases' | head -20
for r in a b; do
  OFK_L0_SEED=5 OFK_L0_CASES=150 OFK_L0_RTOL=1e-12 OFK_L0_DUMP=$OUT/dump.$r.bin $1 > $OUT/l0.dump.$r.log 2>&1
  echo "dump $r: rc=$? md5 $(md5sum < $OUT/dump.$r.bin | cut -c1-32)"
done
if [ $# -ge 2 ]; then   # the single-precision OpenMP tree on this node's CPU (host variants only, bitwise)
  for seed in 1 7; do
    OFK_L0_SEED=$seed $2 > $OUT/l0.sp.s$seed.log 2>&1; echo "L0 SP seed $seed rc=$?"
    grep -E '^l0_ro|^case' $OUT/l0.sp.s$seed.log | head -20
  done
fi
date

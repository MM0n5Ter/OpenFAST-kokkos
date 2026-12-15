#!/bin/bash
# Unit gs-influence on the CUDA build (A100 MIG slice, interactive_gpu; not a timing partition):
#  1. L0 with the device path on the GPU (variants strict-device, fast-device): <= OFK_L0_RTOL = 1e-12 relative to
#     each array's max |value|; the host variants stay bitwise vs the pin; seeds 1 and 7;
#  2. determinism of the device path: two runs, dumps compared (md5).
#   cp <u9-gs-cuda-a100>/l0_gs <bin>; sbatch -J ofk-gs-influence-cuda gpu_mig.sbatch <bin>
#SBATCH -p interactive_gpu
#SBATCH --gres=gpu:1
#SBATCH -c 4
#SBATCH -t 00:45:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u9-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
OUT=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u9-jobs/cuda-$SLURM_JOB_ID; mkdir -p $OUT
export OMP_PROC_BIND=false OMP_NUM_THREADS=2
hostname; nvidia-smi -L; lscpu | grep "Model name"; date
for seed in 1 7; do
  OFK_L0_SEED=$seed OFK_L0_RTOL=1e-12 $1 > $OUT/l0.s$seed.log 2>&1; echo "L0 seed $seed rc=$?"
  grep -E '^l0_gs|^case' $OUT/l0.s$seed.log | head -20
done
for r in a b; do
  OFK_L0_SEED=5 OFK_L0_CASES=150 OFK_L0_RTOL=1e-12 OFK_L0_DUMP=$OUT/dump.$r.bin $1 > $OUT/l0.dump.$r.log 2>&1
  echo "dump $r: rc=$? md5 $(md5sum < $OUT/dump.$r.bin | cut -c1-32)"
done
date

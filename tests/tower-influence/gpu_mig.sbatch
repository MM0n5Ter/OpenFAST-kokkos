#!/bin/bash
# Unit tower-influence on the CUDA build (A100 MIG slice, interactive_gpu; not a timing partition):
#  1. L0 with the device path on the GPU (variants strict-device, fast-device): <= OFK_L0_RTOL = 1e-12 relative to
#     each array's max |value|; the host variants stay bitwise vs the pin; seeds 1 and 7;
#  2. determinism of the device path: two runs, dumps compared (md5);
#  3. indicative device timings (MIG slice), nT 12 and 50, n 1e3 .. 1e6.
#   cp <u8-twr-cuda-a100>/l0_twr <bin>; [PERF=0] sbatch -J ofk-tower-influence-cuda gpu_mig.sbatch <bin>
#SBATCH -p interactive_gpu
#SBATCH --gres=gpu:1
#SBATCH -c 4
#SBATCH -t 01:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u8-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
OUT=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u8-jobs/cuda-$SLURM_JOB_ID; mkdir -p $OUT
export OMP_PROC_BIND=false OMP_NUM_THREADS=4
hostname; nvidia-smi -L; lscpu | grep "Model name"; date
for seed in 1 7; do
  OFK_L0_SEED=$seed OFK_L0_RTOL=1e-12 $1 > $OUT/l0.s$seed.log 2>&1; echo "L0 seed $seed rc=$?"
  grep -E '^l0_twr|^case' $OUT/l0.s$seed.log | head -20
done
for r in a b; do
  OFK_L0_SEED=5 OFK_L0_CASES=150 OFK_L0_RTOL=1e-12 OFK_L0_DUMP=$OUT/dump.$r.bin $1 > $OUT/l0.dump.$r.log 2>&1
  echo "dump $r: rc=$? md5 $(md5sum < $OUT/dump.$r.bin | cut -c1-32)"
done
[ "${PERF:-1}" = 1 ] && OFK_L0_PERF=1 OFK_PERF_DEVICE=1 OFK_PERF_SIZES="300 1000 3000 10000 30000 100000 300000 1000000" $1 2>&1 | grep -E '^perf'
date

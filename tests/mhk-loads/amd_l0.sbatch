#!/bin/bash
# Unit 5 S6 + S5 shim phase: both units' L0 on the AMD EPYC host of the A100 MIG slice (one interactive_gpu job: the QOS
# allows one job per user), after the switch to the shared 3-mode probe (common/ofk_matmul_t_fma.inc):
#   S6: tests/mhk-loads/gpu_mig.sbatch (CUDA build: host variants bitwise vs the pin on this CPU, device <= 1e-12, md5)
#       + the SP OpenMP tree's l0_mhk, seeds 1 and 7 (host variants bitwise);
#   S5: tests/rotor-outputs/gpu_mig.sbatch with the CUDA build and the SP OpenMP tree's l0_ro.
#   sbatch -J ofk-mhk-loads-amdl0 tests/mhk-loads/amd_l0.sbatch <mhk cuda bin> <mhk sp bin> <ro cuda bin> <ro sp bin>
#SBATCH -p interactive_gpu
#SBATCH --gres=gpu:1
#SBATCH -c 4
#SBATCH -t 01:30:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u11-jobs/%x.%j.log
set -u
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
export OMP_PROC_BIND=false OMP_NUM_THREADS=2
OUT=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u11-jobs/amd-$SLURM_JOB_ID; mkdir -p $OUT
echo "=== S6 mhk-loads (CUDA build)"; bash $R/tests/mhk-loads/gpu_mig.sbatch $1
echo "=== S6 mhk-loads SP (OpenMP tree, host variants)"
for seed in 1 7; do
  OFK_L0_SEED=$seed $2 > $OUT/l0_mhk.sp.s$seed.log 2>&1; echo "L0 SP seed $seed rc=$?"
  grep -E '^l0_mhk|^case' $OUT/l0_mhk.sp.s$seed.log | head -20
done
echo "=== S5 rotor-outputs (CUDA build + SP OpenMP tree)"; bash $R/tests/rotor-outputs/gpu_mig.sbatch $3 $4
date

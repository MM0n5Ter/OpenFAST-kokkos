#!/bin/bash
# Unit 5 S5 + S6, shim phase: the probe-mode L0 mutations on the AMD EPYC host of the A100 slice (libgfortran mode 2),
# where Intel cannot see them: S5 21 (MODULO zero sign), 28 (always fused), 53 (mode 2 as plain), 54 (mode 2 lanes
# without +0), 55 (probe 2 never reported); S6 5 (always fused), 48 (probe forced 1), 49 (mode 2 as plain),
# 50 (mode 2 never reported), 51 (libFma 2 rejected). DP trees only (u12-ro-mut, u11-mhk-mut: unsafe, mutants).
#   sbatch -J ofk-rotor-outputs-amdmut tests/rotor-outputs/amd_mut.sbatch
#SBATCH -p interactive_gpu
#SBATCH --gres=gpu:1
#SBATCH -c 4
#SBATCH -t 02:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u12-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
hostname; lscpu | grep "Model name"; date
python3 $B/u12-ro-mut-root/tests/rotor-outputs/mutate.py $B/u12-ro-mut-root $B/u12-ro-mut -- 21 28 53 54 55
python3 $B/u11-mhk-mut-root/tests/mhk-loads/mutate.py $B/u11-mhk-mut-root $B/u11-mhk-mut -- 5 48 49 50 51
date

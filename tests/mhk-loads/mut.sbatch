#!/bin/bash
# Unit 5 S6 mhk-loads: L0 mutation checks (mutate.py) on med; builds -j 4 in the job.
#   sbatch -J ofk-mhk-loads-mut tests/mhk-loads/mut.sbatch [-- indices]
# Copy root opt/build/u11-mhk-mut-root (src/cmake, src/modules/kokkos, tests/mhk-loads), build trees
# opt/build/u11-mhk-mut (DP), u11-mhk-mut-sp (SP): unsafe (mutants).
#SBATCH -p med
#SBATCH -c 4
#SBATCH -t 04:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u11-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
hostname; date
python3 $B/u11-mhk-mut-root/tests/mhk-loads/mutate.py $B/u11-mhk-mut-root $B/u11-mhk-mut $B/u11-mhk-mut-sp "$@"
date

#!/bin/bash
# Unit 5 S5 rotor-outputs: L0 mutation checks (mutate.py) on med; builds -j 4 in the job.
#   sbatch -J ofk-rotor-outputs-mut tests/rotor-outputs/mut.sbatch [-- indices]
# Copy root opt/build/u12-ro-mut-root (src/cmake, src/modules/kokkos, tests/rotor-outputs), build trees
# opt/build/u12-ro-mut (DP), u12-ro-mut-sp (SP): unsafe (mutants).
#SBATCH -p med
#SBATCH -c 4
#SBATCH -t 04:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u12-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
hostname; date
python3 $B/u12-ro-mut-root/tests/rotor-outputs/mutate.py $B/u12-ro-mut-root $B/u12-ro-mut $B/u12-ro-mut-sp "$@"
date

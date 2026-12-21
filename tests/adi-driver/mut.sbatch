#!/bin/bash
# Unit adi-driver: mutation check (mutate.py) on med, on a copy of the worktree (opt/build/u18-mut-root), tree u18-mut.
#   sbatch -J ofk-adi-driver-mut tests/adi-driver/mut.sbatch
#SBATCH -p med
#SBATCH -c 16
#SBATCH -t 06:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u18-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/wt/adi-driver
hostname; date
OFK_JOBS=16 python3 $R/tests/adi-driver/mutate.py $B/u18-mut-root $B/u18-mut $B/u18-mut-work
echo "mut rc=$?"; date

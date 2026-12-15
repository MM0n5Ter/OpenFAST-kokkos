#!/bin/bash
# Unit 5 S3 gs-influence: L0 mutation checks (mutate.py) on med; builds -j 4 in the job.
#   sbatch -J ofk-gs-influence-mut tests/gs-influence/mut.sbatch [-- indices]
# Copy root opt/build/u9-gs-mut-root, build trees opt/build/u9-gs-mut (DP), u9-gs-mut-sp (SP): unsafe (mutants).
#SBATCH -p med
#SBATCH -c 4
#SBATCH -t 03:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u9-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
hostname; date
python3 $R/tests/gs-influence/mutate.py $B/u9-gs-mut-root $B/u9-gs-mut $B/u9-gs-mut-sp "$@"
date

#!/bin/bash
# Unit 5 S2 tower-influence: system-level shim mutations (mutate_sys.py) on med, 8 cores (builds -j 8 in the job).
#   sbatch -J ofk-tower-influence-mut tests/tower-influence/mut.sbatch [indices]
# Copy root opt/build/u8-mutsys-root, build tree opt/build/u8-mutsys (both unsafe: mutants), work opt/build/u8-mut-<job>.
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 04:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u8-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1 OFK_JOBS=8
hostname; date
cp $R/tests/tower-influence/mutate_sys.py $B/u8-jobs/mutate_sys.$SLURM_JOB_ID.py
python3 $R/tests/tower-influence/mutate_sys.py $B/u8-mutsys-root $B/u8-mutsys $B/u8-mut-$SLURM_JOB_ID "$@"
date

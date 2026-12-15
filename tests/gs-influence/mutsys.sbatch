#!/bin/bash
# Unit 5 S3 gs-influence: system-level shim mutations (mutate_sys.py) on med, 8 cores (builds -j 8 in the job).
#   sbatch -J ofk-gs-influence-mutsys tests/gs-influence/mutsys.sbatch [indices]
# Copy root opt/build/u9-gs-mutsys-root, build tree opt/build/u9-gs-mutsys (both unsafe: mutants), work opt/build/u9-mutsys-<job>.
# The quad case needs the DISCON controllers of ov9-omp (OFK_BASELINE).
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 05:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u9-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1 OFK_JOBS=8
export OFK_BASELINE=$B/ov9-omp/reg_tests/glue-codes/openfast/5MW_Baseline
hostname; date
cp $R/tests/gs-influence/mutate_sys.py $B/u9-jobs/mutate_sys.$SLURM_JOB_ID.py  # record of what ran (do not edit the repo copy while queued)
python3 $R/tests/gs-influence/mutate_sys.py $B/u9-gs-mutsys-root $B/u9-gs-mutsys $B/u9-mutsys-$SLURM_JOB_ID "$@"
date

#!/bin/bash
# Unit 5 S4 bemt-inputs: system-level shim mutations (mutate_sys.py) on med, 8 cores (builds -j 8 in the job).
#   sbatch -J ofk-bemt-inputs-mutsys tests/bemt-inputs/mutsys.sbatch [indices]
# Copy root opt/build/u10-bi-mutsys-root, build tree opt/build/u10-bi-mutsys (both unsafe: mutants), work opt/build/u10-mutsys-<job>.
# Glue cases need the DISCON controllers of ov12-omp (ov10-omp in the shim phase) (OFK_BASELINE).
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 05:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u10-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1 OFK_JOBS=8
export OFK_BASELINE=$B/ov12-omp/reg_tests/glue-codes/openfast/5MW_Baseline
hostname; date
cp $R/tests/bemt-inputs/mutate_sys.py $B/u10-jobs/mutate_sys.$SLURM_JOB_ID.py  # record of what ran (do not edit the repo copy while queued)
python3 $R/tests/bemt-inputs/mutate_sys.py $B/u10-bi-mutsys-root $B/u10-bi-mutsys $B/u10-mutsys-$SLURM_JOB_ID "$@"
date

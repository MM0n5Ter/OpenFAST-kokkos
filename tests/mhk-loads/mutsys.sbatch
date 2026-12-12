#!/bin/bash
# Unit 5 S6 mhk-loads + S5 rotor-outputs: system-level shim mutations (mutate_sys.py) on med, 8 cores (builds -j 8 in the job).
#   sbatch -J ofk-mhk-loads-mutsys tests/mhk-loads/mutsys.sbatch [indices]
# Copy root opt/build/u11-mutsys-root, build tree opt/build/u11-mutsys (both unsafe: mutants), work opt/build/u11-mutsys-<job>.
# Glue cases need the DISCON controllers of ov10-omp (OFK_BASELINE).
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 08:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u11-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1 OFK_JOBS=8
export OFK_BASELINE=$B/ov10-omp/reg_tests/glue-codes/openfast/5MW_Baseline
hostname; date
cp $R/tests/mhk-loads/mutate_sys.py $B/u11-jobs/mutate_sys.$SLURM_JOB_ID.py  # record of what ran (do not edit the repo copy while queued)
python3 $R/tests/mhk-loads/mutate_sys.py $B/u11-mutsys-root $B/u11-mutsys $B/u11-mutsys-$SLURM_JOB_ID "$@"
date

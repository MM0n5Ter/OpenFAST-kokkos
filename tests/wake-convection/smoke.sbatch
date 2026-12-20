#!/bin/bash
# Unit wake-convection: smoke system check (smoke_bar.sh) on med: pin u15-pin vs overlay u15-omp, ad_BAR_OLAF and
# three modified decks (rk4, frozen, fwstart), strict and fast, full-precision text from line 8.
#   sbatch -J ofk-wake-convection-smoke tests/wake-convection/smoke.sbatch
#SBATCH -p med
#SBATCH -c 4
#SBATCH -t 01:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u15-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
hostname; date
bash $R/tests/wake-convection/smoke_bar.sh $B/u15-pin/modules/aerodyn/aerodyn_driver $B/u15-omp/modules/aerodyn/aerodyn_driver $B/u15-smoke-$SLURM_JOB_ID
echo "smoke rc=$?"; date

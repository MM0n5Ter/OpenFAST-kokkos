#!/bin/bash
# Unit adi-driver: configure and build OpenFAST trees from this worktree on med.
#   sbatch -J ofk-adi-driver-build tests/adi-driver/build.sbatch "<config>:<tree> ..." [targets]
#   e.g. "omp:u18-omp off:u18-off"; trees go to opt/build/<tree>; targets (space separated) default: all
#SBATCH -p med
#SBATCH -c 16
#SBATCH -t 02:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u18-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/wt/adi-driver
hostname; date
rc=0
for ct in $1; do
  cfg=${ct%%:*}; tree=${ct#*:}; shift_extra=()
  case $tree in *-sp) shift_extra=(-DDOUBLE_PRECISION=OFF);; esac
  OFK_JOBS=16 OFK_TARGETS="${2:-}" bash $R/tools/openfast-build.sh $cfg $B/$tree "${shift_extra[@]}" || rc=1
done
echo "build rc=$rc"; date

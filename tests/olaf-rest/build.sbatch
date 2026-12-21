#!/bin/bash
# Unit olaf-rest: build one OpenFAST tree with the overlay of this worktree on med.
#   sbatch -J ofk-olaf-rest-build-<cfg> tests/olaf-rest/build.sbatch <config> <builddir> [cmake -D ...]
# OFK_TARGETS (default "aerodyn_driver openfast") is passed to tools/openfast-build.sh.
#SBATCH -p med
#SBATCH -c 16
#SBATCH -t 02:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u17-jobs/%x.%j.log
set -u
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/wt/olaf-rest
hostname; date
export OFK_JOBS=16 OFK_TARGETS=${OFK_TARGETS:-"aerodyn_driver openfast"}
bash $R/tools/openfast-build.sh "$@"
echo "build rc=$?"; date

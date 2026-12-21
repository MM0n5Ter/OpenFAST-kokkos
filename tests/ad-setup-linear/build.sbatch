#!/bin/bash
#SBATCH -p med -c 16 -t 03:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u16-%x.%j.log
# Build one OpenFAST tree of unit ad-setup-linear: sbatch -J ofk-ad-setup-linear-build-<cfg> build.sbatch <cfg> <builddir>
WT=/weka/scratch/jhu/zli426/zzhan381/Transformation/wt/ad-setup-linear
OFK_JOBS=16 bash -lc "$WT/tools/openfast-build.sh $1 $2"
echo "exit $?"

#!/bin/bash
# Unit wake-convection: L0 mutation check (mutate.py) on med. Copies src/, tests/wake-convection and
# examples/fortran-kokkos/rename_modules.py with shutil.copy (fresh mtimes) into opt/build/u15-mut-root, configures
# opt/build/u15-mut (DP) and u15-mut-sp (SP) from the copy, then mutates the copy only. Trees: unsafe (mutants).
#   sbatch -J ofk-wake-convection-mut tests/wake-convection/mut.sbatch [-- indices]
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 04:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u15-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
O=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt
B=$O/build; C=$B/u15-mut-root
hostname; date
rm -rf $C; mkdir -p $C
python3 - "$R" "$C" <<'PY'
import os, shutil, sys
r, c = sys.argv[1:]
def cp(rel):
    for d, _, fs in os.walk(os.path.join(r, rel)):
        o = os.path.join(c, os.path.relpath(d, r)); os.makedirs(o, exist_ok=True)
        for f in fs: shutil.copy(os.path.join(d, f), os.path.join(o, f))
cp('src'); cp('tests/wake-convection')
os.makedirs(os.path.join(c, 'examples/fortran-kokkos'), exist_ok=True)
shutil.copy(os.path.join(r, 'examples/fortran-kokkos/rename_modules.py'), os.path.join(c, 'examples/fortran-kokkos/'))
PY
for t in dp sp; do
  sp=OFF; [ $t = sp ] && sp=ON
  bd=$B/u15-mut; [ $t = sp ] && bd=$B/u15-mut-sp
  rm -rf $bd
  cmake -S $C/tests/wake-convection -B $bd -DKokkos_ROOT=$O/kokkos-5.3.0-omp -DBLA_VENDOR=OpenBLAS -DOFK_WC_SP=$sp \
        -DOFK_ROOT=$C -DOPENFAST_SOURCE=$R/deps/openfast -DOFK_OPT=$O > $bd.cfg.log 2>&1 || { echo "configure $t failed"; exit 1; }
  cmake --build $bd -j 8 > $bd.build.log 2>&1 || { echo "build $t failed"; exit 1; }
  OFK_L0_CASES=150 bash $C/tests/wake-convection/run_l0.sh $bd/l0_wc $bd/baseline.log
done
python3 $C/tests/wake-convection/mutate.py $C $B/u15-mut $B/u15-mut-sp "$@"
date

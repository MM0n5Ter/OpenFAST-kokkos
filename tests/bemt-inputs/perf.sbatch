#!/bin/bash
# Unit 5 S4 bemt-inputs, P2/P4 (adapted from tests/gs-influence/perf.sbatch): interleaved repetitions of
# OFK_BI=fortran ("pin") vs the default ("new"), same binary, on AWT_YFix_WSt (openfast, the SectAvg r-test: Uniform field,
# TwrShadow), ad_AWT_SectAvg (ad_AWT_GSShadow + SectAvg 7 points [-45, 30] deg, TwrPotent 1 + TwrShadow 2, as sys_bi.sh's
# awtsa), 5MW_Land_DLL_WTurb (openfast, NSPT), ad_MHK_RM1_Fixed (aerodyn_driver, NSPT, MHK) and
# 5MW_Land_QuadRotor_DLL_WSt_OLAF (openfast, polar + OLAF, 4 rotors), all as shipped otherwise. Since K3/K4 (ov12 trees):
# default cases AWT_YFix_WSt 5MW_Land_DLL_WTurb ad_MHK_RM1_Fixed 5MW_Land_QuadRotor_DLL_WSt_OLAF 5MW_Land_Linear_Aero
# (linearization); ad_AWT_SectAvg through OFK_CASES. Each run's wall time, the node load go to <out>/times.tsv; the tower's hp_summary.py prints
# median [min-max] per case and variant and whether the ranges overlap.
#   sbatch -p med -c 8 -J ofk-bemt-inputs-perfmed tests/bemt-inputs/perf.sbatch med
#        omp config (Fortran OPENMP=OFF) at 1 thread, fomp config at 8 threads
#   sbatch -p interactive_gpu --gres=gpu:1 -c 4 -J ofk-bemt-inputs-perfgpu tests/bemt-inputs/perf.sbatch gpu
#        cuda-a100 host, threads = physical cores of the allocation
#SBATCH -t 03:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u10-jobs/%x.%j.log
set -u
set_=$1; REPS=${OFK_REPS:-5}
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
[ $set_ = gpu ] && module load cuda/12.3.0 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
OUT=$B/u10-perf$set_-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $R/tests/wake-wind/cmpdir.py $R/tests/tower-influence/hp_summary.py $H/
export OMP_PROC_BIND=false PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH
NPHYS=$(for c in $(taskset -cp $$ | sed 's/.*: //' | tr ',' '\n' | awk -F- '{if (NF==2) for (i=$1;i<=$2;i++) print i; else print $1}'); do
  echo "$(cat /sys/devices/system/cpu/cpu$c/topology/physical_package_id)-$(cat /sys/devices/system/cpu/cpu$c/topology/core_id)"; done | sort -u | wc -l)
hostname; lscpu | grep -E "Model name"; date
echo "host: nproc $(nproc), $(grep Cpus_allowed_list /proc/self/status), physical cores $NPHYS, load $(cut -d' ' -f1-3 /proc/loadavg)"
RT=$R/deps/openfast/reg_tests/r-test
mkdir -p $OUT/r/modules/aerodyn $OUT/r/glue-codes/openfast
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $OUT/r/glue-codes/openfast/; done
ln -sfn $B/ov12-omp/reg_tests/glue-codes/openfast/5MW_Baseline $OUT/r/glue-codes/openfast/5MW_Baseline
for c in ad_MHK_RM1_Fixed; do cp -rL $RT/modules/aerodyn/$c $OUT/r/modules/aerodyn/$c; rm -f $OUT/r/modules/aerodyn/$c/*.outb; done
c=ad_AWT_SectAvg; cp -rL $RT/modules/aerodyn/ad_AWT_GSShadow $OUT/r/modules/aerodyn/$c; rm -f $OUT/r/modules/aerodyn/$c/*.outb
python3 -I - $OUT/r/modules/aerodyn/$c/AeroDyn.dat <<'EOF'
import sys
f = sys.argv[1]; L = open(f).read().split('\n')
def setv(key, val):
    k = [k for k, l in enumerate(L) if key in l.split()[1:5] and not l.startswith('=')][0]
    L[k] = val.ljust(23) + L[k][L[k].index(' ' + key + ' ') + 1:]
for k, v in (('SectAvg', 'True'), ('SectAvgNPoints', '7'), ('SectAvgPsiBwd', '-45'), ('SectAvgPsiFwd', '30'), ('TwrPotent', '1'), ('TwrShadow', '2')): setv(k, v)
open(f, 'w').write('\n'.join(L))
EOF
case $set_ in
  gpu) V=("pin${NPHYS} cuda-a100 OFK_BI=fortran OMP_NUM_THREADS=$NPHYS" "new${NPHYS} cuda-a100 OMP_NUM_THREADS=$NPHYS");;
  med) export OMP_PROC_BIND=spread OMP_PLACES=threads
       V=("omp1-pin omp OFK_BI=fortran OMP_NUM_THREADS=1" "omp1-new omp OMP_NUM_THREADS=1"
          "fomp8-pin fomp OFK_BI=fortran OMP_NUM_THREADS=8" "fomp8-new fomp OMP_NUM_THREADS=8");;
esac
dir() { case $1 in ad_*) echo "$OUT/r/modules/aerodyn/$1.$2";; *) echo "$OUT/r/glue-codes/openfast/$1.$2";; esac; }
one() {  # one <case> <tag> <cfg> [env...]
  local c=$1 t=$2 k=$3 o exe in; shift 3
  case $c in ad_*) exe=$B/ov12-$k/modules/aerodyn/aerodyn_driver; in=ad_driver.dvr;; *) exe=$B/ov12-$k/glue-codes/openfast/openfast; in=$c.fst;; esac
  o=$(dir $c $t); rm -rf $o; cp -rL $(dirname $o)/$c $o
  ( cd $o && s=$(date +%s%N) && env "$@" $exe $in > stdout.log 2>&1; echo $? > rc; e=$(date +%s%N); python3 -c "print('%.3f'%(($e-$s)/1e9))" > time.txt )
  printf '%s\t%s\t%s\t%s\t%s\n' $c ${t%.*} ${t##*.} $(cat $o/time.txt) "$(cut -d' ' -f1 /proc/loadavg)" >> $OUT/times.tsv
}
CS=${OFK_CASES:-"AWT_YFix_WSt 5MW_Land_DLL_WTurb ad_MHK_RM1_Fixed 5MW_Land_QuadRotor_DLL_WSt_OLAF 5MW_Land_Linear_Aero"}
for rep in $(seq 1 $REPS); do for c in $CS; do for v in "${V[@]}"; do
  set -- $v; tag=$1 k=$2; shift 2; one $c $tag.$rep $k OFK_MODE=fast "$@"
done; done; echo "rep $rep done $(date +%T) load $(cut -d' ' -f1-3 /proc/loadavg)"; done
python3 -I $H/hp_summary.py $OUT/times.tsv
for c in $CS; do for v in "${V[@]}"; do set -- $v; t=$1
  case $t in *pin*) continue;; esac
  p=${t/new/pin}
  echo "A $c $t.1 vs $p.1: $(python3 -I $H/cmpdir.py $(dir $c $t.1) $(dir $c $p.1)) [files differ masked]; R7 $t.1 vs $t.2: $(python3 -I $H/cmpdir.py $(dir $c $t.1) $(dir $c $t.2)); rc $(cat $(dir $c $t.1)/rc)/$(cat $(dir $c $p.1)/rc)"
done; done
for c in $CS; do for t in new pin; do echo "banner $c $t: $(cat $(dir $c "*$t*.1")/stdout.log | grep -h "^\[ofk_bi\]" | sort | uniq -c | tr -s " ")"; done; done
date

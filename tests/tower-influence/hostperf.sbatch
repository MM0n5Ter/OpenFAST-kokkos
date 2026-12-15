#!/bin/bash
# Unit 5 S2 tower-influence, host performance gate (gpuhost brief, 2026-12-11): interleaved repetitions of
# OFK_TWR=fortran ("pin") vs the default before ("old", binaries saved in u8-old/<cfg>) and after ("new", the ov8 tree)
# the serial no-Kokkos path, on bar-r8-tree, bar-perf-tree (aerodyn_driver), 5MW_Land_DLL_WTurb, AWT_YFix_WSt and
# AWT_YFix_WSt at TMax 0.02 (initialisation + 5 steps: shows fixed per-process costs). Each run's wall time, the node
# load and the allowed CPUs go to <out>/times.tsv; hp_summary.py prints median [min-max] per case and variant.
#   sbatch -p interactive_gpu --gres=gpu:1 -c 4 -J ofk-tower-influence-hpgpu hostperf.sbatch gpu
#        cuda-a100 host: 4 threads (= the 4 hyperthreads of the job) vs NPHYS threads, active and passive waiting
#   sbatch -p med -c 8 -J ofk-tower-influence-hpmed hostperf.sbatch med
#        omp config (Fortran OPENMP=OFF) at 1 thread, fomp config at 8 threads
#SBATCH -t 02:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u8-jobs/%x.%j.log
set -u
set_=$1; REPS=${OFK_REPS:-5}
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
[ $set_ = gpu ] && module load cuda/12.3.0 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
OUT=$B/u8-hp$set_-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $R/tests/wake-wind/cmpdir.py $R/tests/induced-velocities/run_case.sh $R/tests/tower-influence/hp_summary.py $H/
export OMP_PROC_BIND=false OFK_MODE=fast PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH
# physical cores among the allowed CPUs
NPHYS=$(for c in $(taskset -cp $$ | sed 's/.*: //' | tr ',' '\n' | awk -F- '{if (NF==2) for (i=$1;i<=$2;i++) print i; else print $1}'); do
  echo "$(cat /sys/devices/system/cpu/cpu$c/topology/physical_package_id)-$(cat /sys/devices/system/cpu/cpu$c/topology/core_id)"; done | sort -u | wc -l)
hostname; lscpu | grep -E "Model name"; date
echo "host: nproc $(nproc), $(grep Cpus_allowed_list /proc/self/status), physical cores $NPHYS, load $(cut -d' ' -f1-3 /proc/loadavg)"
cdir() { [ $1 = bar-perf-tree ] && echo $B/u3-cases/$1 || echo $B/iv-cases/$1; }
RT=$R/deps/openfast/reg_tests/r-test
mkdir -p $OUT/glue; for x in $RT/glue-codes/openfast/*; do ln -sfn $x $OUT/glue/; done
ln -sfn $B/ov8-omp/reg_tests/glue-codes/openfast/5MW_Baseline $OUT/glue/5MW_Baseline
rm $OUT/glue/AWT_YFix_WSt; cp -rL $RT/glue-codes/openfast/AWT_YFix_WSt $OUT/glue/AWT_YFix_WSt
cp -r $OUT/glue/AWT_YFix_WSt $OUT/glue/AWTshort; mv $OUT/glue/AWTshort/AWT_YFix_WSt.fst $OUT/glue/AWTshort/AWTshort.fst
sed -i -E '0,/^( *)20( +TMax)/s//\10.02\2/' $OUT/glue/AWTshort/AWTshort.fst; grep -m1 TMax $OUT/glue/AWTshort/AWTshort.fst
case $set_ in
  gpu) V=("pin4 old cuda-a100 OFK_TWR=fortran OMP_NUM_THREADS=4" "old4 old cuda-a100 OMP_NUM_THREADS=4" "new4 new cuda-a100 OMP_NUM_THREADS=4"
          "pin${NPHYS} old cuda-a100 OFK_TWR=fortran OMP_NUM_THREADS=$NPHYS" "new${NPHYS} new cuda-a100 OMP_NUM_THREADS=$NPHYS"
          "pin${NPHYS}p old cuda-a100 OFK_TWR=fortran OMP_NUM_THREADS=$NPHYS OMP_WAIT_POLICY=passive"
          "new${NPHYS}p new cuda-a100 OMP_NUM_THREADS=$NPHYS OMP_WAIT_POLICY=passive");;
  med) export OMP_PROC_BIND=spread OMP_PLACES=threads
       V=("omp1-pin old omp OFK_TWR=fortran OMP_NUM_THREADS=1" "omp1-old old omp OMP_NUM_THREADS=1" "omp1-new new omp OMP_NUM_THREADS=1"
          "fomp8-pin old fomp OFK_TWR=fortran OMP_NUM_THREADS=8" "fomp8-old old fomp OMP_NUM_THREADS=8" "fomp8-new new fomp OMP_NUM_THREADS=8");;
esac
exe() { [ $1 = old ] && echo $B/u8-old/$2/$3 || { [ $3 = openfast ] && echo $B/ov8-$2/glue-codes/openfast/openfast || echo $B/ov8-$2/modules/aerodyn/aerodyn_driver; }; }
one() {  # one <case> <tag> <old|new> <cfg> [env...]
  local c=$1 t=$2 w=$3 k=$4 o; shift 4
  case $c in
    bar-*) o=$OUT/$c.$t; bash $H/run_case.sh $(exe $w $k aerodyn_driver) $(cdir $c) $o "$@" > /dev/null;;
    *) o=$OUT/glue/$c.$t; rm -rf $o; cp -rL $OUT/glue/$c $o
       ( cd $o && s=$(date +%s%N) && env "$@" $(exe $w $k openfast) $c.fst > stdout.log 2>&1; echo $? > rc; e=$(date +%s%N); python3 -c "print('%.3f'%(($e-$s)/1e9))" > time.txt );;
  esac
  printf '%s\t%s\t%s\t%s\t%s\n' $c ${t%.*} ${t##*.} $(cat $o/time.txt) "$(cut -d' ' -f1 /proc/loadavg)" >> $OUT/times.tsv
}
CS=${OFK_CASES:-"AWTshort AWT_YFix_WSt 5MW_Land_DLL_WTurb bar-r8-tree bar-perf-tree"}
for rep in $(seq 1 $REPS); do for c in $CS; do for v in "${V[@]}"; do
  set -- $v; tag=$1 w=$2 k=$3; shift 3; one $c $tag.$rep $w $k OFK_MODE=fast "$@"
done; done; echo "rep $rep done $(date +%T) load $(cut -d' ' -f1-3 /proc/loadavg)"; done
python3 -I $H/hp_summary.py $OUT/times.tsv
dir() { case $1 in bar-*) echo "$OUT/$1.$2";; *) echo "$OUT/glue/$1.$2";; esac; }
for c in $CS; do for v in "${V[@]}"; do set -- $v; t=$1
  case $t in *pin*) continue;; esac
  p=${t/new/pin}; p=${p/old/pin}
  echo "A $c $t.1 vs $p.1: $(python3 -I $H/cmpdir.py $(dir $c $t.1) $(dir $c $p.1)) [files differ masked]; R7 $t.1 vs $t.2: $(python3 -I $H/cmpdir.py $(dir $c $t.1) $(dir $c $t.2))"
done; done
grep -h "host threads" $OUT/glue/AWT_YFix_WSt.*new*.1/stdout.log $OUT/glue/AWT_YFix_WSt.*old*.1/stdout.log | sort | uniq -c
date

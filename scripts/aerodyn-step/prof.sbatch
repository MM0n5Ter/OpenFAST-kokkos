#!/bin/bash
# aerodyn-step analysis: wall-clock stack profiles (wsamp, main thread, 1 kHz) of the pin on the profile cases,
# then exact call counts from the -pg tree (gprof). notes/aerodyn-step-placement.md section 2.
#   sbatch -J ofk-aerodyn-step-prof scripts/aerodyn-step/prof.sbatch [prof|gprof|all]
# Needs: scripts/aerodyn-step/setup_cases.sh $C $B/ov6-ads-pg; $P/libwsamp.so
#   (gcc -O2 -fPIC -shared -o $P/libwsamp.so scripts/wsamp/wsamp.c -lrt)
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 03:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/ov6-ads-prof/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
what=${1:-all}
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
S=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos/scripts
C=$B/ov6-ads-cases; P=$B/ov6-ads-prof; OUT=$P/run-$SLURM_JOB_ID; mkdir -p $OUT
export OMP_PROC_BIND=spread OMP_PLACES=threads
hostname; lscpu | grep "Model name"; date
REL=$B/openfast-pin-fomp; PG=$B/ov6-ads-pg
# case table: tag | dir under $C | input | kind
CASES="glue5mw|r-test/glue-codes/openfast/5MW_Land_DLL_WTurb|5MW_Land_DLL_WTurb.fst|glue
gluemhk|r-test/glue-codes/openfast/MHK_RM1_Fixed|MHK_RM1_Fixed.fst|glue
glueawt|r-test/glue-codes/openfast/AWT_YFix_WSt|AWT_YFix_WSt.fst|glue
adgs|r-test/modules/aerodyn/ad_5MW_GSPotent|ad_driver.dvr|ad
admhk|r-test/modules/aerodyn/ad_MHK_RM1_Fixed|ad_driver.dvr|ad
olaf|olaf/bar-r8-tree|ad_driver.dvr|ad"
# run <tree> <tag> <dir> <input> <kind> <outname> VAR=val...: private copy of the case, siblings symlinked
run() {
  local tree=$1 tag=$2 dir=$3 inp=$4 kind=$5 name=$6 o=$OUT/$6; shift 6
  local exe=$tree/glue-codes/openfast/openfast; [ $kind = ad ] && exe=$tree/modules/aerodyn/aerodyn_driver
  local w=$o/w; mkdir -p $w/$(dirname $dir)
  for sib in $C/$(dirname $dir)/*; do [ "$(basename $sib)" = "$(basename $dir)" ] || ln -sfn $sib $w/$(dirname $dir)/; done
  [ -d $C/r-test ] && mkdir -p $w/r-test/glue-codes/openfast && for sib in $C/r-test/glue-codes/openfast/5MW_Baseline; do ln -sfn $sib $w/r-test/glue-codes/openfast/ 2>/dev/null; done
  cp -r $C/$dir $w/$(dirname $dir)/
  cd $w/$dir; local t0=$(date +%s.%N)
  env "$@" $exe $inp > $o/stdout.log 2>&1; local rc=$?
  local t1=$(date +%s.%N); cd - >/dev/null
  echo "$name: rc=$rc wall=$(awk -v a=$t0 -v b=$t1 'BEGIN{printf "%.2f", b-a}') s  $(grep -ao 'Total Real Time.*' $o/stdout.log | head -1)"
  echo $w/$dir > $o/workdir
}
if [ $what = prof -o $what = all ]; then
  echo "=== wsamp, Release pin ($REL), OMP_NUM_THREADS=1 (olaf also 8)"
  while IFS='|' read tag dir inp kind; do
    run $REL $tag $dir $inp $kind $tag.rel1 OMP_NUM_THREADS=1 LD_PRELOAD=$P/libwsamp.so WSAMP_OUT=$OUT/$tag.rel1/prof WSAMP_HZ=1000
    python3 $S/aerodyn-step/ad_report.py $OUT/$tag.rel1/prof 1000 --csv $tag > $OUT/$tag.rel1/ad_report.txt 2>&1
  done <<< "$CASES"
  run $REL olaf olaf/bar-r8-tree ad_driver.dvr ad olaf.rel8 OMP_NUM_THREADS=8 LD_PRELOAD=$P/libwsamp.so WSAMP_OUT=$OUT/olaf.rel8/prof WSAMP_HZ=1000
  python3 $S/aerodyn-step/ad_report.py $OUT/olaf.rel8/prof 1000 --csv olaf8 > $OUT/olaf.rel8/ad_report.txt 2>&1
  echo "=== sampler overhead: glue5mw unsampled"
  run $REL glue5mw r-test/glue-codes/openfast/5MW_Land_DLL_WTurb 5MW_Land_DLL_WTurb.fst glue glue5mw.rel1-nosamp OMP_NUM_THREADS=1
fi
if [ $what = gprof -o $what = all ]; then
  echo "=== gprof call counts, -pg pin ($PG), OMP_NUM_THREADS=1"
  while IFS='|' read tag dir inp kind; do
    run $PG $tag $dir $inp $kind $tag.pg OMP_NUM_THREADS=1
    exe=$PG/glue-codes/openfast/openfast; [ $kind = ad ] && exe=$PG/modules/aerodyn/aerodyn_driver
    ( cd $(cat $OUT/$tag.pg/workdir) && gprof -b -p $exe gmon.out > $OUT/$tag.pg/flat.txt 2>&1 && gprof -b -q $exe gmon.out > $OUT/$tag.pg/graph.txt 2>&1; rm -f gmon.out )
  done <<< "$CASES"
fi
date

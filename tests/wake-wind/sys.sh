#!/bin/bash
# Unit 4b (wake-wind) gates 3 and 4 on whole runs: every r-test ad_*OLAF case (aerodyn_driver) and the glue OLAF cases
# (openfast), each in a private copy, all runs with the same binary:
#   A (bitwise with the pin's path): default (H2-H4) vs OFK_WW=fortran, OFK_MODE=strict and fast, 1 thread;
#   R7 (reproducibility): default fast mode again in a second process (1 thread) and with 8 threads.
# Every output file is compared (cmpdir.py: .outb, .out, VTK, .sum, .ech, ...; run date/time text masked in place).
# One verdict line per case and check; details in <work>/sys.log.
#   tests/wake-wind/sys.sh <omp tree> <work dir> [case ...]
# The glue cases need the 5MW_Baseline with the built DISCON controllers: run ctest on <omp tree> first (cpu.sbatch r6).
set -u
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
KO=$1; W=$2; shift 2
H=$(cd "$(dirname "$0")" && pwd); R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
RT=$R/deps/openfast/reg_tests/r-test
AD=$KO/modules/aerodyn/aerodyn_driver; OF=$KO/glue-codes/openfast/openfast
LOG=$W/sys.log; mkdir -p $W/ad $W/glue; : > $LOG
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/ad/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/glue/; done
ln -sfn $KO/reg_tests/glue-codes/openfast/5MW_Baseline $W/glue/5MW_Baseline
NP=${OFK_NP:-8}
CASES=${*:-ad_B1n2_OLAF ad_BAR_OLAF ad_BAR_OLAF_RegFunctionPart2 ad_EllipticalWingInf_OLAF ad_HelicalWakeInf_OLAF ad_Kite_OLAF \
  ad_QuadRotor_OLAF ad_Sphere_OLAF ad_VerticalAxis_OLAF 5MW_Land_QuadRotor_DLL_WSt_OLAF HelicalWake_OLAF EllipticalWing_OLAF \
  MHK_RM1_Floating_MR 5MW_MRSemi_DLL_WSt_WavesIrr}
run() {  # run <case> <tag> [env...]: copy, run, rc into <dir>/rc
  local c=$1 t=$2 k exe in; shift 2
  case $c in ad_*) k=ad; exe=$AD; in=ad_driver.dvr;; *) k=glue; exe=$OF; in=$c.fst;; esac
  local o=$W/$k/$c.$t; rm -rf $o; cp -rL $W/$k/$c $o; touch $o/.start
  ( cd $o && env "$@" "$exe" $in > stdout.log 2>&1; echo $? > rc )
}
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
echo "single-thread runs ($NP at a time): $(date +%T)" >> $LOG
for c in $CASES; do
  for m in strict fast; do
    throttle; run $c ww-$m OMP_NUM_THREADS=1 OFK_MODE=$m &
    throttle; run $c pin-$m OMP_NUM_THREADS=1 OFK_MODE=$m OFK_WW=fortran &
  done
  throttle; run $c ww-fast-p2 OMP_NUM_THREADS=1 OFK_MODE=fast &
done
wait
echo "8-thread runs, one at a time: $(date +%T)" >> $LOG
for c in $CASES; do run $c ww-fast-t8 OMP_NUM_THREADS=8 OMP_PROC_BIND=spread OMP_PLACES=threads OFK_MODE=fast; done
echo "done: $(date +%T)" >> $LOG
nfail=0; nchk=0
chk() {  # chk <gate> <case> <tagA> <tagB>
  local g=$1 c=$2 a b k
  case $c in ad_*) k=ad;; *) k=glue;; esac; a=$W/$k/$c.$3; b=$W/$k/$c.$4
  read n bad msk < <(python3 -I $H/cmpdir.py $a $b --log $LOG)
  local ra=$(cat $a/rc) rb=$(cat $b/rc) no=$(find $a -type f -newer $a/.start ! -name rc ! -name stdout.log | wc -l) nb=$(find $a -maxdepth 1 -name '*.outb' -newer $a/.start | wc -l)
  local v=PASS; { [ "$ra$rb" = 00 ] && [ "$bad" = 0 ] && [ "$no" -ge 1 ]; } || { v=FAIL; nfail=$((nfail+1)); }
  nchk=$((nchk+1))
  echo "$g $c $3/$4: $v (rc $ra/$rb; $n files, $bad differ, $msk equal after date/time mask; $no new output files, $nb outb)"
}
for c in $CASES; do
  chk A $c ww-strict pin-strict; chk A $c ww-fast pin-fast
  chk R7 $c ww-fast ww-fast-p2; chk R7 $c ww-fast ww-fast-t8
done
echo "sys: $([ $nfail = 0 ] && echo PASS || echo FAIL) ($nchk checks, $nfail failing)"
exit $((nfail > 0))

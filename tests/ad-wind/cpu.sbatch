#!/bin/bash
# CPU jobs of unit 5 S1 ad-wind (med partition, 8 cores). One of:
#   sbatch -J ofk-ad-wind-sys  cpu.sbatch sys   R6 on ov7-omp (ctest, 1 thread, -j 8): default and OFK_ADW=fortran, strict and
#        fast, every .outb of each run kept and compared bitwise (A); R7 (fast default with 4 threads vs 1); then the L0
#        (l0_adw.sh) and 4b's l0_ww.sh on the same tree.
#   sbatch -J ofk-ad-wind-perf cpu.sbatch perf  P2/P4 on ov7-fomp (8 threads) and ov7-omp (1 thread): default vs OFK_ADW=fortran,
#        interleaved, best of 3, sequential, on 5MW_Land_DLL_WTurb, ad_5MW_GSPotent, ad_MHK_RM1_Fixed.
# Output dir: opt/build/u7-<what>-<job>; helpers are copied there first (never edit a script a running job uses).
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 06:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u7-jobs/%x.%j.log
set -u
what=$1
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
T=$R/tests/ad-wind; TW=$R/tests/wake-wind
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1
OUT=$B/u7-$what-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $TW/cmpdir.py $T/l0_adw.sh $H/
hostname; lscpu | grep "Model name"; date
case $what in
sys)
  KO=$B/ov7-omp
  RX='aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|OLAF|AeroAcoustics|AeroLin'
  echo "R6 set: $(cd $KO && ctest -N -R "$RX" | grep -c 'Test *#') tests"
  snap() {  # snap <tag>: copy every .outb/.out/.lin written since the stamp
    ( cd $KO/reg_tests && find . -type f \( -name '*.outb' -o -name '*.out' -o -name '*.lin' \) -newer $OUT/stamp | while read f; do
        mkdir -p $OUT/out.$1/$(dirname $f); cp -p $f $OUT/out.$1/$f; done ) ; }
  for v in adw-strict pin-strict adw-fast pin-fast adw-fast-t4; do
    m=${v#*-}; m=${m%-t8}; e="OFK_MODE=$m OMP_NUM_THREADS=1"; [ ${v%%-*} = pin ] && e="$e OFK_ADW=fortran"
    [ $v = adw-fast-t4 ] && e="OFK_MODE=fast OMP_NUM_THREADS=4"
    touch $OUT/stamp; sleep 1
    j=8; [ $v = adw-fast-t4 ] && j=2
    ( cd $KO && env $e ctest -j $j -R "$RX" --timeout 3000 > $OUT/ctest.$v.log 2>&1 )
    grep -E 'Test +#' $OUT/ctest.$v.log | sed -E 's/.*Test +#[0-9]+: ([^ ]+) .*(Passed|\*\*\*Failed|\*\*\*Timeout|\*\*\*Exception|Not Run).*/\1 \2/' | sort > $OUT/ctest.$v.set
    echo "R6 $v ($e): $(grep -E 'tests passed' $OUT/ctest.$v.log)"; grep -vE ' Passed$' $OUT/ctest.$v.set | sed 's/^/    not passed: /'
    snap $v
  done
  for m in strict fast; do
    cmp -s $OUT/ctest.adw-$m.set $OUT/ctest.pin-$m.set && s=SAME || s=DIFFERENT
    echo "R6 $m: pass/fail set default vs OFK_ADW=fortran: $s"
    echo "A $m (bitwise outputs, default vs OFK_ADW=fortran): $(python3 -I $H/cmpdir.py $OUT/out.adw-$m $OUT/out.pin-$m --log $OUT/cmp.$m.log) [files differ masked]"
  done
  echo "R7 (fast default, 4 threads ctest -j2 vs 1 thread -j8): $(python3 -I $H/cmpdir.py $OUT/out.adw-fast $OUT/out.adw-fast-t4 --log $OUT/cmp.r7.log) [files differ masked]"
  OFK_NP=8 bash $T/l0_adw.sh $KO $OUT/l0 > $OUT/l0.verdicts 2>&1; echo "l0_adw.sh rc=$?"; cat $OUT/l0.verdicts
  bash $TW/l0_ww.sh $KO/modules/aerodyn/aerodyn_driver $OUT/l0ww > $OUT/l0ww.verdicts 2>&1; echo "l0_ww.sh rc=$? $(grep -c PASS $OUT/l0ww.verdicts)/11 PASS"
  ;;
perf)
  G=$B/ov7-omp/reg_tests/glue-codes/openfast; RT=$R/deps/openfast/reg_tests/r-test
  mkdir -p $OUT/r/modules/aerodyn $OUT/r/glue-codes/openfast; ln -sfn r/modules/aerodyn $OUT/ad; ln -sfn r/glue-codes/openfast $OUT/glue
  for x in $RT/modules/aerodyn/*; do ln -sfn $x $OUT/ad/; done
  for x in $RT/glue-codes/openfast/*; do ln -sfn $x $OUT/glue/; done
  ln -sfn $G/5MW_Baseline $OUT/glue/5MW_Baseline
  one() {  # one <tree> <case> <tag> [env...]: wall seconds of one run into <dir>/time.txt
    local K=$1 c=$2 t=$3 k exe in; shift 3
    case $c in ad_*) k=ad; exe=$K/modules/aerodyn/aerodyn_driver; in=ad_driver.dvr;; *) k=glue; exe=$K/glue-codes/openfast/openfast; in=$c.fst;; esac
    local o=$OUT/$k/$c.$t; rm -rf $o; cp -rL $OUT/$k/$c $o
    ( cd $o && s=$(date +%s%N) && env "$@" $exe $in > stdout.log 2>&1; echo $? > rc; e=$(date +%s%N); python3 -c "print('%.3f'%(($e-$s)/1e9))" > time.txt )
  }
  for cfg in fomp-t8 omp-t1; do
    K=$B/ov7-${cfg%-*}; th=${cfg#*-t}
    for rep in 1 2 3; do for c in ad_5MW_GSPotent ad_MHK_RM1_Fixed 5MW_Land_DLL_WTurb; do
      one $K $c $cfg.adw.$rep OFK_MODE=fast OMP_NUM_THREADS=$th
      one $K $c $cfg.pin.$rep OFK_MODE=fast OMP_NUM_THREADS=$th OFK_ADW=fortran
    done; done
    for c in ad_5MW_GSPotent ad_MHK_RM1_Fixed 5MW_Land_DLL_WTurb; do
      case $c in ad_*) k=ad;; *) k=glue;; esac
      a=$(cat $OUT/$k/$c.$cfg.adw.*/time.txt | sort -n | head -1); p=$(cat $OUT/$k/$c.$cfg.pin.*/time.txt | sort -n | head -1)
      echo "P2 $cfg $c: OFK_ADW=fortran $p s, default $a s (best of 3; saving $(python3 -c "print('%.1f'%(100*($p-$a)/$p))") %); rc $(cat $OUT/$k/$c.$cfg.*/rc | sort -u | tr '\n' ' ')"
      echo "    all adw: $(cat $OUT/$k/$c.$cfg.adw.*/time.txt | tr '\n' ' ') pin: $(cat $OUT/$k/$c.$cfg.pin.*/time.txt | tr '\n' ' ')"
      echo "A $cfg $c: default vs OFK_ADW=fortran: $(python3 -I $H/cmpdir.py $OUT/$k/$c.$cfg.adw.1 $OUT/$k/$c.$cfg.pin.1) [files differ masked]"
    done
  done
  ;;
esac
date

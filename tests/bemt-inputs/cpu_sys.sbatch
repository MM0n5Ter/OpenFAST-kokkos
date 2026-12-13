#!/bin/bash
# System gates of unit 5 S4 bemt-inputs, shim phase (med partition, 8 cores), adapted from tests/gs-influence/cpu_sys.sbatch.
#   sbatch -J ofk-bemt-inputs-sys tests/bemt-inputs/cpu_sys.sbatch sys
#     R6 on ov12-omp (K3/K4 phase; ov10 in the shim phase) (ctest 'aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'): default and OFK_BI=fortran,
#     strict and fast, 1 thread -j 8; all pin paths (OFK_BI=fortran OFK_GS=fortran OFK_TWR=fortran OFK_ADW=fortran
#     OFK_WW=fortran) strict; default strict at 8 threads -j 1 (R7). Every output file of each run kept and compared
#     bitwise (class B, A). Fast vs strict of the default on the whole set (fast_vs_strict.py, gate 3).
#     Then sys_bi.sh (11 cases, 3 paths, per-step dumps) strict 1 thread, strict 8 threads (R7) and fast 1 thread (gate 3
#     per case), and the sibling harnesses sys_gs.sh (S3), sys_twr.sh (S2), l0_adw.sh (S1), l0_ww.sh (4b) on the same tree.
#   sbatch -J ofk-bemt-inputs-sp tests/bemt-inputs/cpu_sys.sbatch sp
#     sys_bi.sh driver cases on ov12-sp (DOUBLE_PRECISION=OFF), strict 1 thread.
# Output dir: opt/build/u10-<what>-<job>.
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 08:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u10-jobs/%x.%j.log
set -u
what=$1
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
T=$R/tests/bemt-inputs; TG=$R/tests/gs-influence; TT=$R/tests/tower-influence; TW=$R/tests/wake-wind; TA=$R/tests/ad-wind
LIB=$R/deps/openfast/reg_tests/lib
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1
OUT=$B/u10-$what-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $TW/cmpdir.py $T/fast_vs_strict.py $T/sys_bi.sh $R/tests/mhk-loads/sys_mhk_ro.sh $H/   # record of what ran (do not edit the repo copies while queued)
hostname; lscpu | grep "Model name"; date; echo "$(grep Cpus_allowed_list /proc/self/status), load $(cut -d' ' -f1-3 /proc/loadavg)"
KO=${OFK_TREE:-$B/ov12-omp}; export OFK_REPO=$R   # sys_bi.sh runs from the copy in $H
export OFK_BASELINE=$B/ov12-omp/reg_tests/glue-codes/openfast/5MW_Baseline
case $what in
sys)
  RX='aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'
  echo "R6 set: $(cd $KO && ctest -N -R "$RX" | grep -c 'Test *#') tests"
  snap() {
    ( cd $KO/reg_tests && find . -type f -newer $OUT/stamp ! -name '*.log' ! -name '*.html' ! -name '*.png' ! -name '*.pyc' | while read f; do
        mkdir -p $OUT/out.$1/$(dirname $f); cp -p $f $OUT/out.$1/$f; done ) ; }
  for v in bi-strict pin-strict bi-fast pin-fast all-strict bi-strict-t8; do
    m=${v#*-}; m=${m%-t8}; e="OFK_MODE=$m OMP_NUM_THREADS=1"; j=8
    case $v in pin-*) e="$e OFK_BI=fortran";; all-*) e="$e OFK_BI=fortran OFK_GS=fortran OFK_TWR=fortran OFK_ADW=fortran OFK_WW=fortran OFK_MHK=fortran OFK_RO=fortran";; esac
    case $v in *-t8) e="${e/OMP_NUM_THREADS=1/OMP_NUM_THREADS=8}"; j=1;; esac
    touch $OUT/stamp; sleep 1
    ( cd $KO && env $e ctest -j $j -R "$RX" --timeout 3000 > $OUT/ctest.$v.log 2>&1 )
    grep -E 'Test +#' $OUT/ctest.$v.log | sed -E 's/.*Test +#[0-9]+: ([^ ]+) .*(Passed|\*\*\*Failed|\*\*\*Timeout|\*\*\*Exception|Not Run).* ([0-9.]+) sec.*/\1 \2 \3/' | sort > $OUT/ctest.$v.times
    awk '{print $1, $2}' $OUT/ctest.$v.times > $OUT/ctest.$v.set
    echo "R6 $v ($e): $(grep -E 'tests passed' $OUT/ctest.$v.log)"; grep -vE ' Passed$' $OUT/ctest.$v.set | sed 's/^/    not passed: /'
    snap $v
  done
  for p in "bi-strict pin-strict" "bi-fast pin-fast" "bi-strict all-strict" "bi-strict bi-strict-t8" "pin-strict pin-fast"; do
    set -- $p
    cmp -s $OUT/ctest.$1.set $OUT/ctest.$2.set && s=SAME || s=DIFFERENT
    echo "B/A $1 vs $2: pass/fail set $s; outputs: $(python3 -I $H/cmpdir.py $OUT/out.$1 $OUT/out.$2 --log $OUT/cmp.$1.$2.log) [files differ masked]"
  done
  echo "FAST vs STRICT (default, R6 outputs; worst channel per file, r-test verdict of pass_fail):"
  python3 -I $H/fast_vs_strict.py $LIB $OUT/out.bi-strict $OUT/out.bi-fast > $OUT/fvs.r6.log 2>&1
  grep -v ': identical' $OUT/fvs.r6.log | sed 's/^/    /'
  echo "P4 (ctest seconds, -j 8 noisy): tests where default > 1.10 x fortran and > 1 s:"
  for p in "bi-strict pin-strict" "bi-fast pin-fast"; do set -- $p
    join $OUT/ctest.$1.times $OUT/ctest.$2.times | awk -v t="$1/$2" '{s1+=$3; s2+=$5; if ($3>1.10*$5 && $3>1) print "    " t, $1, $3, "vs", $5} END {printf "    %s sum %.1f vs %.1f s\n", t, s1, s2}'
  done
  OFK_NP=8 bash $H/sys_bi.sh $KO $OUT/sysbi1 > $OUT/sysbi1.verdicts 2>&1; echo "sys_bi.sh strict 1 thread rc=$?"; cat $OUT/sysbi1.verdicts
  OFK_THREADS=8 OFK_NP=1 bash $H/sys_bi.sh $KO $OUT/sysbi8 > $OUT/sysbi8.verdicts 2>&1; echo "sys_bi.sh strict 8 threads rc=$?"; cat $OUT/sysbi8.verdicts
  for d in $OUT/sysbi1/ad/*.bi $OUT/sysbi1/glue/*.bi; do c=${d#$OUT/sysbi1/}; echo "R7 $c (strict, default, 1 vs 8 threads): $(python3 -I $H/cmpdir.py $d $OUT/sysbi8/$c --log $OUT/r7.log) [files differ masked]"; done
  OFK_SYS_MODE=fast OFK_NP=8 bash $H/sys_bi.sh $KO $OUT/sysbif > $OUT/sysbif.verdicts 2>&1; echo "sys_bi.sh fast 1 thread rc=$?"; cat $OUT/sysbif.verdicts
  for d in $OUT/sysbi1/ad/*.bi $OUT/sysbi1/glue/*.bi; do c=${d#$OUT/sysbi1/}
    echo "FVS-CASE $c: all files $(python3 -I $H/cmpdir.py $d $OUT/sysbif/$c --log $OUT/fvs.cmp.log) [files differ masked]; $(python3 -I $H/fast_vs_strict.py $LIB $d $OUT/sysbif/$c | tail -n 1)"
  done
  OFK_NP=8 bash $TG/sys_gs.sh $KO $OUT/sysgs > $OUT/sysgs.verdicts 2>&1; echo "sys_gs.sh rc=$? $(grep -c ': PASS' $OUT/sysgs.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysgs.verdicts) FAIL"; grep FAIL $OUT/sysgs.verdicts
  OFK_NP=8 bash $TT/sys_twr.sh $KO $OUT/systwr > $OUT/systwr.verdicts 2>&1; echo "sys_twr.sh rc=$? $(grep -c ': PASS' $OUT/systwr.verdicts) PASS, $(grep -c ': FAIL' $OUT/systwr.verdicts) FAIL"; grep FAIL $OUT/systwr.verdicts
  OFK_NP=8 bash $TA/l0_adw.sh $KO $OUT/l0adw > $OUT/l0adw.verdicts 2>&1; echo "l0_adw.sh rc=$? $(grep -c PASS $OUT/l0adw.verdicts) PASS, $(grep -c FAIL $OUT/l0adw.verdicts) FAIL"
  bash $TW/l0_ww.sh $KO/modules/aerodyn/aerodyn_driver $OUT/l0ww > $OUT/l0ww.verdicts 2>&1; echo "l0_ww.sh rc=$? $(grep -c PASS $OUT/l0ww.verdicts)/11 PASS"
  OFK_NP=8 bash $H/sys_mhk_ro.sh $KO $OUT/sysmhkro > $OUT/sysmhkro.verdicts 2>&1; echo "sys_mhk_ro.sh rc=$? $(grep -c ': PASS' $OUT/sysmhkro.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysmhkro.verdicts) FAIL"; grep FAIL $OUT/sysmhkro.verdicts
  ;;
sp)
  OFK_NP=8 bash $H/sys_bi.sh $B/ov12-sp $OUT/sysbisp awtsa mhk mhksa mhkpolar kite vawt b1n2 combined mhkll mhkskew mhksa0 > $OUT/sysbisp.verdicts 2>&1
  echo "sys_bi.sh SP strict 1 thread rc=$?"; cat $OUT/sysbisp.verdicts
  ;;
esac
date

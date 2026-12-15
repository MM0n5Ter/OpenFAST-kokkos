#!/bin/bash
# System gates of unit 5 S6 mhk-loads + S5 rotor-outputs, shim phase (med partition, 8 cores), adapted from
# tests/bemt-inputs/cpu_sys.sbatch. One run covers both units; each switch is also tested alone.
#   sbatch -J ofk-mhk-loads-sys tests/mhk-loads/cpu_sys.sbatch sys
#     0. sibling L0 trees built fresh against the current ofk_kernels (u11-sib-twr, u11-sib-gs, u11-sib-bi): ctest.
#     1. R6 on ov11-omp (ctest 'aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'), 1 thread -j 8: default,
#        OFK_MHK=fortran, OFK_RO=fortran, both, strict and fast; all pin paths (OFK_MHK OFK_RO OFK_BI OFK_GS OFK_TWR
#        OFK_ADW OFK_WW = fortran) strict; default strict at 8 threads -j 1 (R7). Every output file kept and compared
#        bitwise (class B, A). Fast vs strict of the default on the whole set (gate 3).
#     2. sys_mhk_ro.sh (constructed and extra cases, 4 paths) strict 1 thread, strict 8 threads (R7), fast 1 thread.
#     3. sibling harnesses on the same tree: sys_bi.sh (S4), sys_gs.sh (S3), sys_twr.sh (S2), l0_adw.sh (S1), l0_ww.sh (4b).
#   sbatch -J ofk-mhk-loads-sp tests/mhk-loads/cpu_sys.sbatch sp
#     sys_mhk_ro.sh driver cases on ov11-sp (DOUBLE_PRECISION=OFF), strict 1 thread (audit #7: SP bitwise on all paths).
# Trees: OFK_TREE (default ov11-omp), OFK_SPTREE (default ov11-sp). Output dir: opt/build/u11-<what>-<job>.
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 10:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u11-jobs/%x.%j.log
set -u
what=$1
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
T=$R/tests/mhk-loads; TB=$R/tests/bemt-inputs; TG=$R/tests/gs-influence; TT=$R/tests/tower-influence; TW=$R/tests/wake-wind; TA=$R/tests/ad-wind
LIB=$R/deps/openfast/reg_tests/lib
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1
OUT=$B/u11-$what-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $TW/cmpdir.py $TB/fast_vs_strict.py $T/sys_mhk_ro.sh $TB/sys_bi.sh $H/   # record of what ran
hostname; lscpu | grep "Model name"; date; echo "$(grep Cpus_allowed_list /proc/self/status), load $(cut -d' ' -f1-3 /proc/loadavg)"
KO=${OFK_TREE:-$B/ov11-omp}; export OFK_REPO=$R
export OFK_BASELINE=$B/ov10-omp/reg_tests/glue-codes/openfast/5MW_Baseline
ALL="OFK_MHK=fortran OFK_RO=fortran OFK_BI=fortran OFK_GS=fortran OFK_TWR=fortran OFK_ADW=fortran OFK_WW=fortran"
case $what in
sys)
  for s in "twr tower-influence" "gs gs-influence" "bi bemt-inputs"; do set -- $s
    t=$B/u11-sib-$1
    cmake -S $R/tests/$2 -B $t -DCMAKE_BUILD_TYPE=Release -DKokkos_DIR=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/kokkos-5.3.0-omp/lib64/cmake/Kokkos \
      -DOFK_ROOT=$R -DOPENFAST_SOURCE=$R/deps/openfast -DOPENFAST_PIN_BUILD=$B/openfast-pin > $OUT/sib.$1.cfg.log 2>&1 && \
    cmake --build $t -j 8 > $OUT/sib.$1.build.log 2>&1 && ( cd $t && OMP_PROC_BIND=false ctest -j 4 > $OUT/sib.$1.ctest.log 2>&1 )
    echo "SIBLING L0 $2 rc=$?: $(grep 'tests passed' $OUT/sib.$1.ctest.log 2>/dev/null)"
  done
  RX='aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'
  echo "R6 set: $(cd $KO && ctest -N -R "$RX" | grep -c 'Test *#') tests"
  snap() {
    ( cd $KO/reg_tests && find . -type f -newer $OUT/stamp ! -name '*.log' ! -name '*.html' ! -name '*.png' ! -name '*.pyc' | while read f; do
        mkdir -p $OUT/out.$1/$(dirname $f); cp -p $f $OUT/out.$1/$f; done ) ; }
  for v in new-strict mhk-strict ro-strict both-strict all-strict new-fast mhk-fast ro-fast both-fast new-strict-t8; do
    m=${v#*-}; m=${m%-t8}; e="OFK_MODE=$m OMP_NUM_THREADS=1"; j=8
    case $v in mhk-*) e="$e OFK_MHK=fortran";; ro-*) e="$e OFK_RO=fortran";; both-*) e="$e OFK_MHK=fortran OFK_RO=fortran";; all-*) e="$e $ALL";; esac
    case $v in *-t8) e="${e/OMP_NUM_THREADS=1/OMP_NUM_THREADS=8}"; j=1;; esac
    touch $OUT/stamp; sleep 1
    ( cd $KO && env $e ctest -j $j -R "$RX" --timeout 3000 > $OUT/ctest.$v.log 2>&1 )
    grep -E 'Test +#' $OUT/ctest.$v.log | sed -E 's/.*Test +#[0-9]+: ([^ ]+) .*(Passed|\*\*\*Failed|\*\*\*Timeout|\*\*\*Exception|Not Run).* ([0-9.]+) sec.*/\1 \2 \3/' | sort > $OUT/ctest.$v.times
    awk '{print $1, $2}' $OUT/ctest.$v.times > $OUT/ctest.$v.set
    echo "R6 $v ($e): $(grep -E 'tests passed' $OUT/ctest.$v.log)"; grep -vE ' Passed$' $OUT/ctest.$v.set | sed 's/^/    not passed: /'
    snap $v
  done
  for p in "new-strict mhk-strict" "new-strict ro-strict" "new-strict both-strict" "new-strict all-strict" "new-fast mhk-fast" "new-fast ro-fast" "new-fast both-fast" "new-strict new-strict-t8"; do
    set -- $p
    cmp -s $OUT/ctest.$1.set $OUT/ctest.$2.set && s=SAME || s=DIFFERENT
    echo "B/A $1 vs $2: pass/fail set $s; outputs: $(python3 -I $H/cmpdir.py $OUT/out.$1 $OUT/out.$2 --log $OUT/cmp.$1.$2.log) [files differ masked]"
  done
  echo "FAST vs STRICT (default, R6 outputs; worst channel per file, r-test verdict of pass_fail):"
  python3 -I $H/fast_vs_strict.py $LIB $OUT/out.new-strict $OUT/out.new-fast > $OUT/fvs.r6.log 2>&1
  grep -v ': identical' $OUT/fvs.r6.log | sed 's/^/    /'
  python3 -I $H/fast_vs_strict.py $LIB $OUT/out.both-strict $OUT/out.both-fast > $OUT/fvs.r6.both.log 2>&1
  echo "    (both switches fortran: $(tail -n 1 $OUT/fvs.r6.both.log))"
  echo "P4 (ctest seconds, -j 8 noisy): tests where default > 1.10 x both-fortran and > 1 s:"
  for p in "new-strict both-strict" "new-fast both-fast"; do set -- $p
    join $OUT/ctest.$1.times $OUT/ctest.$2.times | awk -v t="$1/$2" '{s1+=$3; s2+=$5; if ($3>1.10*$5 && $3>1) print "    " t, $1, $3, "vs", $5} END {printf "    %s sum %.1f vs %.1f s\n", t, s1, s2}'
  done
  OFK_NP=8 bash $H/sys_mhk_ro.sh $KO $OUT/sys1 > $OUT/sys1.verdicts 2>&1; echo "sys_mhk_ro.sh strict 1 thread rc=$?"; cat $OUT/sys1.verdicts
  OFK_THREADS=8 OFK_NP=1 bash $H/sys_mhk_ro.sh $KO $OUT/sys8 > $OUT/sys8.verdicts 2>&1; echo "sys_mhk_ro.sh strict 8 threads rc=$?"; cat $OUT/sys8.verdicts
  for d in $OUT/sys1/ad/*.new $OUT/sys1/glue/*.new; do c=${d#$OUT/sys1/}; echo "R7 $c (strict, default, 1 vs 8 threads): $(python3 -I $H/cmpdir.py $d $OUT/sys8/$c --log $OUT/r7.log) [files differ masked]"; done
  OFK_SYS_MODE=fast OFK_NP=8 bash $H/sys_mhk_ro.sh $KO $OUT/sysf > $OUT/sysf.verdicts 2>&1; echo "sys_mhk_ro.sh fast 1 thread rc=$?"; cat $OUT/sysf.verdicts
  for d in $OUT/sys1/ad/*.new $OUT/sys1/glue/*.new; do c=${d#$OUT/sys1/}
    echo "FVS-CASE $c: all files $(python3 -I $H/cmpdir.py $d $OUT/sysf/$c --log $OUT/fvs.cmp.log) [files differ masked]; $(python3 -I $H/fast_vs_strict.py $LIB $d $OUT/sysf/$c | tail -n 1)"
  done
  OFK_NP=8 bash $H/sys_bi.sh $KO $OUT/sysbi > $OUT/sysbi.verdicts 2>&1; echo "sys_bi.sh rc=$? $(grep -c ': PASS' $OUT/sysbi.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysbi.verdicts) FAIL"; grep FAIL $OUT/sysbi.verdicts
  OFK_NP=8 bash $TG/sys_gs.sh $KO $OUT/sysgs > $OUT/sysgs.verdicts 2>&1; echo "sys_gs.sh rc=$? $(grep -c ': PASS' $OUT/sysgs.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysgs.verdicts) FAIL"; grep FAIL $OUT/sysgs.verdicts
  OFK_NP=8 bash $TT/sys_twr.sh $KO $OUT/systwr > $OUT/systwr.verdicts 2>&1; echo "sys_twr.sh rc=$? $(grep -c ': PASS' $OUT/systwr.verdicts) PASS, $(grep -c ': FAIL' $OUT/systwr.verdicts) FAIL"; grep FAIL $OUT/systwr.verdicts
  OFK_NP=8 bash $TA/l0_adw.sh $KO $OUT/l0adw > $OUT/l0adw.verdicts 2>&1; echo "l0_adw.sh rc=$? $(grep -c PASS $OUT/l0adw.verdicts) PASS, $(grep -c FAIL $OUT/l0adw.verdicts) FAIL"
  bash $TW/l0_ww.sh $KO/modules/aerodyn/aerodyn_driver $OUT/l0ww > $OUT/l0ww.verdicts 2>&1; echo "l0_ww.sh rc=$? $(grep -c PASS $OUT/l0ww.verdicts)/11 PASS"
  ;;
sp)
  OFK_NP=8 bash $H/sys_mhk_ro.sh ${OFK_SPTREE:-$B/ov11-sp} $OUT/syssp admhk admhkflt mhkpolar mhkcav0 mhkseabed kite > $OUT/syssp.verdicts 2>&1
  echo "sys_mhk_ro.sh SP strict 1 thread rc=$?"; cat $OUT/syssp.verdicts
  OFK_NP=8 bash $H/sys_bi.sh ${OFK_SPTREE:-$B/ov11-sp} $OUT/sysbisp awtsa mhk mhkpolar kite vawt b1n2 combined > $OUT/sysbisp.verdicts 2>&1
  echo "sys_bi.sh SP (S4 cases, siblings on the SP tree) rc=$?"; grep SYS $OUT/sysbisp.verdicts | cut -c1-160
  ;;
esac
date

#!/bin/bash
# Jobs of unit 5 S1, second item (OLAF wake slices). Helpers are copied to the output dir first (never edit a script a
# running job uses). Output dir: opt/build/u13-<what>-<job>. One of:
#   sbatch -J ofk-ad-wind-poison wake.sbatch poison   poison.sh on ov13-poison (every OLAF r-test, 4b's BAR variants)
#   sbatch -J ofk-ad-wind-sys    wake.sbatch sys      R6 on ov13-omp (default / OFK_ADW=fortran / all pin paths, strict and
#        fast, every .outb/.out/.lin kept and compared), R7 (fast, 8 threads vs 1), l0_adw.sh, l0_ww.sh
#   sbatch -J ofk-ad-wind-perf   wake.sbatch perf     P2 on ov13-fomp, 8 threads, 5 interleaved repetitions
#   sbatch -J ofk-ad-wind-gpu -p interactive_gpu --gres=gpu:1 wake.sbatch gpu   P2 on ov13-cuda-a100 host (threads = cores)
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 06:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u13-jobs/%x.%j.log
set -u
what=$1
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
T=$R/tests/ad-wind; TW=$R/tests/wake-wind
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1
export OFK_BASELINE=${OFK_BASELINE:-$B/ov12-omp/reg_tests/glue-codes/openfast/5MW_Baseline}
OUT=$B/u13-$what-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H/tests/ad-wind $H/tests/wake-wind
cp $T/*.sh $T/*.py $H/tests/ad-wind/; cp $TW/*.sh $TW/*.py $H/tests/wake-wind/; ln -sfn $R/deps $H/deps
hostname; lscpu | grep "Model name"; date
case $what in
poison)
  OFK_NP=8 bash $H/tests/ad-wind/poison.sh $B/ov13-poison $OUT/p > $OUT/poison.verdicts 2>&1; echo "poison.sh rc=$?"
  cat $OUT/poison.verdicts
  ;;
sys)
  KO=${OFK_TREE:-$B/ov13-omp}; LIB=$R/deps/openfast/reg_tests/lib; export OFK_REPO=$R
  cp $R/tests/bemt-inputs/sys_bi.sh $R/tests/mhk-loads/sys_mhk_ro.sh $H/   # these two find the repo through OFK_REPO
  for u in gs-influence tower-influence; do mkdir -p $H/tests/$u; cp $R/tests/$u/*.sh $R/tests/$u/*.py $H/tests/$u/; done
  RX='aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'
  ALL="OFK_ADW=fortran OFK_WW=fortran OFK_BI=fortran OFK_GS=fortran OFK_TWR=fortran OFK_MHK=fortran OFK_RO=fortran"
  echo "R6 set: $(cd $KO && ctest -N -R "$RX" | grep -c 'Test *#') tests"
  snap() {
    ( cd $KO/reg_tests && find . -type f -newer $OUT/stamp ! -name '*.log' ! -name '*.html' ! -name '*.png' ! -name '*.pyc' | while read f; do
        mkdir -p $OUT/out.$1/$(dirname $f); cp -p $f $OUT/out.$1/$f; done ) ; }
  for v in adw-strict pin-strict all-strict adw-fast pin-fast all-fast adw-strict-t8 adw-fast-t8; do
    m=${v#*-}; m=${m%-t8}; e="OFK_MODE=$m OMP_NUM_THREADS=1"; j=8
    case $v in pin-*) e="$e OFK_ADW=fortran";; all-*) e="$e $ALL";; esac
    case $v in *-t8) e="${e/OMP_NUM_THREADS=1/OMP_NUM_THREADS=8}"; j=1;; esac
    touch $OUT/stamp; sleep 1
    ( cd $KO && env $e ctest -j $j -R "$RX" --timeout 3000 > $OUT/ctest.$v.log 2>&1 )
    grep -E 'Test +#' $OUT/ctest.$v.log | sed -E 's/.*Test +#[0-9]+: ([^ ]+) .*(Passed|\*\*\*Failed|\*\*\*Timeout|\*\*\*Exception|Not Run).* ([0-9.]+) sec.*/\1 \2 \3/' | sort > $OUT/ctest.$v.times
    awk '{print $1, $2}' $OUT/ctest.$v.times > $OUT/ctest.$v.set
    echo "R6 $v ($e): $(grep -E 'tests passed' $OUT/ctest.$v.log)"; grep -vE ' Passed$' $OUT/ctest.$v.set | sed 's/^/    not passed: /'
    snap $v
  done
  for p in "adw-strict pin-strict" "adw-strict all-strict" "adw-fast pin-fast" "adw-fast all-fast" "adw-strict adw-strict-t8" "adw-fast adw-fast-t8"; do
    set -- $p
    cmp -s $OUT/ctest.$1.set $OUT/ctest.$2.set && s=SAME || s=DIFFERENT
    echo "B/A $1 vs $2: pass/fail set $s; outputs: $(python3 -I $H/tests/wake-wind/cmpdir.py $OUT/out.$1 $OUT/out.$2 --log $OUT/cmp.$1.$2.log) [files differ masked]"
  done
  OFK_NP=8 bash $H/tests/ad-wind/l0_adw.sh $KO $OUT/l0adw > $OUT/l0adw.verdicts 2>&1; echo "l0_adw.sh rc=$? $(grep -c ': PASS' $OUT/l0adw.verdicts) PASS, $(grep -c ': FAIL' $OUT/l0adw.verdicts) FAIL"; grep FAIL $OUT/l0adw.verdicts
  bash $H/tests/wake-wind/l0_ww.sh $KO/modules/aerodyn/aerodyn_driver $OUT/l0ww > $OUT/l0ww.verdicts 2>&1; echo "l0_ww.sh rc=$? $(grep -c ': PASS' $OUT/l0ww.verdicts)/11 PASS"; grep FAIL $OUT/l0ww.verdicts
  OFK_NP=8 bash $H/tests/tower-influence/sys_twr.sh $KO $OUT/systwr > $OUT/systwr.verdicts 2>&1; echo "sys_twr.sh rc=$? $(grep -c ': PASS' $OUT/systwr.verdicts) PASS, $(grep -c ': FAIL' $OUT/systwr.verdicts) FAIL"; grep FAIL $OUT/systwr.verdicts
  OFK_NP=8 bash $H/tests/gs-influence/sys_gs.sh $KO $OUT/sysgs > $OUT/sysgs.verdicts 2>&1; echo "sys_gs.sh rc=$? $(grep -c ': PASS' $OUT/sysgs.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysgs.verdicts) FAIL"; grep FAIL $OUT/sysgs.verdicts
  OFK_NP=8 bash $H/sys_bi.sh $KO $OUT/sysbi > $OUT/sysbi.verdicts 2>&1; echo "sys_bi.sh rc=$? $(grep -c ': PASS' $OUT/sysbi.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysbi.verdicts) FAIL"; grep FAIL $OUT/sysbi.verdicts
  OFK_NP=8 bash $H/sys_mhk_ro.sh $KO $OUT/sysmhkro > $OUT/sysmhkro.verdicts 2>&1; echo "sys_mhk_ro.sh rc=$? $(grep -c ': PASS' $OUT/sysmhkro.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysmhkro.verdicts) FAIL"; grep FAIL $OUT/sysmhkro.verdicts
  ;;
sib)
  # re-run of the sibling checks that failed in sys 2744404 (ww.dump in the all-pin comparison; strike stdout date)
  KO=${OFK_TREE:-$B/ov13-omp}; export OFK_REPO=$R
  cp $R/tests/bemt-inputs/sys_bi.sh $H/
  for u in gs-influence tower-influence; do mkdir -p $H/tests/$u; cp $R/tests/$u/*.sh $R/tests/$u/*.py $H/tests/$u/; done
  OFK_NP=8 bash $H/tests/tower-influence/sys_twr.sh $KO $OUT/systwr > $OUT/systwr.verdicts 2>&1; echo "sys_twr.sh rc=$? $(grep -c ': PASS' $OUT/systwr.verdicts) PASS, $(grep -c ': FAIL' $OUT/systwr.verdicts) FAIL"; grep FAIL $OUT/systwr.verdicts
  OFK_NP=8 bash $H/tests/gs-influence/sys_gs.sh $KO $OUT/sysgs > $OUT/sysgs.verdicts 2>&1; echo "sys_gs.sh rc=$? $(grep -c ': PASS' $OUT/sysgs.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysgs.verdicts) FAIL"; grep FAIL $OUT/sysgs.verdicts
  OFK_NP=8 bash $H/sys_bi.sh $KO $OUT/sysbi > $OUT/sysbi.verdicts 2>&1; echo "sys_bi.sh rc=$? $(grep -c ': PASS' $OUT/sysbi.verdicts) PASS, $(grep -c ': FAIL' $OUT/sysbi.verdicts) FAIL"; grep FAIL $OUT/sysbi.verdicts
  ;;
perf|gpu|split)
  # P2: 5 interleaved repetitions (order alternates), default vs OFK_ADW=fortran, fast mode; medians and spread
  if [ $what = gpu ]; then
    KF=${OFK_TREE:-$B/ov13-cuda-a100}; export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:${LD_LIBRARY_PATH:-}
    nvidia-smi -L; export OMP_PROC_BIND=false OMP_NUM_THREADS=${SLURM_CPUS_PER_TASK:-4}
  else
    KF=${OFK_TREE:-$B/ov13-fomp}; export OMP_PROC_BIND=spread OMP_PLACES=threads OMP_NUM_THREADS=8
  fi
  # split: the wake skip alone = ov13-head-fomp (HEAD 0fced72, before this item; W1-W3 on) vs ov13-fomp, both default.
  # The tag "pin" then means the HEAD tree (default), "adw" this tree (default).
  KP=$KF; EP="OFK_ADW=fortran"; [ $what = split ] && { KP=$B/ov13-head-fomp; EP="OFK_MODE=fast"; echo "split: pin tag = $KP default"; }
  echo "tree $KF, OMP_NUM_THREADS=$OMP_NUM_THREADS, $(grep Cpus_allowed_list /proc/self/status)"
  RT=$R/deps/openfast/reg_tests/r-test; mkdir -p $OUT/r/modules/aerodyn $OUT/r/glue-codes/openfast; ln -sfn r/glue-codes/openfast $OUT/glue
  for x in $RT/glue-codes/openfast/*; do ln -sfn $x $OUT/glue/; done; ln -sfn $OFK_BASELINE $OUT/glue/5MW_Baseline
  cdir() { [ $1 = bar-perf-tree ] && echo $B/u3-cases/$1 || echo $B/iv-cases/$1; }
  one() {  # one <case> <tag> [env...]: wall seconds into <dir>/time.txt
    local c=$1 t=$2 o exe in; shift 2
    case $c in bar-*) o=$OUT/bar/$c.$t; mkdir -p $OUT/bar; rm -rf $o; cp -r $(cdir $c) $o
                       [ -e $OUT/bar/BAR_Baseline ] || ln -sfn $(readlink -f $(cdir $c)/../BAR_Baseline) $OUT/bar/BAR_Baseline
                       exe=$KF/modules/aerodyn/aerodyn_driver; in=ad_driver.dvr;;
               *) o=$OUT/glue/$c.$t; rm -rf $o; cp -rL $OUT/glue/$c $o; exe=$KF/glue-codes/openfast/openfast; in=$c.fst;; esac
    ( cd $o && s=$(date +%s%N) && env OFK_MODE=fast "$@" $exe $in > stdout.log 2>&1; echo $? > rc; e=$(date +%s%N); python3 -c "print('%.3f'%(($e-$s)/1e9))" > time.txt )
  }
  CS=${OFK_PERF_CASES:-bar-r8-tree bar-perf-tree EllipticalWing_OLAF 5MW_Land_QuadRotor_DLL_WSt_OLAF 5MW_Land_DLL_WTurb}
  for rep in 1 2 3 4 5; do for c in $CS; do
    if [ $((rep % 2)) = 1 ]; then one $c adw.$rep; KF=$KP one $c pin.$rep $EP; else KF=$KP one $c pin.$rep $EP; one $c adw.$rep; fi
  done; done
  for c in $CS; do
    case $c in bar-*) k=bar;; *) k=glue;; esac
    python3 - $OUT/$k $c <<'PY'
import sys, glob, statistics as st
d, c = sys.argv[1:3]
v = {t: sorted(float(open(f).read()) for f in glob.glob(f'{d}/{c}.{t}.*/time.txt')) for t in ('pin', 'adw')}
rc = sorted({open(f).read().strip() for f in glob.glob(f'{d}/{c}.*/rc')})
mp, ma = st.median(v['pin']), st.median(v['adw'])
print(f"P2 {c}: OFK_ADW=fortran median {mp:.3f} s [{v['pin'][0]:.3f}-{v['pin'][-1]:.3f}], default median {ma:.3f} s "
      f"[{v['adw'][0]:.3f}-{v['adw'][-1]:.3f}] (n={len(v['adw'])}/{len(v['pin'])}); saving {100*(mp-ma)/mp:.1f} %; ratio default/fortran {ma/mp:.3f}; rc {' '.join(rc)}")
PY
    echo "A $c: default vs OFK_ADW=fortran (rep 1): $(python3 -I $H/tests/wake-wind/cmpdir.py $OUT/$k/$c.adw.1 $OUT/$k/$c.pin.1) [files differ masked]"
  done
  ;;
gprof)
  # wind points per step: IfW point calls (uniformfield_getvel) and tower points (TwrInflArray calls are per slice) on the -pg tree
  X=${OFK_TREE:-$B/ov13-fomp-pg}; export OMP_NUM_THREADS=1
  RT=$R/deps/openfast/reg_tests/r-test; mkdir -p $OUT/r/glue-codes/openfast; ln -sfn r/glue-codes/openfast $OUT/glue
  for x in $RT/glue-codes/openfast/*; do ln -sfn $x $OUT/glue/; done; ln -sfn $OFK_BASELINE $OUT/glue/5MW_Baseline
  cdir() { [ $1 = bar-perf-tree ] && echo $B/u3-cases/$1 || echo $B/iv-cases/$1; }
  for c in bar-r8-tree bar-perf-tree EllipticalWing_OLAF 5MW_Land_QuadRotor_DLL_WSt_OLAF; do for v in adw pin; do
    e="OFK_MODE=fast"; [ $v = pin ] && e="$e OFK_ADW=fortran"
    case $c in bar-*) o=$OUT/bar/$c.$v; mkdir -p $OUT/bar; rm -rf $o; cp -r $(cdir $c) $o
                       [ -e $OUT/bar/BAR_Baseline ] || ln -sfn $(readlink -f $(cdir $c)/../BAR_Baseline) $OUT/bar/BAR_Baseline
                       exe=$X/modules/aerodyn/aerodyn_driver; in=ad_driver.dvr;;
               *) o=$OUT/glue/$c.$v; rm -rf $o; cp -rL $OUT/glue/$c $o; exe=$X/glue-codes/openfast/openfast; in=$c.fst;; esac
    ( cd $o && env $e $exe $in > stdout.log 2>&1; echo $? > rc; gprof -b -p -z $exe gmon.out > flat.txt 2>&1 )
    echo "--- $c $v (rc $(cat $o/rc)):"; grep -E " (uniformfield_getvel|ifw_flowfield_getvelacc|getlocaltowerprops|twrinflarray|twrinflarray_ofk|ad_calcwind|ad_calcoutput|ad_updatestates)$" $o/flat.txt | awk '{print "    calls", $4, $NF}'
  done; done
  ;;
esac
date

#!/bin/bash
# System jobs of unit 5 S2 tower-influence, shim phase (med partition, 8 cores). One of:
#   sbatch -J ofk-tower-influence-sys  cpu_sys.sbatch sys   R6 on ov8-omp (ctest): default and OFK_TWR=fortran, strict and
#        fast, 1 thread -j 8; OFK_TWR=fortran OFK_ADW=fortran strict; default and fortran fast at 8 threads -j 1 (R7);
#        every output file of each run kept and compared bitwise (class B, A); then sys_twr.sh (tower cases, 3 paths, per-step dumps, the
#        tower strike), and S1's l0_adw.sh and 4b's l0_ww.sh on the same tree.
#   sbatch -J ofk-tower-influence-perf cpu_sys.sbatch perf  P2/P4 on ov8-fomp, 8 threads: default vs OFK_TWR=fortran,
#        interleaved, best of 3: 5MW_Land_DLL_WTurb, AWT_YFix_WSt (SectAvg), bar-r8-tree, bar-perf-tree.
#   sbatch -J ofk-tower-influence-p4adw cpu_sys.sbatch p4adw  S1's open P4 on ov8-omp (strict, 1 thread): 10 interleaved
#        repetitions of py_ad_MHK_RM1_Fixed, py_ad_5MW_OC4Semi_WSt_WavesWN, py_ad_B1n2_OLAF, default vs OFK_ADW=fortran;
#        and ad_MHK_RM1_Fixed at TMax 0.1 / 60 / 600 s, default vs OFK_ADW=fortran (the MHK gain vs the step count).
# Output dir: opt/build/u8-<what>-<job>; helpers are copied there first.
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 06:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u8-jobs/%x.%j.log
set -u
what=$1
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
T=$R/tests/tower-influence; TW=$R/tests/wake-wind; TA=$R/tests/ad-wind
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1
OUT=$B/u8-$what-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $TW/cmpdir.py $R/tests/induced-velocities/run_case.sh $H/
hostname; lscpu | grep "Model name"; date
KO=${OFK_TREE:-$B/ov8-omp}
cdir() { [ $1 = bar-perf-tree ] && echo $B/u3-cases/$1 || echo $B/iv-cases/$1; }
case $what in
sys)
  RX='aerodyn_utest|ad_|5MW_Land|MHK_RM1|AWT_YFix|UAE|OLAF|Linear'
  echo "R6 set: $(cd $KO && ctest -N -R "$RX" | grep -c 'Test *#') tests"
  snap() {  # snap <tag>: copy every output file written since the stamp (not logs, plots or ctest's own files)
    ( cd $KO/reg_tests && find . -type f -newer $OUT/stamp ! -name '*.log' ! -name '*.html' ! -name '*.png' ! -name '*.pyc' | while read f; do
        mkdir -p $OUT/out.$1/$(dirname $f); cp -p $f $OUT/out.$1/$f; done ) ; }
  for v in twr-strict pin-strict twr-fast pin-fast both-strict twr-fast-t8 pin-fast-t8; do
    m=${v#*-}; m=${m%-t8}; e="OFK_MODE=$m OMP_NUM_THREADS=1"; j=8
    case $v in pin-*) e="$e OFK_TWR=fortran";; both-*) e="$e OFK_TWR=fortran OFK_ADW=fortran";; esac
    case $v in *-t8) e="${e/OMP_NUM_THREADS=1/OMP_NUM_THREADS=8}"; j=1;; esac
    touch $OUT/stamp; sleep 1
    ( cd $KO && env $e ctest -j $j -R "$RX" --timeout 3000 > $OUT/ctest.$v.log 2>&1 )
    grep -E 'Test +#' $OUT/ctest.$v.log | sed -E 's/.*Test +#[0-9]+: ([^ ]+) .*(Passed|\*\*\*Failed|\*\*\*Timeout|\*\*\*Exception|Not Run).* ([0-9.]+) sec.*/\1 \2 \3/' | sort > $OUT/ctest.$v.times
    awk '{print $1, $2}' $OUT/ctest.$v.times > $OUT/ctest.$v.set
    echo "R6 $v ($e): $(grep -E 'tests passed' $OUT/ctest.$v.log)"; grep -vE ' Passed$' $OUT/ctest.$v.set | sed 's/^/    not passed: /'
    snap $v
  done
  for p in "twr-strict pin-strict" "twr-fast pin-fast" "twr-strict both-strict" "twr-fast-t8 pin-fast-t8" "twr-fast twr-fast-t8" "pin-fast pin-fast-t8"; do
    set -- $p
    cmp -s $OUT/ctest.$1.set $OUT/ctest.$2.set && s=SAME || s=DIFFERENT
    echo "B/A $1 vs $2: pass/fail set $s; outputs: $(python3 -I $H/cmpdir.py $OUT/out.$1 $OUT/out.$2 --log $OUT/cmp.$1.$2.log) [files differ masked]"
  done
  echo "P4 (ctest seconds, -j 8 / -j 1 noisy): tests where default > 1.10 x fortran and > 1 s:"
  for p in "twr-strict pin-strict" "twr-fast pin-fast" "twr-fast-t8 pin-fast-t8"; do set -- $p
    join $OUT/ctest.$1.times $OUT/ctest.$2.times | awk -v t="$1/$2" '{s1+=$3; s2+=$5; if ($3>1.10*$5 && $3>1) print "    " t, $1, $3, "vs", $5} END {printf "    %s sum %.1f vs %.1f s\n", t, s1, s2}'
  done
  OFK_NP=8 bash $T/sys_twr.sh $KO $OUT/systwr > $OUT/systwr.verdicts 2>&1; echo "sys_twr.sh rc=$?"; cat $OUT/systwr.verdicts
  OFK_NP=8 bash $TA/l0_adw.sh $KO $OUT/l0adw > $OUT/l0adw.verdicts 2>&1; echo "l0_adw.sh rc=$? $(grep -c PASS $OUT/l0adw.verdicts) PASS, $(grep -c FAIL $OUT/l0adw.verdicts) FAIL"
  bash $TW/l0_ww.sh $KO/modules/aerodyn/aerodyn_driver $OUT/l0ww > $OUT/l0ww.verdicts 2>&1; echo "l0_ww.sh rc=$? $(grep -c PASS $OUT/l0ww.verdicts)/11 PASS"
  ;;
perf)
  KF=${OFK_TREE:-$B/ov8-fomp}
  G=$KO/reg_tests/glue-codes/openfast; RT=$R/deps/openfast/reg_tests/r-test
  mkdir -p $OUT/glue; for x in $RT/glue-codes/openfast/*; do ln -sfn $x $OUT/glue/; done; ln -sfn $G/5MW_Baseline $OUT/glue/5MW_Baseline
  export OMP_PROC_BIND=spread OMP_PLACES=threads OMP_NUM_THREADS=8
  one() {  # one <case> <tag> [env...]
    local c=$1 t=$2 o; shift 2
    case $c in bar-*) bash $H/run_case.sh $KF/modules/aerodyn/aerodyn_driver $(cdir $c) $OUT/$c.$t "$@" > /dev/null; return;; esac
    o=$OUT/glue/$c.$t; rm -rf $o; cp -rL $OUT/glue/$c $o
    ( cd $o && s=$(date +%s%N) && env "$@" $KF/glue-codes/openfast/openfast $c.fst > stdout.log 2>&1; echo $? > rc; e=$(date +%s%N); python3 -c "print('%.3f'%(($e-$s)/1e9))" > time.txt )
  }
  dir() { case $1 in bar-*) echo "$OUT/$1.$2";; *) echo "$OUT/glue/$1.$2";; esac; }  # quoted: the caller globs
  CS="5MW_Land_DLL_WTurb AWT_YFix_WSt bar-r8-tree bar-perf-tree"
  for rep in 1 2 3; do for c in $CS; do
    one $c twr.$rep OFK_MODE=fast; one $c pin.$rep OFK_MODE=fast OFK_TWR=fortran
  done; done
  for c in $CS; do
    a=$(cat $(dir $c 'twr.*')/time.txt | sort -n | head -1); p=$(cat $(dir $c 'pin.*')/time.txt | sort -n | head -1)
    echo "P2 fomp-t8 $c: OFK_TWR=fortran $p s, default $a s (best of 3; saving $(python3 -c "print('%.1f'%(100*($p-$a)/$p))") %)"
    echo "    all default: $(cat $(dir $c 'twr.*')/time.txt | tr '\n' ' ') fortran: $(cat $(dir $c 'pin.*')/time.txt | tr '\n' ' ')"
    echo "A fomp-t8 $c: default vs OFK_TWR=fortran: $(python3 -I $H/cmpdir.py $(dir $c twr.1) $(dir $c pin.1)) [files differ masked]; R7 default run 1 vs 2: $(python3 -I $H/cmpdir.py $(dir $c twr.1) $(dir $c twr.2))"
  done
  ;;
smoke)  # after the Q6 dispatch change: class B smoke set default vs fortran at 1 and 8 threads (fast), and R7 (1 vs 8)
  OFK_SYS_MODE=fast OFK_THREADS=1 OFK_NP=8 bash $T/sys_twr.sh $KO $OUT/t1 > $OUT/t1.verdicts 2>&1; echo "sys_twr.sh 1 thread rc=$?"; cat $OUT/t1.verdicts
  OFK_SYS_MODE=fast OFK_THREADS=8 OFK_NP=1 bash $T/sys_twr.sh $KO $OUT/t8 > $OUT/t8.verdicts 2>&1; echo "sys_twr.sh 8 threads rc=$?"; cat $OUT/t8.verdicts
  for d in $OUT/t1/ad/*.twr $OUT/t1/glue/*.twr; do c=${d#$OUT/t1/}; echo "R7 $c (1 vs 8 threads, default): $(python3 -I $H/cmpdir.py $d $OUT/t8/$c --log $OUT/r7.log) [files differ masked]"; done
  ;;
p4adw)
  export OMP_NUM_THREADS=1 OFK_MODE=strict
  PT="py_ad_MHK_RM1_Fixed py_ad_5MW_OC4Semi_WSt_WavesWN py_ad_B1n2_OLAF"
  for rep in $(seq 1 10); do for c in $PT; do for v in adw pin; do
    e=""; [ $v = pin ] && e="OFK_ADW=fortran"
    ( cd $KO && s=$(date +%s%N); env $e ctest -R "^$c\$" > $OUT/$c.$v.$rep.log 2>&1; r=$?; t=$(date +%s%N); python3 -c "print('%.3f'%(($t-$s)/1e9))" > $OUT/$c.$v.$rep.time; echo $r > $OUT/$c.$v.$rep.rc )
  done; done; done
  for c in $PT; do
    python3 - $OUT $c <<'EOF'
import sys, glob, statistics as st
o, c = sys.argv[1], sys.argv[2]
d = {v: sorted(float(open(f).read()) for f in glob.glob(f'{o}/{c}.{v}.*.time')) for v in ('adw', 'pin')}
rc = {v: sorted(set(open(f).read().strip() for f in glob.glob(f'{o}/{c}.{v}.*.rc'))) for v in ('adw', 'pin')}
ma, mp = st.median(d['adw']), st.median(d['pin'])
print(f"P4 {c}: default median {ma:.3f} s [min {d['adw'][0]:.3f}, max {d['adw'][-1]:.3f}], OFK_ADW=fortran median {mp:.3f} s "
      f"[min {d['pin'][0]:.3f}, max {d['pin'][-1]:.3f}], ratio of medians {ma/mp:.3f}, ratio of mins {d['adw'][0]/d['pin'][0]:.3f}; rc {rc}")
EOF
  done
  # the MHK gain vs the step count: TMax 0.1 (1 step: initialisation), 60 (the r-test) and 600 s, 3 interleaved runs each
  RT=$R/deps/openfast/reg_tests/r-test/modules/aerodyn
  for tm in 0.1 60 600; do
    C=$OUT/mhk$tm; mkdir -p $C; cp -rL $RT/ad_MHK_RM1_Fixed $C/case; rm -f $C/case/*.outb
    sed -i -E "s/^ *60 +TMax/          $tm     TMax/" $C/case/ad_driver.dvr; grep -m1 TMax $C/case/ad_driver.dvr
    for rep in 1 2 3; do
      bash $H/run_case.sh $KO/modules/aerodyn/aerodyn_driver $C/case $C/adw.$rep > /dev/null
      bash $H/run_case.sh $KO/modules/aerodyn/aerodyn_driver $C/case $C/pin.$rep OFK_ADW=fortran > /dev/null
    done
    a=$(cat $C/adw.*/time.txt | sort -n | head -1); p=$(cat $C/pin.*/time.txt | sort -n | head -1)
    echo "MHK TMax $tm: OFK_ADW=fortran $p s, default $a s (best of 3; saving $(python3 -c "print('%.1f'%(100*($p-$a)/$p))") %); all $(cat $C/adw.*/time.txt | tr '\n' ' ') / $(cat $C/pin.*/time.txt | tr '\n' ' '); A $(python3 -I $H/cmpdir.py $C/adw.1 $C/pin.1)"
  done
  ;;
esac
date

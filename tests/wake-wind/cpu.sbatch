#!/bin/bash
# CPU jobs of unit 4b wake-wind, phase 2 (med partition, 8 cores). One of:
#   sbatch -J ofk-wake-wind-sys   cpu.sbatch sys    R6: ctest on ov5-omp (1 thread), default and OFK_WW=fortran, strict and
#        fast; then sys.sh: outputs/VTK bitwise (A) of every r-test ad_*OLAF case and the glue cases, and R7.
#   sbatch -J ofk-wake-wind-perf  cpu.sbatch perf   P2 and the wind/tower re-measurement on ov5-fomp (P2 config, 8 threads):
#        pin+OpenMP (openfast-pin-fomp) vs default vs OFK_WW=fortran, best of 3, sequential; one wsamp-sampled run each.
#   sbatch -J ofk-wake-wind-gprof cpu.sbatch gprof  exact call counts (ov5-fomp-pg, 1 thread): wind and tower points per step.
# Output dir: opt/build/u5-<what>-<job>; helpers are copied there first (never edit a script a running job uses).
#SBATCH -p med
#SBATCH -c 8
#SBATCH -t 05:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u5-jobs/%x.%j.log
set -u
what=$1
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
T=$R/tests/wake-wind; TI=$R/tests/induced-velocities
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH PYTHONDONTWRITEBYTECODE=1
OUT=$B/u5-$what-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $T/sys.sh $T/cmpdir.py $TI/run_case.sh $R/scripts/wsamp/wsamp_report.py $H/
hostname; lscpu | grep "Model name"; date
cdir() { [ $1 = bar-perf-tree ] && echo $B/u3-cases/$1 || echo $B/iv-cases/$1; }
case $what in
sys)
  KO=$B/ov5-omp
  RX='aerodyn_utest|OLAF|5MW_MRSemi_DLL_WSt_WavesIrr|MHK_RM1_Floating_MR$'
  echo "R6 set: $(cd $KO && ctest -N -R "$RX" | grep -c 'Test *#') tests"
  for v in ww-strict pin-strict ww-fast pin-fast; do
    e="OFK_MODE=${v#*-}"; [ ${v%%-*} = pin ] && e="$e OFK_WW=fortran"
    ( cd $KO && env OMP_NUM_THREADS=1 $e ctest -j 8 -R "$RX" --timeout 3000 > $OUT/ctest.$v.log 2>&1 )
    grep -E 'Test +#' $OUT/ctest.$v.log | sed -E 's/.*Test +#[0-9]+: ([^ ]+) .*(Passed|\*\*\*Failed|\*\*\*Timeout|\*\*\*Exception|Not Run).*/\1 \2/' | sort > $OUT/ctest.$v.set
    echo "R6 $v ($e): $(grep -E 'tests passed' $OUT/ctest.$v.log)"; grep -vE ' Passed$' $OUT/ctest.$v.set | sed 's/^/    not passed: /'
  done
  for m in strict fast; do
    cmp -s $OUT/ctest.ww-$m.set $OUT/ctest.pin-$m.set && s=SAME || s=DIFFERENT
    echo "R6 $m: pass/fail set default vs OFK_WW=fortran: $s"
  done
  bash $H/sys.sh $KO $OUT/sys > $OUT/sys.verdicts 2>&1; echo "sys.sh rc=$?"
  grep -E 'FAIL|^sys:' $OUT/sys.verdicts | head -40; grep -c PASS $OUT/sys.verdicts
  ;;
perf)
  KF=$B/ov5-fomp/modules/aerodyn/aerodyn_driver; PIN=$B/openfast-pin-fomp/modules/aerodyn/aerodyn_driver
  export OMP_PROC_BIND=spread OMP_PLACES=threads OMP_NUM_THREADS=8
  for rep in 1 2 3; do for c in bar-r8-tree bar-perf-tree; do
    bash $H/run_case.sh $PIN $(cdir $c) $OUT/$c.pin.$rep OFK_MODE=fast | head -1
    bash $H/run_case.sh $KF $(cdir $c) $OUT/$c.ww.$rep OFK_MODE=fast | head -1
    bash $H/run_case.sh $KF $(cdir $c) $OUT/$c.fortran.$rep OFK_MODE=fast OFK_WW=fortran | head -1
  done; done
  for c in bar-r8-tree bar-perf-tree; do
    for v in pin ww fortran; do
      echo "P2 $c $v: best of 3 $(cat $OUT/$c.$v.*/time.txt | sort -n | head -1) s (all: $(cat $OUT/$c.$v.*/time.txt | tr '\n' ' '))"
    done
    echo "A $c (8 threads, fast): default vs OFK_WW=fortran: $(python3 -I $H/cmpdir.py $OUT/$c.ww.1 $OUT/$c.fortran.1) [files differ masked]"
    echo "R7 $c: default run 1 vs 2: $(python3 -I $H/cmpdir.py $OUT/$c.ww.1 $OUT/$c.ww.2)"
  done
  echo "=== sampled runs (wsamp, 500 Hz, main thread)"
  for c in bar-r8-tree bar-perf-tree; do for v in ww fortran; do
    o=$OUT/$c.$v.samp; e=""; [ $v = fortran ] && e="OFK_WW=fortran"
    bash $H/run_case.sh $KF $(cdir $c) $o OFK_MODE=fast $e LD_PRELOAD=$B/u4-prof/libwsamp.so WSAMP_OUT=$o/prof WSAMP_HZ=500 | head -1
    python3 $H/wsamp_report.py $o/prof 500 --buckets > $o/report.txt 2>&1
    echo "--- $c $v: $(head -1 $o/report.txt)"; grep -E ' (ad_calcwind|setinputsforfvw|getlocaltowerprops|uniformfield_getvel|twrinflarray) ' $o/report.txt | head -5 | sed 's/^/    /'
  done; done
  ;;
gprof)
  X=$B/ov5-fomp-pg/modules/aerodyn/aerodyn_driver
  for c in bar-r8-tree bar-perf-tree; do for v in ww fortran; do
    o=$OUT/$c.$v; e=""; [ $v = fortran ] && e="OFK_WW=fortran"
    bash $H/run_case.sh $X $(cdir $c) $o OMP_NUM_THREADS=1 OFK_MODE=fast $e | head -1
    ( cd $o && gprof -b -p -z $X gmon.out > flat.txt 2>&1 )
    echo "--- $c $v (300 steps):"; grep -E "uniformfield_getvel|getlocaltowerprops|twrinflarray|ad_calcwind|setinputsforfvw|ifw_flowfield_getvelacc" $o/flat.txt | awk '{print "    calls", $4, $NF}'
  done; done
  ;;
esac
date

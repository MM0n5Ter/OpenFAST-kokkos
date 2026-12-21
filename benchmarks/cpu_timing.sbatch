#!/bin/bash
#SBATCH -J ofk-bench-cpu
#SBATCH -p med
#SBATCH --constraint=sr64
#SBATCH -c 16
#SBATCH --mem=32G
#SBATCH -t 01:45:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/bench-cpu/%x.%j.log
# All three benchmarks timed on one med node type (sr64), original vs final port, plus the BAR wake
# frames for the animation. Each step is timed and independent (a failing step does not stop the others).
#   b3:   BAR + Phase VI, original and port (strict, fast) at 1 and 8 threads, REPEATS_B3 passes
#         (outputs of every pass serve the precision tables, their wall times the speed statistics)
#   b1:   elliptical wing, default repeats (24 stock grids, 6 per panel count)
#   b2:   cylinder, REPEATS_B2 independent passes
#   anim: bar-180 with OLAF VTK output every step, original and strict port
set -u
T=/weka/scratch/jhu/zli426/zzhan381/Transformation
REPO=$T/OpenFAST-kokkos
PIN=${PIN:-$T/opt/build/main1-pin}
OMP=${OMP:-$T/opt/build/final-omp}
REPEATS_B2=${REPEATS_B2:-5}
REPEATS_B3=${REPEATS_B3:-3}
SECTIONS=${SECTIONS:-b3 b1 b2 anim}
W=$T/opt/build/bench-cpu/run-${SLURM_JOB_ID:-local}
PY=$T/opt/venv-rtest/bin/python
source /etc/profile.d/zz-dsai_lmod.sh >/dev/null 2>&1
module load gcc/12.3.0 cmake/3.31.12 openblas/0.3.28 >/dev/null 2>&1
mkdir -p $W/builds
ln -sfn $PIN $W/builds/build-pin; ln -sfn $OMP $W/builds/build-omp
CPU=$(grep -m1 'model name' /proc/cpuinfo | sed 's/.*: //')
echo "node $(hostname) cpu '$CPU' cores $(nproc) mem $(free -g | awk '/Mem:/{print $2}')G pin=$PIN port=$OMP"
cd $REPO/benchmarks
# Runs a command; prints "<name> maxrss_kb=N" (peak RSS over all waited-for descendants) to stderr.
RSS='import resource,subprocess,sys
rc=subprocess.call(sys.argv[2:])
print(sys.argv[1], "maxrss_kb=%d" % resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss, file=sys.stderr)
sys.exit(rc)'
has() { [[ " $SECTIONS " == *" $1 "* ]]; }
step() {  # step <name> <command...>: wall time, exit code and peak RSS of the step
  local name=$1; shift; local t0=$(date +%s)
  $PY -c "$RSS" "$name" "$@" > $W/$name.out 2> $W/$name.err
  local rc=$?
  echo "STEP $name rc=$rc wall_s=$(( $(date +%s) - t0 )) $(grep -h maxrss_kb $W/$name.err | tail -1)"
}
if has b3; then
step b3 $PY phase-vi-bar/run.py $W/b3 --builds $W/builds --device cpu
for r in $(seq 2 $REPEATS_B3); do
  mkdir -p $W/b3-$r && cp -r $W/b3/input $W/b3-$r/
  step b3-$r $PY phase-vi-bar/run.py $W/b3-$r --builds $W/builds --device cpu
done
fi
has b1 && step b1 $PY elliptical-wing/run.py --pin $PIN --port $OMP --out $W/b1
if has b2; then
mkdir -p $W/b2 && tar -xJf cylinder/input/decks.tar.xz -C $W/b2
for r in $(seq 1 $REPEATS_B2); do
  step b2-$r $PY cylinder/run.py $W/b2/input $W/b2/runs-$r $PIN $OMP --cpu "$CPU" --tower-backend OpenMP
done
fi
# Animation frames: bar-180 as prepared by the b3 step, OLAF VTK at every OLAF step.
if has anim; then
for m in pin strict; do
  d=$W/anim/$m; mkdir -p $d
  cp -r $W/b3/input/BAR_Baseline $W/anim/ 2>/dev/null; cp -r $W/b3/input/bar-180/. $d/
  sed -i -E 's/^[0-9]+(\s+WrVTk\b)/1\1/; s/^\S+(\s+VTK_fps\b)/default\1/' $d/OLAF.dat
  grep -E 'WrVTk|VTK_fps' $d/OLAF.dat | head -2
  exe=$PIN; [ $m = strict ] && exe=$OMP
  ( cd $d && export OMP_NUM_THREADS=1 OFK_MODE=strict && step anim-$m $exe/modules/aerodyn/aerodyn_driver ad_driver.dvr )
  echo "anim $m frames: $(find $d -name '*AllSeg*.vtk' | wc -l)"
done
fi
echo "DONE $(date)"

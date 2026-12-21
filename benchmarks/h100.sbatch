#!/bin/bash
#SBATCH -J ofk-bench-h100
#SBATCH -p h100
#SBATCH --gres=gpu:1
#SBATCH -c 8
#SBATCH --mem=32G
#SBATCH -t 00:50:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/bench-h100/%x.%j.log
# All three benchmarks on one H100 node in one job: data for the precision and the speed slides.
#
# Precision: every section keeps the outputs of the original (pin, run on this node's CPU) and of
#   the CUDA port in strict and fast mode, in the runners' run directories (full-precision text
#   where the runner writes it), so port-vs-original tables and error-against-time plots can be made.
# Speed: wall time per run (and per step) from the runners. Repeats give medians and spread. The b3
#   first pass also runs the original and the OpenMP port at 1 and 8 threads on the same node, and an
#   OFK_IV_PROFILE run of bar-180 (kernel/transfer split).
#
# Sections, in priority order (env SECTIONS, default all; each is timed, a failure does not stop the next):
#   b3    BAR + Phase VI: pass 1 = --device both; passes 2..REPEATS_B3 = --device gpu (CUDA only)
#   b1    elliptical wing: original vs CUDA port, precision runs + REPEATS_B1 timing trials
#   b2    cylinder: REPEATS_B2 passes, original vs CUDA port (tower kernels on the device)
#   anim  BAR bar-180 wake frames from the CUDA port (strict), VTK at every OLAF step, to set next to
#         the CPU frames of cpu_timing.sbatch
#
# Budget: one H100 here bills 1,876 billing-minutes per minute, and Slurm reserves the full -t.
#   Full job (-t 0:50):     about 94,000 billing-minutes reserved.
#   Headline only (b3 pass 1 + 1 GPU repeat, -t 0:19), about 35,600 (fits the ~36,600 left on 2026-12-21):
#     sbatch -t 0:19:00 --export=ALL,SECTIONS=b3,REPEATS_B3=2 benchmarks/h100.sbatch
set -u
T=/weka/scratch/jhu/zli426/zzhan381/Transformation
REPO=$T/OpenFAST-kokkos
PIN=${PIN:-$T/opt/build/main1-pin}
OMP=${OMP:-$T/opt/build/final-omp}
CUDA=${CUDA:-$T/opt/build/final-cuda-h100}
SECTIONS=${SECTIONS:-b3 b1 b2 anim}
REPEATS_B3=${REPEATS_B3:-3}
REPEATS_B1=${REPEATS_B1:-6}
REPEATS_B2=${REPEATS_B2:-3}
W=$T/opt/build/bench-h100/run-${SLURM_JOB_ID:-local}
PY=$T/opt/venv-rtest/bin/python
source /etc/profile.d/zz-dsai_lmod.sh >/dev/null 2>&1
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=$T/opt/openblas-0.3.28-portable/lib:${LD_LIBRARY_PATH:-}
mkdir -p $W/builds
ln -sfn $PIN $W/builds/build-pin; ln -sfn $OMP $W/builds/build-omp; ln -sfn $CUDA $W/builds/build-cuda
CPU=$(grep -m1 'model name' /proc/cpuinfo | sed 's/.*: //')
GPU=$(nvidia-smi --query-gpu=name --format=csv,noheader | head -1)
{ echo "node $(hostname) job ${SLURM_JOB_ID:-local} date $(date -Is)"
  echo "cpu '$CPU' cores_allocated $(nproc) mem_node $(free -g | awk '/Mem:/{print $2}')G gpu '$GPU'"
  echo "repo $(git -C $REPO rev-parse HEAD) pin=$PIN omp=$OMP cuda=$CUDA"
  echo "sections '$SECTIONS' repeats b3=$REPEATS_B3 b1=$REPEATS_B1 b2=$REPEATS_B2"
  nvidia-smi --query-gpu=name,memory.total,driver_version,clocks.max.sm --format=csv,noheader; } | tee $W/node.txt
cd $REPO/benchmarks
# Runs a command; prints "<name> maxrss_kb=N" (peak RSS over all waited-for descendants) to stderr.
RSS='import resource,subprocess,sys
rc=subprocess.call(sys.argv[2:])
print(sys.argv[1], "maxrss_kb=%d" % resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss, file=sys.stderr)
sys.exit(rc)'
step() {  # step <name> <command...>: wall time, exit code and peak RSS of the step
  local name=$1; shift; local t0=$(date +%s)
  $PY -c "$RSS" "$name" "$@" > $W/$name.out 2> $W/$name.err
  local rc=$?
  echo "STEP $name rc=$rc wall_s=$(( $(date +%s) - t0 )) $(grep -h maxrss_kb $W/$name.err | tail -1)"
}
has() { [[ " $SECTIONS " == *" $1 "* ]]; }

if has b3; then
  step b3-1 $PY phase-vi-bar/run.py $W/b3-1 --builds $W/builds --device both
  for r in $(seq 2 $REPEATS_B3); do
    mkdir -p $W/b3-$r && cp -r $W/b3-1/input $W/b3-$r/
    step b3-$r $PY phase-vi-bar/run.py $W/b3-$r --builds $W/builds --device gpu
  done
fi
if has b1; then
  step b1 $PY elliptical-wing/run.py --pin $PIN --port $CUDA --repeats $REPEATS_B1 --out $W/b1
fi
if has b2; then
  mkdir -p $W/b2 && tar -xJf cylinder/input/decks.tar.xz -C $W/b2
  for r in $(seq 1 $REPEATS_B2); do
    step b2-$r $PY cylinder/run.py $W/b2/input $W/b2/runs-$r $PIN $CUDA --cpu "$CPU" --tower-backend Cuda --gpu "$GPU"
  done
fi
if has anim; then
  I=$W/b3-1/input
  [ -d $I ] || { mkdir -p $W/anim-prep && $PY phase-vi-bar/run.py $W/anim-prep --prepare-only >/dev/null 2>&1; I=$W/anim-prep/input; }
  d=$W/anim/cuda-strict; mkdir -p $d
  cp -r $I/BAR_Baseline $W/anim/; cp -r $I/bar-180/. $d/
  sed -i -E 's/^[0-9]+(\s+WrVTk\b)/1\1/; s/^\S+(\s+VTK_fps\b)/default\1/' $d/OLAF.dat
  ( cd $d && export OMP_NUM_THREADS=1 OFK_MODE=strict OFK_TC=kokkos && step anim-cuda-strict $CUDA/modules/aerodyn/aerodyn_driver ad_driver.dvr )
  echo "anim cuda-strict frames: $(find $d -name '*AllSeg*.vtk' | wc -l)"
fi
echo "DONE $(date -Is)"

#!/bin/bash
# Unit 4b wake-wind on a CUDA build (A100 MIG 2g.20gb, interactive_gpu; correctness and host-time glimpse, not P3).
# CUDA builds compile the Fortran with OPENMP=OFF, so TwrInflArray is serial here (W5): the host is where H3 saves most.
# ov5-cuda-a100 aerodyn_driver, bar-r8-tree and bar-perf-tree: default (twice: R7) vs OFK_WW=fortran (A), one
# wsamp-sampled run of each for the wind and tower buckets.
#   sbatch -J ofk-wake-wind-mig tests/wake-wind/gpu_mig.sbatch
#SBATCH -p interactive_gpu
#SBATCH --gres=gpu:1
#SBATCH -c 4
#SBATCH -t 01:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u5-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
OUT=$B/u5-mig-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $R/tests/wake-wind/cmpdir.py $R/tests/induced-velocities/run_case.sh $R/scripts/wsamp/wsamp_report.py $H/
export OMP_PROC_BIND=false OMP_NUM_THREADS=4
hostname; nvidia-smi -L; lscpu | grep "Model name"; date
KC=$B/ov5-cuda-a100/modules/aerodyn/aerodyn_driver
cdir() { [ $1 = bar-perf-tree ] && echo $B/u3-cases/$1 || echo $B/iv-cases/$1; }
for c in bar-r8-tree bar-perf-tree; do
  bash $H/run_case.sh $KC $(cdir $c) $OUT/$c.ww.1 OFK_MODE=fast | head -1
  bash $H/run_case.sh $KC $(cdir $c) $OUT/$c.fortran.1 OFK_MODE=fast OFK_WW=fortran | head -1
  bash $H/run_case.sh $KC $(cdir $c) $OUT/$c.ww.2 OFK_MODE=fast | head -1
  bash $H/run_case.sh $KC $(cdir $c) $OUT/$c.fortran.2 OFK_MODE=fast OFK_WW=fortran | head -1
  echo "A $c (GPU build, fast): default vs OFK_WW=fortran: $(python3 -I $H/cmpdir.py $OUT/$c.ww.1 $OUT/$c.fortran.1) [files differ masked]"
  echo "R7 $c (GPU build): default run 1 vs 2: $(python3 -I $H/cmpdir.py $OUT/$c.ww.1 $OUT/$c.ww.2)"
  for v in ww fortran; do
    o=$OUT/$c.$v.samp; e=""; [ $v = fortran ] && e="OFK_WW=fortran"
    bash $H/run_case.sh $KC $(cdir $c) $o OFK_MODE=fast $e LD_PRELOAD=$B/u4-prof/libwsamp.so WSAMP_OUT=$o/prof WSAMP_HZ=500 | head -1
    python3 $H/wsamp_report.py $o/prof 500 --buckets > $o/report.txt 2>&1
    echo "--- $c $v: $(head -1 $o/report.txt)"; grep -E ' (ad_calcwind|setinputsforfvw|getlocaltowerprops|uniformfield_getvel) ' $o/report.txt | head -4 | sed 's/^/    /'
  done
done
date

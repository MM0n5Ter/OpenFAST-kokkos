#!/bin/bash
# Unit 5 S2 tower-influence, shim phase, on a CUDA build's host (A100 MIG, interactive_gpu; indicative timing only).
# CUDA builds compile the Fortran with OPENMP=OFF, so the pin's TwrInflArray loop is serial here; the kernel stays on the
# host (decision #16). ov8-cuda-a100: default vs OFK_TWR=fortran, interleaved, best of 3, threads = physical cores, on bar-r8-tree,
# bar-perf-tree (aerodyn_driver), 5MW_Land_DLL_WTurb, AWT_YFix_WSt (openfast); A (bitwise) and R7 (run 1 vs 2).
#   sbatch -J ofk-tower-influence-mig tests/tower-influence/gpu_sys.sbatch
#SBATCH -p interactive_gpu
#SBATCH --gres=gpu:1
#SBATCH -c 4
#SBATCH -t 02:00:00
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/u8-jobs/%x.%j.log
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
OUT=$B/u8-mig-$SLURM_JOB_ID; H=$OUT/h; mkdir -p $H
cp $R/tests/wake-wind/cmpdir.py $R/tests/induced-velocities/run_case.sh $H/
# threads = physical cores of the allocation (-c 4 = 2 cores x 2 hyperthreads): with 4 threads both paths ran 6-9x slower on
# the OLAF cases (job 2718964, hostperf.sbatch gpu); OFK_GPU_THREADS overrides
NPHYS=$(for c in $(taskset -cp $$ | sed 's/.*: //' | tr ',' '\n' | awk -F- '{if (NF==2) for (i=$1;i<=$2;i++) print i; else print $1}'); do
  echo "$(cat /sys/devices/system/cpu/cpu$c/topology/physical_package_id)-$(cat /sys/devices/system/cpu/cpu$c/topology/core_id)"; done | sort -u | wc -l)
export OMP_PROC_BIND=false OMP_NUM_THREADS=${OFK_GPU_THREADS:-$NPHYS} PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH
hostname; nvidia-smi -L; lscpu | grep -E "Model name|^CPU\(s\)"; date
echo "host: nproc $(nproc), $(grep Cpus_allowed_list /proc/self/status), load $(cut -d" " -f1-3 /proc/loadavg), $(env | grep ^OMP_ | tr '\n' ' '), running procs on node $(ps -e --no-headers -o stat | grep -c R)"
KC=$B/ov8-cuda-a100
cdir() { [ $1 = bar-perf-tree ] && echo $B/u3-cases/$1 || echo $B/iv-cases/$1; }
RT=$R/deps/openfast/reg_tests/r-test
mkdir -p $OUT/glue; for x in $RT/glue-codes/openfast/*; do ln -sfn $x $OUT/glue/; done
ln -sfn $B/ov8-omp/reg_tests/glue-codes/openfast/5MW_Baseline $OUT/glue/5MW_Baseline
one() {  # one <case> <tag> [env...]
  local c=$1 t=$2 o; shift 2
  case $c in bar-*) bash $H/run_case.sh $KC/modules/aerodyn/aerodyn_driver $(cdir $c) $OUT/$c.$t "$@" > /dev/null; return;; esac
  o=$OUT/glue/$c.$t; rm -rf $o; cp -rL $OUT/glue/$c $o
  ( cd $o && s=$(date +%s%N) && env "$@" $KC/glue-codes/openfast/openfast $c.fst > stdout.log 2>&1; echo $? > rc; e=$(date +%s%N); python3 -c "print('%.3f'%(($e-$s)/1e9))" > time.txt )
}
dir() { case $1 in bar-*) echo "$OUT/$1.$2";; *) echo "$OUT/glue/$1.$2";; esac; }  # quoted: the caller globs
CS=${OFK_CASES:-"bar-r8-tree bar-perf-tree 5MW_Land_DLL_WTurb AWT_YFix_WSt"}
if [ "${OFK_DIAG:-0}" = 1 ]; then  # diagnosis of the host slowdown: serial kernel, OpenMP binding, 1 thread
  for rep in 1 2; do for c in $CS; do
    one $c twr.$rep OFK_MODE=fast; one $c pin.$rep OFK_MODE=fast OFK_TWR=fortran
    one $c ser.$rep OFK_MODE=fast OFK_TWR_PAR_MIN=2000000000
    one $c bind.$rep OFK_MODE=fast OMP_PROC_BIND=spread OMP_PLACES=threads
    one $c t1.$rep OFK_MODE=fast OMP_NUM_THREADS=1; one $c t1pin.$rep OFK_MODE=fast OMP_NUM_THREADS=1 OFK_TWR=fortran
  done; done
  for c in $CS; do for v in twr pin ser bind t1 t1pin; do echo "DIAG $c $v: $(cat $(dir $c "$v.*")/time.txt | sort -n | tr '\n' ' ')"; done; done
  date; exit 0
fi
for rep in 1 2 3; do for c in $CS; do
  one $c twr.$rep OFK_MODE=fast; one $c pin.$rep OFK_MODE=fast OFK_TWR=fortran
done; done
for c in $CS; do
  a=$(cat $(dir $c 'twr.*')/time.txt | sort -n | head -1); p=$(cat $(dir $c 'pin.*')/time.txt | sort -n | head -1)
  echo "P2 cuda-a100-host $c: OFK_TWR=fortran $p s, default $a s (best of 3; saving $(python3 -c "print('%.1f'%(100*($p-$a)/$p))") %)"
  echo "    all default: $(cat $(dir $c 'twr.*')/time.txt | tr '\n' ' ') fortran: $(cat $(dir $c 'pin.*')/time.txt | tr '\n' ' ')"
  echo "A cuda-a100 $c: default vs OFK_TWR=fortran: $(python3 -I $H/cmpdir.py $(dir $c twr.1) $(dir $c pin.1)) [files differ masked]; R7 default 1 vs 2: $(python3 -I $H/cmpdir.py $(dir $c twr.1) $(dir $c twr.2))"
done
date

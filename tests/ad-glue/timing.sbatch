#!/bin/bash
# P2 of unit ad-glue on med: wall time of whole runs, the C++ glue (default) against the pin's Fortran glue
# (OFK_ADG=fortran) in ONE binary, modes alternated, REPS runs each, one thread. Cases are the l0_adg.sh case
# directories (copied to a shared file system).
#   sbatch -J ofk-ad-glue-timing -o <log> tests/ad-glue/timing.sbatch <build tree> <dir with r/modules/aerodyn/<case>, r/glue-codes/openfast/<case>>
#SBATCH -p med
#SBATCH -c 4
#SBATCH -t 02:00:00
set -u
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1
B=$1; T=$2; REPS=${REPS:-5}
hostname; lscpu | grep "Model name"; date
export OFK_MODE=strict OMP_NUM_THREADS=1
for d in $T/r/modules/aerodyn/* $T/r/glue-codes/openfast/*; do
  [ -L $d ] && continue; c=$(basename $d)
  if ls $d/*.dvr >/dev/null 2>&1; then exe=$B/modules/aerodyn/aerodyn_driver; in=$(cd $d && ls *.dvr | head -1); else exe=$B/glue-codes/openfast/openfast; in=$(cd $d && ls *.fst | head -1); fi
  for r in $(seq $REPS); do for m in cpp fortran; do
    e=""; [ $m = fortran ] && e="OFK_ADG=fortran"
    t0=$(date +%s.%N); ( cd $d && env $e $exe $in > /dev/null 2>&1 ); rc=$?; t1=$(date +%s.%N)
    echo "time $c $m $r $rc $t0 $t1"
  done; done
done | python3 -c "
import sys, collections
t = collections.defaultdict(list)
for l in sys.stdin:
    _, c, m, r, rc, a, b = l.split(); assert rc == '0', l
    t[c, m].append(float(b) - float(a))
for c in sorted({k[0] for k in t}):
    a, f = sorted(t[c, 'cpp']), sorted(t[c, 'fortran'])
    print('P2 adg %-9s C++ glue min %.3f median %.3f s | Fortran glue min %.3f median %.3f s | ratio of minima %.4f' % (c, a[0], a[len(a)//2], f[0], f[len(f)//2], a[0]/f[0]))
"
date

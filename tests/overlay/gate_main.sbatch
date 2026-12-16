#!/bin/bash
# Full system gate run of a commit on main (notes/criteria.md R6, R7, R8 at system level): the whole OpenFAST
# regression set (209 ctest cases) on the pin and on the overlay trees, CPU and H100.
#   trees: $B/<P>-pin, <P>-off, <P>-omp, <P>-fomp, <P>-cuda-h100   (tools/openfast-build.sh; P = tree prefix, e.g. main1)
#   sbatch -J ofk-gate-cpu -p med       -c 8 -t 12:00:00                 tests/overlay/gate_main.sbatch cpu <P>
#   sbatch -J ofk-gate-gpu -p h100,h200 -c 8 -t 12:00:00 --gres=gpu:1    tests/overlay/gate_main.sbatch gpu <P>
#   sbatch -J ofk-gate-cmp -p med -c 2 -t 01:00:00 -d afterany:<cpu>:<gpu> tests/overlay/gate_main.sbatch cmp <P> <cpu job> <gpu job>
# Each run: ctest over everything (OMP_NUM_THREADS=1 per case), the pass/fail list, and every .outb the run wrote.
# cmp: cases that pass on the pin and fail on a port tree (R6), .outb channel data against the pin (cmp_outb.py), and
# strict run 1 against strict run 2 on the omp tree (R7).
#SBATCH -o /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/gate.%x.%j.log
set -u
what=$1; P=$2
source /etc/profile.d/zz-dsai_lmod.sh
module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
B=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build
R=/weka/scratch/jhu/zli426/zzhan381/Transformation/OpenFAST-kokkos
PY=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin/python
export PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin:$PATH
export PYTHONDONTWRITEBYTECODE=1 OMP_NUM_THREADS=1 OMP_PROC_BIND=false
L=$R/deps/openfast/reg_tests/lib
hostname; lscpu | grep "Model name"; date; git -C $R rev-parse --short HEAD
run() {  # <tree> <label> <ctest -j> [env...]: full ctest, pass/fail list, the .outb files written
  local tree=$1 label=$2 j=$3; shift 3
  touch $OUT/stamp.$label
  ( cd $B/$tree && env "$@" ctest -j $j --timeout 5400 > $OUT/$label.ctest.log 2>&1 )
  grep -E "^ *[0-9]+/[0-9]+ Test +#" $OUT/$label.ctest.log | sed -E 's/^ *[0-9]+\/[0-9]+ Test +#[0-9]+: +([^ ]+) \.+ *(\**[A-Za-z]+).*/\1 \2/' | sort > $OUT/$label.status
  echo "=== $label ($tree; $*): $(grep -c ' Passed$' $OUT/$label.status) passed of $(wc -l < $OUT/$label.status); $(grep -E 'tests passed' $OUT/$label.ctest.log)"
  mkdir -p $OUT/$label; ( cd $B/$tree/reg_tests && find . -name "*.outb" -newer $OUT/stamp.$label -print0 | xargs -0 -I{} cp --parents {} $OUT/$label/ )
  echo "    $(find $OUT/$label -name '*.outb' | wc -l) .outb files; $(date +%T)"
}
case $what in
cpu)
  OUT=$B/gate-$P-cpu-$SLURM_JOB_ID; mkdir -p $OUT
  run $P-pin  pin         8
  run $P-off  off         8 OFK_MODE=strict
  run $P-omp  omp-strict  8 OFK_MODE=strict
  run $P-omp  omp-strict2 8 OFK_MODE=strict
  run $P-omp  omp-fast    8 OFK_MODE=fast
  run $P-fomp fomp-strict 8 OFK_MODE=strict
  ;;
gpu)
  export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH
  OUT=$B/gate-$P-gpu-$SLURM_JOB_ID; mkdir -p $OUT
  nvidia-smi -L
  run $P-cuda-h100 cuda-strict 4 OFK_MODE=strict
  run $P-cuda-h100 cuda-fast   4 OFK_MODE=fast
  ;;
cmp)
  C=$B/gate-$P-cpu-$3; G=$B/gate-$P-gpu-$4
  for d in $C/off $C/omp-strict $C/omp-strict2 $C/omp-fast $C/fomp-strict $G/cuda-strict $G/cuda-fast; do
    [ -f $d.status ] || { echo "=== $(basename $d): no run"; continue; }
    n=$(join $C/pin.status $d.status | awk '$2=="Passed" && $3!="Passed"' | wc -l)
    echo "=== R6 $(basename $d): cases that pass on the pin and do not pass here: $n"
    join $C/pin.status $d.status | awk '$2=="Passed" && $3!="Passed" {print "    " $1 " " $3}'
    join $C/pin.status $d.status | awk '$2!="Passed" && $3=="Passed" {print "    (passes here, not on the pin) " $1}'
  done
  echo "=== pin: cases that do not pass"; grep -v ' Passed$' $C/pin.status | sed 's/^/    /'
  echo "=== .outb channel data against the pin"
  $PY $R/tests/biotsavart-direct/cmp_outb.py $L $C/pin $C/off $C/omp-strict $C/omp-fast $C/fomp-strict $G/cuda-strict $G/cuda-fast > $C/cmp_vs_pin.txt 2>&1
  $PY - $C/cmp_vs_pin.txt <<'PYEOF'
import sys, collections
cols = ['off', 'omp-strict', 'omp-fast', 'fomp-strict', 'cuda-strict', 'cuda-fast']
c = [collections.Counter() for _ in cols]; n = 0
w = [(0.0, '') for _ in cols]
for l in open(sys.argv[1]):
    f = l.rstrip('\n').split('\t') if '\t' in l else l.split()
    if not f or not f[0].endswith('.outb'): continue
    n += 1
    for k in range(min(len(cols), len(f) - 1)):
        v = f[k + 1]
        if v.startswith('maxrel='): w[k] = max(w[k], (float(v[7:]), f[0]))
        c[k]['identical' if v.startswith('identical') else 'missing' if v.startswith('missing') else 'shape' if v.startswith('shape') else 'differs'] += 1
print(n, '.outb files of the pin run')
for k, name in enumerate(cols): print('   %-12s' % name, dict(c[k]), '; worst max-relative difference %.1e (%s)' % w[k] if w[k][1] else '')
PYEOF
  echo "    per file: $C/cmp_vs_pin.txt"
  echo "=== R7 .outb channel data, omp strict run 1 against run 2"
  $PY $R/tests/biotsavart-direct/cmp_outb.py $L $C/omp-strict $C/omp-strict2 | awk '{print $NF}' | sort | uniq -c
  ;;
esac
date

#!/bin/bash
# Unit ad-setup-linear: compare everything AD_Init returns (p, x, xd, z, OtherState, u, y, m, InitOut,
# InitInp, Interval/ErrStat/ErrMsg), packed field by field by the registry, pin vs overlay, per r-test case.
# Runs the pin twice and the overlay once; bytes where the two pin runs differ (uninitialised storage)
# are masked and counted (cmpmask.py). One verdict per case. The run directories have names of one
# length (pin1, pin2, ovr1): the pin leaves storage uninitialised whose bytes depend on the path length.
#   init_dump.sh <pin exe> <overlay exe> <work dir> <ad|of> case...
# (exes from relink.sh; ad = modules/aerodyn + aerodyn_driver, of = glue-codes/openfast + openfast)
set -u
PE=$1; OE=$2; W=$3; K=$4; shift 4
D=$(cd "$(dirname "$0")" && pwd); R=$(cd $D/../../.. && pwd); RT=$R/deps/openfast/reg_tests/r-test
if [ $K = ad ]; then src=$RT/modules/aerodyn; else src=$RT/glue-codes/openfast; fi
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OMP_NUM_THREADS=1 OFK_MODE=strict
# glibc fills every malloc with one byte pattern: storage the pin leaves uninitialised becomes reproducible.
export MALLOC_PERTURB_=${MALLOC_PERTURB_:-165}
one() {
  local n=$1
  for t in pin1 pin2 ovr1; do
    local d=$W/$t; mkdir -p $d
    for e in $src/*; do b=$(basename $e); [ "$b" = "$n" ] || [ -e $d/$b ] || ln -sfn $e $d/$b 2>/dev/null; done
    rm -rf $d/$n; cp -rL $src/$n $d/$n
    local exe=$PE; [ $t = ovr1 ] && exe=$OE
    ( cd $d/$n; if [ $K = ad ]; then $exe ad_driver.dvr; else $exe $n.fst; fi > dump_stdout.log 2>&1; echo $? > dump_rc )
  done
  local nf=0 nd=0 nctl=0 bad=""
  for f in $(cd $W/pin1/$n && ls adinit.*.bin 2>/dev/null); do
    nf=$((nf+1))
    [ -f $W/ovr1/$n/$f ] || { nd=$((nd+1)); bad="$bad missing:$f"; continue; }
    r=$(python3 $D/cmpmask.py $W/pin1/$n/$f $W/pin2/$n/$f $W/ovr1/$n/$f)
    set -- $r
    [ "$1" = 0 ] || { nd=$((nd+1)); bad="$bad $f($r)"; }
    [ "$2" = 0 ] || { nctl=$((nctl+1)); bad="$bad masked:${f#adinit.}:$2B"; }
  done
  local no=$(ls $W/ovr1/$n/adinit.*.bin 2>/dev/null | wc -l)
  local v=PASS; [ $nf -gt 0 ] && [ $nd = 0 ] && [ $no = $nf ] && [ "$(cat $W/ovr1/$n/dump_rc)" = "$(cat $W/pin1/$n/dump_rc)" ] || v=FAIL
  echo "init-dump $K:$n: $v ($nf dump files pin, $no overlay, $nd differ outside the pin-vs-pin mask, $nctl with a mask; bytes $(cat $W/pin1/$n/adinit.*.bin 2>/dev/null | wc -c); rc pin/ov $(cat $W/pin1/$n/dump_rc)/$(cat $W/ovr1/$n/dump_rc);${bad:- none})"
}
export -f one; export PE OE W K src D
printf '%s\n' "$@" | xargs -P ${OFK_P:-8} -I{} bash -c 'one {}'
n=$(git -C $RT status --porcelain --untracked-files=all | wc -l)
echo "r-test tree untouched: $([ $n = 0 ] && echo PASS || echo FAIL: $n entries)"

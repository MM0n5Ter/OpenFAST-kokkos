#!/bin/bash
# Unit ad-setup-linear, smoke + linearization gate: run r-test cases on a pin tree and an overlay tree
# with full-precision text output (ES25.16E3) and compare every output file byte for byte from line 8
# (.out) or with the date line masked (.sum/.lin/.ech). One verdict line per case.
#   tests/ad-setup-linear/smoke.sh <pin build> <overlay build> <work dir> [case ...]
# Cases: ad:<name> (modules/aerodyn, aerodyn_driver) or of:<name> (glue-codes/openfast, openfast).
# Env: OFK_P (parallel cases, default 8). The overlay run records the C++ routine call counts
# (AD_JOB2_TRACE) in <work>/ov/<modules/aerodyn or glue-codes/openfast>/<case>/job2_trace.json.
set -u
P=$1; O=$2; W=$3; shift 3
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test
CASES=("$@")
[ ${#CASES[@]} -eq 0 ] && CASES=(ad:ad_BAR_OLAF ad:ad_BAR_SineMotion_UA4_DBEMT3 of:MHK_RM1_Floating_MR)
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OMP_NUM_THREADS=1 OFK_MODE=strict
mkdir -p $W
prep() { # <tree tag> <kind> <name>
  # mirror the r-test layout (decks use ../../../glue-codes/... paths): <tag>/modules/aerodyn, <tag>/glue-codes/openfast
  local d sib
  for sib in modules/aerodyn glue-codes/openfast; do
    mkdir -p $W/$1/$sib
    for e in $RT/$sib/*; do b=$(basename $e); [ -e $W/$1/$sib/$b ] || ln -sfn $e $W/$1/$sib/$b 2>/dev/null; done
  done
  if [ $2 = ad ]; then src=$RT/modules/aerodyn; d=$W/$1/modules/aerodyn; else src=$RT/glue-codes/openfast; d=$W/$1/glue-codes/openfast; fi
  for e in $src/*; do b=$(basename $e); [ "$b" = "$3" ] || [ -e $d/$b ] || ln -sfn $e $d/$b 2>/dev/null; done
  rm -rf $d/$3; cp -rL $src/$3 $d/$3 2>/dev/null
  find $d/$3 -type f \( -name '*.out' -o -name '*.outb' -o -name '*.lin' -o -name '*.sum' -o -name '*.ech' \) -delete
  if [ $2 = ad ]; then
    sed -i -E 's/^ *"[^"]*" +OutFmt/"ES25.16E3"  OutFmt/; s/^ *[0-9] +OutFileFmt/1  OutFileFmt/' $d/$3/ad_driver.dvr
  else
    sed -i -E 's/^ *[0-9] +OutFileFmt/1   OutFileFmt/; s/^ *"[^"]*" +OutFmt/"ES25.16E3"   OutFmt/' $d/$3/$3.fst
  fi
}
run1() { # <kind:name>
  local k=${1%%:*} n=${1#*:}
  for t in pin ov; do
    prep $t $k $n
    local tree=$P; [ $t = ov ] && tree=$O
    local dd=$W/$t/modules/aerodyn; [ $k = of ] && dd=$W/$t/glue-codes/openfast
    ( cd $dd/$n
      if [ $t = ov ]; then export AD_JOB2_TRACE=$dd/$n/job2_trace.json; fi
      s=$(date +%s.%N)
      if [ $k = ad ]; then $tree/modules/aerodyn/aerodyn_driver ad_driver.dvr > stdout.log 2>&1
      else $tree/glue-codes/openfast/openfast $n.fst > stdout.log 2>&1; fi
      echo "$? $(echo "$(date +%s.%N) - $s" | python3 -c 'import sys;print(round(eval(sys.stdin.read()),1))')" > rc )
  done
  local sub=modules/aerodyn; [ $k = of ] && sub=glue-codes/openfast
  local PD=$W/pin/$sub/$n OD=$W/ov/$sub/$n
  local pr=$(cat $PD/rc) orc=$(cat $OD/rc) nf=0 nd=0 bad=""
  for f in $(cd $PD && find . -type f \( -name '*.out' -o -name '*.lin' -o -name '*.sum' -o -name '*.ech' \) -print | sort); do
    [ -f $PD/$f ] || continue
    nf=$((nf+1))
    if [ ! -f $OD/$f ]; then nd=$((nd+1)); bad="$bad missing:$f"; continue; fi
    case $f in
      *.out) a=$(tail -n +8 $PD/$f | md5sum); b=$(tail -n +8 $OD/$f | md5sum) ;;
      *) a=$(grep -v -E 'generated on|[0-9]{2}-[A-Za-z]{3}-[0-9]{4}' $PD/$f | md5sum)
         b=$(grep -v -E 'generated on|[0-9]{2}-[A-Za-z]{3}-[0-9]{4}' $OD/$f | md5sum) ;;
    esac
    [ "$a" = "$b" ] || { nd=$((nd+1)); bad="$bad $f"; }
  done
  local tr=$(python3 -c "import json,sys;d=json.load(open('$OD/job2_trace.json'));print(len(d),sum(d.values()))" 2>/dev/null || echo "0 0")
  local v=PASS; [ "${pr%% *}" = 0 ] && [ "${orc%% *}" = 0 ] && [ $nd = 0 ] && [ $nf -gt 0 ] || v=FAIL
  echo "smoke $1: $v (rc pin/ov ${pr%% *}/${orc%% *}; $nf files, $nd differ;${bad:- none}; C++ routines/calls $tr; wall pin ${pr#* }s ov ${orc#* }s)"
}
export -f prep run1; export P O W RT
printf '%s\n' "${CASES[@]}" | xargs -P ${OFK_P:-8} -I{} bash -c 'run1 {}'
n=$(git -C $RT status --porcelain --untracked-files=all | wc -l)
echo "r-test tree untouched: $([ $n = 0 ] && echo PASS || echo FAIL: $n entries)"

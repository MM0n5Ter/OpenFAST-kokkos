#!/bin/bash
# Unit 5 S2 (tower-influence), system-level A/B harness (adapted from tests/ad-wind/l0_adw.sh): aerodyn_driver and openfast on
# r-test cases with tower influence (some trimmed; clr = 5MW_OC4Semi_WSt_WavesWN writes B*N3Clrnc, i.e. TwrClrnc), each run three times in ONE binary: OFK_TWR=fortran (the pin's TwrInfl /
# TwrInflArray bodies), OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran (every pin code path of the overlay) and the default.
# Every output file must be byte-identical (tests/wake-wind/cmpdir.py, run date/time text masked), including the per-step
# dumps OFK_ADW_DUMP (DisturbedInflow, m%Inflow(1), BEMT_u after every AD_UpdateStates) and OFK_WW_DUMP (OLAF wake winds and
# the read V_wind slices). Then the tower-strike case (strike.sh). One verdict line per case; details in <work>/sys_twr.log.
#   tests/tower-influence/sys_twr.sh <build tree> <work dir> [case ...]
# Glue cases need <build tree>/reg_tests/glue-codes/openfast/5MW_Baseline with the DISCON controllers (or OFK_BASELINE).
set -u
KO=$1; W=$2; shift 2
ARGS=" $* "  # case arguments only (captured after the shift; before it, the tree and work dir made it never empty)
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test; H=$R/tests/wake-wind
AD=$KO/modules/aerodyn/aerodyn_driver; OF=$KO/glue-codes/openfast/openfast
LOG=$W/sys_twr.log; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast; : > $LOG
# r-test layout (ad_ cases read ../../../glue-codes/openfast/5MW_Baseline): $W/ad and $W/glue point into it
ln -sfn r/modules/aerodyn $W/ad; ln -sfn r/glue-codes/openfast $W/glue
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/ad/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/glue/; done
ln -sfn ${OFK_BASELINE:-$KO/reg_tests/glue-codes/openfast/5MW_Baseline} $W/glue/5MW_Baseline
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OFK_MODE=${OFK_SYS_MODE:-strict} OMP_NUM_THREADS=${OFK_THREADS:-1}  # overridable (Q6 re-run at 8 threads)
NP=${OFK_NP:-1}
tmax() { sed -i -E "0,/^( *)[0-9.eE+-]+( +TMax)/s//\1$2\2/" $1; grep -qE "^ *$2 +TMax" $1 || { echo "TMax edit failed in $1" >> $LOG; exit 3; }; }
# case -> "<kind> <r-test dir> <variant>"
declare -A C=(
 [combined]="ad ad_BAR_CombinedCases -"    [bem]="ad ad_BAR_SineMotion -"          [gs]="ad ad_5MW_GSPotent -"
 [mhkfix]="ad ad_MHK_RM1_Fixed -"          [mhkflt]="ad ad_MHK_RM1_Floating -"     [multi]="ad ad_MultipleHAWT -"
 [quad]="ad ad_QuadRotor_OLAF t2"          [olaf]="ad ad_BAR_OLAF t2"              [olafrf]="ad ad_BAR_OLAF_RegFunctionPart2 t2"
 [glue5mw]="glue 5MW_Land_DLL_WTurb t10"   [gluemhk]="glue MHK_RM1_Floating t10"   [sect]="glue AWT_YFix_WSt t10"
 [clr]="glue 5MW_OC4Semi_WSt_WavesWN t10")
build_case() {  # -> prints the case dir
  local c=$1; set -- ${C[$c]}; local k=$1 src=$2 var=$3 d=$W/$1/$c
  rm -rf $d; cp -rL $W/$k/$src $d
  local in; [ $k = ad ] && in=$(ls $d/*.dvr | head -1) || in=$d/$src.fst
  case $var in
    -) ;;
    t*) tmax $in ${var#t};;
    grid3d) python3 -I $H/mkbts.py $d/grid.bts
            sed -i -E 's/^( *)0( +CompInflow)/\11\2/' $in
            sed -i -E 's/^1( +WindType)/3\1/; s/^"NA"( +Filename_BTS)/"grid.bts"\1/' $d/OpenFAST_BAR_00_InflowFile.dat
            grep -qE '^3 +WindType' $d/OpenFAST_BAR_00_InflowFile.dat || { echo "grid3d edit failed" >> $LOG; exit 3; };;
  esac
  echo $d
}
run() {  # run <case dir> <tag> [env...]
  local d=$1 t=$2; shift 2; local o=$d.$t exe in
  case ${C[$(basename $d)]} in ad*) exe=$AD; in=$(cd $d && ls *.dvr | head -1);; *) exe=$OF; in=$(set -- ${C[$(basename $d)]}; [ -f $d/$2.fst ] && echo $2.fst || echo "-steadystate $2.drv");; esac
  rm -rf $o; cp -r $d $o; touch $o/.start
  ( cd $o && env "$@" OFK_ADW_DUMP=$o/adw.dump OFK_WW_DUMP=$o/ww.dump "$exe" $in > stdout.log 2>&1; echo $? > rc )
}
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
CASES=${*:-combined bem gs mhkfix mhkflt multi quad olaf olafrf glue5mw gluemhk sect clr}
CASES=${CASES/strike/}
for c in $CASES; do [ -n "${C[$c]:-}" ] || { echo "unknown case $c"; exit 2; }; build_case $c > /dev/null; done
for c in $CASES; do
  set -- ${C[$c]}; d=$W/$1/$c
  throttle; run $d ref1 OFK_TWR=fortran & throttle; run $d ref2 OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran & throttle; run $d twr &
done
wait
rc=0
for c in $CASES; do
  set -- ${C[$c]}; A=$W/$1/$c.ref1; B=$W/$1/$c.ref2; D=$W/$1/$c.twr
  echo "=== $c" >> $LOG
  read n2 b2 m2 < <(python3 -I $H/cmpdir.py $A $D --log $LOG)
  db=$(stat -c %s $A/adw.dump 2>/dev/null || echo 0); wb=$(stat -c %s $A/ww.dump 2>/dev/null || echo 0)
  # all pin paths: OFK_ADW=fortran / OFK_WW=fortran fill m%Inflow slots that no caller reads (S1, 4b), which the adw dump
  # records, so that dump is left out of this comparison only
  # S1 second item (b): OFK_ADW=fortran also fills the NW/FW part of m%Inflow(2)%InflowWakeVel, which nothing reads
  # (poison proof, tests/ad-wind/unit.md) and which the ww dump records: the ww dump is left out here too
  # (tests/ad-wind/wwdump_diff.py: all differing floats lie in that part)
  for x in adw ww; do mv $D/$x.dump $D.$x.dump 2>/dev/null; mv $B/$x.dump $B.$x.dump 2>/dev/null; done
  read n1 b1 m1 < <(python3 -I $H/cmpdir.py $D $B --log $LOG)
  for x in adw ww; do mv $D.$x.dump $D/$x.dump 2>/dev/null; done  # put the default run's dump back (R7 compares the .twr dirs, dump included)
  nb=$(find $A -name '*.outb' -newer $A/.start | wc -l)
  r="$(cat $A/rc)/$(cat $B/rc)/$(cat $D/rc)"
  if [ "$r" = "0/0/0" ] && [ $b1 = 0 ] && [ $b2 = 0 ] && [ $db -gt 0 ]; then v=PASS; else v=FAIL; rc=1; fi
  echo "SYS $c: $v (rc $r; OFK_TWR=fortran vs default $b2 diff of $n2 files ($m2 equal after date mask); all-pin-paths vs default $b1 diff of $n1 (adw and ww dumps excluded); $nb outb; adw dump $db B, ww dump $wb B)"
done
if [ "$ARGS" = "  " ] || [[ "$ARGS" == *" strike "* ]]; then
  bash $R/tests/tower-influence/strike.sh $KO $W/strike > $W/strike.verdict 2>&1; sed 's/^/SYS /' $W/strike.verdict
  if grep -q "rc kernel 1 fortran 1; 'Tower strike' lines 2 / 2" $W/strike.verdict && grep -q 'SAME (fortran vs fortran: SAME); outputs kernel vs fortran: [0-9]* 0 ' $W/strike.verdict; then
    echo "SYS strike: PASS (both abort with the same message and outputs)"; else echo "SYS strike: FAIL"; rc=1; fi
fi
exit $rc

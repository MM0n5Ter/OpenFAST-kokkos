#!/bin/bash
# Unit 5 S3 (gs-influence), system-level A/B harness (adapted from tests/tower-influence/sys_twr.sh): aerodyn_driver and
# openfast on every r-test case with a general support structure, plus constructed variants, each run three times in ONE
# binary: OFK_GS=fortran (the pin's GSInfl / ADGS_CalcOutput bodies), OFK_GS=fortran OFK_TWR=fortran OFK_WW=fortran
# OFK_ADW=fortran (every pin code path of the overlay) and the default. Every output file must be byte-identical
# (tests/wake-wind/cmpdir.py, run date/time text masked), including the per-step dumps OFK_ADW_DUMP (DisturbedInflow,
# m%Inflow(1), BEMT_u after every AD_UpdateStates) and OFK_WW_DUMP. Then the GS-strike case (strike_gs.sh).
# Cases:
#   gspot   ad_5MW_GSPotent as shipped (GSPotent 1, 1 member)
#   gsshad  ad_AWT_GSShadow as shipped (GSShadow 1, 1 member, downwind rotor)
#   gsmix   ad_5MW_GSPotent with GSPotent 2, GSShadow 2, GSAero True, 3 members sharing joints (member 3 reversed),
#           TwrPotent 1 on a half-diameter tower (the pin writes BNClrnc only with tower influence on), blade-node
#           clearance outputs B{1,2,3}N{1,2,3}Clrnc (= min(TwrClrnc, GSClrnc)), TMax 10
#   awtmix  ad_AWT_GSShadow with GSPotent 1, GSShadow 2, GSAero True, the same tower and clearance outputs, TMax 10
#   quad    5MW_Land_QuadRotor_DLL_WSt_OLAF (openfast; 12 GS members, GSPotent 1, GSAero True: GSLoad reaches SubDyn), TMax 2
#   combined ad_BAR_CombinedCases (no GS: the switch must not change a case without one)
#   tests/gs-influence/sys_gs.sh <build tree> <work dir> [case ...]   (no case: all + strike)
# Glue cases need <build tree>/reg_tests/glue-codes/openfast/5MW_Baseline with the DISCON controllers (or OFK_BASELINE).
set -u
KO=$1; W=$2; shift 2
ARGS=" $* "  # case arguments only (captured after the shift)
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test; H=$R/tests/wake-wind
AD=$KO/modules/aerodyn/aerodyn_driver; OF=$KO/glue-codes/openfast/openfast
LOG=$W/sys_gs.log; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast; : > $LOG
ln -sfn r/modules/aerodyn $W/ad; ln -sfn r/glue-codes/openfast $W/glue
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/ad/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/glue/; done
ln -sfn ${OFK_BASELINE:-$KO/reg_tests/glue-codes/openfast/5MW_Baseline} $W/glue/5MW_Baseline
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OFK_MODE=${OFK_SYS_MODE:-strict} OMP_NUM_THREADS=${OFK_THREADS:-1}
NP=${OFK_NP:-1}
tmax() { sed -i -E "0,/^( *)[0-9.eE+-]+( +TMax)/s//\1$2\2/" $1; grep -qE "^ *$2 +TMax" $1 || { echo "TMax edit failed in $1" >> $LOG; exit 3; }; }
declare -A C=(
 [gspot]="ad ad_5MW_GSPotent -"   [gsshad]="ad ad_AWT_GSShadow -"   [gsmix]="ad ad_5MW_GSPotent mix5mw"
 [awtmix]="ad ad_AWT_GSShadow mixawt"  [quad]="glue 5MW_Land_QuadRotor_DLL_WSt_OLAF t2"  [combined]="ad ad_BAR_CombinedCases -")
variant() {  # variant <AeroDyn.dat> <mix5mw|mixawt>
  python3 -I - "$1" "$2" <<'EOF' || { echo "variant edit failed in $1" >> $LOG; exit 3; }
import sys
f, v = sys.argv[1], sys.argv[2]
L = open(f).read().split('\n')
def idx(key): return [k for k, l in enumerate(L) if key in l.split()[1:5] and not l.startswith('=')][0]
def setv(key, val): k = idx(key); L[k] = val.ljust(23) + L[k][L[k].index(' ' + key + ' ') + 1:]
sw = {'mix5mw': ('2', '2', 'True'), 'mixawt': ('1', '2', 'True')}[v]
setv('GSPotent', sw[0]); setv('GSShadow', sw[1]); setv('GSAero', sw[2])
if v == 'mix5mw':   # joint 3 beside the tower, downwind of the rotor plane; members 2 (2->3) and 3 (3->1, shares both joints)
    k = idx('NumGSJoints'); n = int(L[k].split()[0]); L[k] = L[k].replace(str(n), str(n + 1), 1)
    L.insert(k + 3 + n, '3              0.0000000E+00  3.0000000E+01  4.0000000E+01')
    k = idx('NumGSMembers'); n = int(L[k].split()[0]); L[k] = L[k].replace(str(n), str(n + 2), 1)
    L.insert(k + 3 + n, '2              2            3           3.0000000E+00 2.0000000E+00 1.2000000E+00 0.8000000E+00 1.5000000E-01 1.0000000E-01 7.0000000E+00')
    L.insert(k + 4 + n, '3              3            1           2.0000000E+00 4.0000000E+00 0.9000000E+00 1.1000000E+00 1.0000000E-01 2.0000000E-01 9.0000000E+00')
# the pin outputs BNClrnc only with tower influence on (AeroDyn_IO.f90:2350): TwrPotent 1 on a tower of half the
# diameter, so that the reported min(TwrClrnc, GSClrnc) is the GS clearance where member 1 overlaps the tower
setv('TwrPotent', '1')
k = idx('NumTwrNds'); n = int(L[k].split()[0])
for r in range(k + 3, k + 3 + n):
    c = L[r].split(); c[1] = repr(float(c[1]) * 0.5); L[r] = '  '.join(c)
setv('NBlOuts', '3')
if v == 'mixawt': setv('BlOutNd', '1, 6, 12')   # AWT blades have 12 nodes
k = [k for k, l in enumerate(L) if 'OutList' in l and 'next line' in l][0]
nb = 3 if v == 'mix5mw' else 2
L[k + 1:k + 1] = [f'"B{b}N{n}Clrnc"' for b in range(1, nb + 1) for n in (1, 2, 3)]
open(f, 'w').write('\n'.join(L))
EOF
}
build_case() {
  local c=$1; set -- ${C[$c]}; local k=$1 src=$2 var=$3 d=$W/$1/$c
  rm -rf $d; cp -rL $W/$k/$src $d; rm -f $d/*.outb
  local in; [ $k = ad ] && in=$d/ad_driver.dvr || in=$d/$src.fst
  case $var in
    -) ;;
    t*) tmax $in ${var#t};;
    mix*) variant $d/AeroDyn.dat $var; tmax $in 10;;
  esac
  echo $d
}
run() {  # run <case dir> <tag> [env...]
  local d=$1 t=$2; shift 2; local o=$d.$t exe in
  case ${C[$(basename $d)]} in ad*) exe=$AD; in=ad_driver.dvr;; *) exe=$OF; in=$(set -- ${C[$(basename $d)]}; echo $2.fst);; esac
  rm -rf $o; cp -r $d $o; touch $o/.start
  ( cd $o && env "$@" OFK_ADW_DUMP=$o/adw.dump OFK_WW_DUMP=$o/ww.dump "$exe" $in > stdout.log 2>&1; echo $? > rc )
}
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
CASES=${*:-gspot gsshad gsmix awtmix quad combined}
CASES=${CASES/strike/}
for c in $CASES; do [ -n "${C[$c]:-}" ] || { echo "unknown case $c"; exit 2; }; build_case $c > /dev/null; done
for c in $CASES; do
  set -- ${C[$c]}; d=$W/$1/$c
  throttle; run $d ref1 OFK_GS=fortran & throttle; run $d ref2 OFK_GS=fortran OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran & throttle; run $d gs &
done
wait
rc=0
for c in $CASES; do
  set -- ${C[$c]}; A=$W/$1/$c.ref1; B=$W/$1/$c.ref2; D=$W/$1/$c.gs
  echo "=== $c" >> $LOG
  read n2 b2 m2 < <(python3 -I $H/cmpdir.py $A $D --log $LOG)
  db=$(stat -c %s $A/adw.dump 2>/dev/null || echo 0)
  # all pin paths: OFK_ADW=fortran / OFK_WW=fortran fill m%Inflow slots that no caller reads (S1, 4b), which the adw dump
  # records, so that dump is left out of this comparison only
  # S1 second item (b): OFK_ADW=fortran also fills the NW/FW part of m%Inflow(2)%InflowWakeVel, which nothing reads
  # (poison proof, tests/ad-wind/unit.md) and which the ww dump records: the ww dump is left out here too
  # (tests/ad-wind/wwdump_diff.py: all differing floats lie in that part)
  for x in adw ww; do mv $D/$x.dump $D.$x.dump 2>/dev/null; mv $B/$x.dump $B.$x.dump 2>/dev/null; done
  read n1 b1 m1 < <(python3 -I $H/cmpdir.py $D $B --log $LOG)
  for x in adw ww; do mv $D.$x.dump $D/$x.dump 2>/dev/null; done
  nb=$(find $A -name '*.out*' -newer $A/.start | wc -l)
  gsk=$(grep -c '^\[ofk_gs\]' $D/stdout.log)
  r="$(cat $A/rc)/$(cat $B/rc)/$(cat $D/rc)"
  if [ "$r" = "0/0/0" ] && [ $b1 = 0 ] && [ $b2 = 0 ] && [ $db -gt 0 ]; then v=PASS; else v=FAIL; rc=1; fi
  echo "SYS $c: $v (rc $r; OFK_GS=fortran vs default $b2 diff of $n2 files ($m2 equal after date mask); all-pin-paths vs default $b1 diff of $n1 (adw and ww dumps excluded); $nb out files; adw dump $db B; [ofk_gs] banner lines in default $gsk)"
done
if [ "$ARGS" = "  " ] || [[ "$ARGS" == *" strike "* ]]; then
  bash $R/tests/gs-influence/strike_gs.sh $KO $W/strike > $W/strike.verdict 2>&1; sed 's/^/SYS /' $W/strike.verdict
  if grep -q "rc kernel 1 fortran 1; 'Generalized support structure strike' lines 2 / 2" $W/strike.verdict && grep -q 'SAME (fortran vs fortran: SAME); outputs kernel vs fortran: [0-9]* 0 ' $W/strike.verdict; then
    echo "SYS strike: PASS (both abort with the same message and outputs)"; else echo "SYS strike: FAIL"; rc=1; fi
fi
exit $rc

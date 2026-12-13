#!/bin/bash
# Unit 5 S4 (bemt-inputs), system-level A/B harness (adapted from tests/gs-influence/sys_gs.sh): aerodyn_driver and
# openfast on r-test cases that reach the shimmed routines (StorePitchAndAzimuth, the three orientation routines,
# TwistToeCant_FromLocalPolar, SetSectAvgInflow, and since K3/K4 DiskAvgValues and SetInputsForBEMT), plus constructed
# variants, each run three times in ONE binary: OFK_BI=fortran (the pin's bodies), OFK_BI=fortran OFK_GS=fortran
# OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran OFK_MHK=fortran OFK_RO=fortran (every pin code path of the overlay) and
# the default. Every output file must be byte-identical
# (tests/wake-wind/cmpdir.py, run date/time text masked), including the per-step dumps OFK_ADW_DUMP (DisturbedInflow,
# m%Inflow(1), BEMT_u: theta/toe/cant/psi_s... after every AD_UpdateStates) and OFK_WW_DUMP.
# Cases (routine reached; FlowField type of SetSectAvgInflow):
#   awt       AWT_YFix_WSt as shipped (openfast): NSPT; SectAvg on a Uniform field + TwrShadow (the only SectAvg r-test)
#   awtsa     ad_AWT_GSShadow + SectAvg, 7 points over [-45, 30] deg, TwrPotent 1 + TwrShadow 2 (steady wind: Uniform)
#   mhk       ad_MHK_RM1_Fixed as shipped: NSPT, MHK, TurbSim (Grid3D)
#   mhksa     ad_MHK_RM1_Fixed + SectAvg (MHK PosOffset, Grid3D, TwrPotent 1), TMax 20
#   mhkpolar  ad_MHK_RM1_Fixed + BEM_Mod 2 (AeroProjMod polar: Rel2Hub + TwistToeCant), TMax 20
#   wturbsa   5MW_Land_DLL_WTurb + SectAvg, 3 points (openfast; Grid3D, TwrPotent 1), TMax 5
#   kite      ad_Kite_OLAF (HAWTprojection False: LiftingLine; OLAF)
#   vawt      ad_VerticalAxis_OLAF (LiftingLine; OLAF)
#   b1n2      ad_B1n2_OLAF (NSPT through SetInputsForFVW)
#   quad      5MW_Land_QuadRotor_DLL_WSt_OLAF (openfast; BEM_Mod 2 polar, OLAF, 4 rotors), TMax 2
#   combined  ad_BAR_CombinedCases (NSPT, combined cases)
#   mhkll     ad_MHK_RM1_Fixed + driver ProjMod(1) = 3 (AeroProjMod LiftingLine through BEMT), TMax 20
#   mhkskew   ad_MHK_RM1_Fixed + Skew_Mod -1 (orthogonal projection of the disturbed inflow), TMax 20
#   mhksa0    ad_MHK_RM1_Fixed + SectAvg + driver CompSeaSt 0 (MHK PosOffset on the batched IfW path, Q6), TMax 20
#   lin       5MW_Land_Linear_Aero as shipped (openfast; linearization: SetInputs on perturbed inputs, .lin files)
#   tests/bemt-inputs/sys_bi.sh <build tree> <work dir> [case ...]   (no case: all)
# Glue cases need <build tree>/reg_tests/glue-codes/openfast/5MW_Baseline with the DISCON controllers (or OFK_BASELINE).
set -u
KO=$1; W=$2; shift 2
R=${OFK_REPO:-$(cd "$(dirname "$0")/../.." && pwd)}; RT=$R/deps/openfast/reg_tests/r-test; H=$R/tests/wake-wind
AD=$KO/modules/aerodyn/aerodyn_driver; OF=$KO/glue-codes/openfast/openfast
LOG=$W/sys_bi.log; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast; : > $LOG
ln -sfn r/modules/aerodyn $W/ad; ln -sfn r/glue-codes/openfast $W/glue
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/ad/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/glue/; done
ln -sfn ${OFK_BASELINE:-$KO/reg_tests/glue-codes/openfast/5MW_Baseline} $W/glue/5MW_Baseline
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OFK_MODE=${OFK_SYS_MODE:-strict} OMP_NUM_THREADS=${OFK_THREADS:-1}
NP=${OFK_NP:-1}
tmax() { sed -i -E "0,/^( *)[0-9.eE+-]+( +TMax)/s//\1$2\2/" $1; grep -qE "^ *$2 +TMax" $1 || { echo "TMax edit failed in $1" >> $LOG; exit 3; }; }
# case: kind src variant AeroDyn-file TMax(- = as shipped)
declare -A C=(
 [awt]="glue AWT_YFix_WSt - - -"                        [awtsa]="ad ad_AWT_GSShadow sa7 AeroDyn.dat -"
 [mhk]="ad ad_MHK_RM1_Fixed - - -"                      [mhksa]="ad ad_MHK_RM1_Fixed sa MHK_RM1_Fixed_AeroDyn.dat 20"
 [mhkpolar]="ad ad_MHK_RM1_Fixed polar MHK_RM1_Fixed_AeroDyn.dat 20"
 [wturbsa]="glue 5MW_Land_DLL_WTurb sa3 NRELOffshrBsline5MW_Onshore_AeroDyn.dat 5"
 [kite]="ad ad_Kite_OLAF - - -"  [vawt]="ad ad_VerticalAxis_OLAF - - -"  [b1n2]="ad ad_B1n2_OLAF - - -"
 [quad]="glue 5MW_Land_QuadRotor_DLL_WSt_OLAF - - 2"   [combined]="ad ad_BAR_CombinedCases - - -"
 [mhkll]="ad ad_MHK_RM1_Fixed ll MHK_RM1_Fixed_AeroDyn.dat 20"  [mhkskew]="ad ad_MHK_RM1_Fixed skew MHK_RM1_Fixed_AeroDyn.dat 20"
 [mhksa0]="ad ad_MHK_RM1_Fixed sa0 MHK_RM1_Fixed_AeroDyn.dat 20"  [lin]="glue 5MW_Land_Linear_Aero - - -")
variant() {  # variant <AeroDyn.dat> <sa|sa0|sa3|sa7|polar|ll|skew> <driver .dvr>
  python3 -I - "$1" "$2" "$3" <<'EOF' || { echo "variant edit failed in $1" >> $LOG; exit 3; }
import sys
f, v, dvr = sys.argv[1], sys.argv[2], sys.argv[3]
if v in ('ll', 'sa0'):   # driver-file edits
    D = open(dvr).read().split('\n')
    if v == 'll':        # optional ProjMod(1) line, read just before BasicHAWTFormat(1) (AeroDyn_Driver_Subs.f90:1070)
        k = [i for i, l in enumerate(D) if 'BasicHAWTFormat(1)' in l][0]
        D.insert(k, '3               ProjMod(1)             - Projection mode {3 = lifting line} (OpenFAST-kokkos sys_bi.sh)')
    else:
        k = [i for i, l in enumerate(D) if 'CompSeaSt' in l.split()[1:3]][0]
        D[k] = '0'.ljust(16) + D[k][D[k].index('CompSeaSt'):]
    open(dvr, 'w').write('\n'.join(D))
L = open(f).read().split('\n')
def idx(key): return [k for k, l in enumerate(L) if key in l.split()[1:5] and not l.startswith('=')][0]
def setv(key, val): k = idx(key); L[k] = val.ljust(23) + L[k][L[k].index(' ' + key + ' ') + 1:]
if v == 'skew': setv('Skew_Mod', '-1')
if v.startswith('sa'):
    setv('SectAvg', 'True')
    if v == 'sa3': setv('SectAvgNPoints', '3')
    if v == 'sa7':
        setv('SectAvgNPoints', '7'); setv('SectAvgPsiBwd', '-45'); setv('SectAvgPsiFwd', '30')
        setv('TwrPotent', '1'); setv('TwrShadow', '2')
if v == 'polar': setv('BEM_Mod', '2')
open(f, 'w').write('\n'.join(L))
EOF
}
build_case() {
  local c=$1; set -- ${C[$c]}; local k=$1 src=$2 var=$3 adf=$4 tm=$5 d=$W/$1/$c
  rm -rf $d; cp -rL $W/$k/$src $d; rm -f $d/*.outb
  local in; [ $k = ad ] && in=$d/ad_driver.dvr || in=$d/$src.fst
  [ $var = - ] || variant $d/$adf $var $d/ad_driver.dvr
  [ $tm = - ] || tmax $in $tm
  echo $d
}
run() {  # run <case dir> <tag> [env...]
  local d=$1 t=$2; shift 2; local o=$d.$t exe in
  case ${C[$(basename $d)]} in ad*) exe=$AD; in=ad_driver.dvr;; *) exe=$OF; in=$(set -- ${C[$(basename $d)]}; echo $2.fst);; esac
  rm -rf $o; cp -r $d $o; touch $o/.start
  ( cd $o && env "$@" OFK_ADW_DUMP=$o/adw.dump OFK_WW_DUMP=$o/ww.dump "$exe" $in > stdout.log 2>&1; echo $? > rc )
}
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
CASES=${*:-awt awtsa mhk mhksa mhkpolar wturbsa kite vawt b1n2 quad combined mhkll mhkskew mhksa0 lin}
for c in $CASES; do [ -n "${C[$c]:-}" ] || { echo "unknown case $c"; exit 2; }; build_case $c > /dev/null; done
for c in $CASES; do
  set -- ${C[$c]}; d=$W/$1/$c
  throttle; run $d ref1 OFK_BI=fortran & throttle; run $d ref2 OFK_BI=fortran OFK_GS=fortran OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran OFK_MHK=fortran OFK_RO=fortran & throttle; run $d bi &
done
wait
rc=0
for c in $CASES; do
  set -- ${C[$c]}; A=$W/$1/$c.ref1; B=$W/$1/$c.ref2; D=$W/$1/$c.bi
  echo "=== $c" >> $LOG
  read n2 b2 m2 < <(python3 -I $H/cmpdir.py $A $D --log $LOG)
  db=$(stat -c %s $A/adw.dump 2>/dev/null || echo 0)
  # all pin paths: OFK_ADW=fortran / OFK_WW=fortran fill m%Inflow slots that no caller reads (S1, 4b), which the adw dump
  # records, so that dump is left out of this comparison only (as sys_gs.sh)
  # S1 second item (b): OFK_ADW=fortran also fills the NW/FW part of m%Inflow(2)%InflowWakeVel, which nothing reads
  # (poison proof, tests/ad-wind/unit.md) and which the ww dump records: the ww dump is left out here too
  # (tests/ad-wind/wwdump_diff.py: all differing floats lie in that part)
  for x in adw ww; do mv $D/$x.dump $D.$x.dump 2>/dev/null; mv $B/$x.dump $B.$x.dump 2>/dev/null; done
  read n1 b1 m1 < <(python3 -I $H/cmpdir.py $D $B --log $LOG)
  for x in adw ww; do mv $D.$x.dump $D/$x.dump 2>/dev/null; done
  nb=$(find $A -name '*.out*' -newer $A/.start | wc -l)
  bik=$(grep -c '^\[ofk_bi\]' $D/stdout.log); bir=$(grep -c '^\[ofk_bi\]' $A/stdout.log)
  r="$(cat $A/rc)/$(cat $B/rc)/$(cat $D/rc)"
  if [ "$r" = "0/0/0" ] && [ $b1 = 0 ] && [ $b2 = 0 ] && [ $db -gt 0 ] && [ $nb -gt 0 ] && [ $bik -ge 1 ] && [ $bir = 0 ]; then v=PASS; else v=FAIL; rc=1; fi
  echo "SYS $c: $v (rc $r; OFK_BI=fortran vs default $b2 diff of $n2 files ($m2 equal after date mask); all-pin-paths vs default $b1 diff of $n1 (adw and ww dumps excluded); $nb out files; adw dump $db B; [ofk_bi] banner lines default $bik, OFK_BI=fortran $bir)"
done
exit $rc

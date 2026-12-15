#!/bin/bash
# Unit 5 S6 (mhk-loads) and S5 (rotor-outputs), system-level A/B harness (adapted from tests/bemt-inputs/sys_bi.sh):
# aerodyn_driver and openfast on cases that the R6 ctest set does not cover, or covers without the error paths, each run
# four times in ONE binary: OFK_MHK=fortran, OFK_RO=fortran, every pin path of the overlay (OFK_MHK OFK_RO OFK_BI OFK_GS
# OFK_TWR OFK_WW OFK_ADW = fortran) and the default. Every file of the run directory, stdout included (screen messages:
# cavitation warnings, fatal errors), must be byte-identical between the default and each of the three
# (tests/wake-wind/cmpdir.py, run date/time masked); the exit codes must agree; for the error cases the expected message
# must be printed (same count) on all four paths.
# Cases (routines reached):
#   admhk      ad_MHK_RM1_Fixed as shipped: buoyancy, added mass, BEMT outputs (BEM_Mod 1), tower drag, CavitCheck
#   admhkflt   ad_MHK_RM1_Floating as shipped (MHK 2)
#   mhkpolar   ad_MHK_RM1_Fixed + BEM_Mod 2 (SetOutputsFromBEMT's 3D branch), TMax 20
#   mhkcav0    ad_MHK_RM1_Fixed without SeaState, steady zero current, rotor at rest: Vrel = 0, RotCavtCrit's fatal error, TMax 5
#   mhkseabed  ad_MHK_RM1_Fixed without SeaState, WtrDpth 25: the blades below the seabed, RotCalcBuoyantLoads' fatal error, TMax 5
#   nacdrag    5MW_Land_DLL_WTurb_wNacDrag (openfast): nacelle drag, tower drag, TMax 10
#   tailfin    Tailfin_FreeYaw1DOF_PolarBased (openfast): TFin_CalcOutput (Fortran) after the ported routines
#   quad       5MW_Land_QuadRotor_DLL_WSt_OLAF (openfast): 4 rotors, OLAF (SetOutputsFromFVW, real FVW_AeroOuts/AFI), TMax 2
#   kite       ad_Kite_OLAF (OLAF, several rotors)
#   mhkcavwarn ad_MHK_RM1_Fixed without SeaState, Pvap 290000 Pa: cavitation warnings at every node (WrScr order), TMax 5
#   mhkfix     MHK_RM1_Fixed (openfast; loads fed back to ElastoDyn), TMax 10;  mhkflt  MHK_RM1_Floating (openfast, MHK 2)
# OFK_SYS_FULLPREC=1: every case writes text output with OutFmt ES25.16E3 (the shipped ES15.8E2 / G0 text and the
# compressed .outb hide last-bit changes of a load that feeds nothing; used by the system mutations).
#   tests/mhk-loads/sys_mhk_ro.sh <build tree> <work dir> [case ...]   (no case: all)
# Glue cases need <build tree>/reg_tests/glue-codes/openfast/5MW_Baseline with the DISCON controllers (or OFK_BASELINE).
set -u
KO=$1; W=$2; shift 2
R=${OFK_REPO:-$(cd "$(dirname "$0")/../.." && pwd)}; RT=$R/deps/openfast/reg_tests/r-test; H=$R/tests/wake-wind
AD=$KO/modules/aerodyn/aerodyn_driver; OF=$KO/glue-codes/openfast/openfast
LOG=$W/sys_mhk_ro.log; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast; : > $LOG
ln -sfn r/modules/aerodyn $W/ad; ln -sfn r/glue-codes/openfast $W/glue
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/ad/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/glue/; done
ln -sfn ${OFK_BASELINE:-$KO/reg_tests/glue-codes/openfast/5MW_Baseline} $W/glue/5MW_Baseline
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OFK_MODE=${OFK_SYS_MODE:-strict} OMP_NUM_THREADS=${OFK_THREADS:-1}
NP=${OFK_NP:-1}
tmax() { sed -i -E "0,/^( *)[0-9.eE+-]+( +TMax)/s//\1$2\2/" $1; grep -qE "^ *$2 +TMax" $1 || { echo "TMax edit failed in $1" >> $LOG; exit 3; }; }
# case: kind src variant edited-file TMax(- = as shipped) expected-message(- = none)
declare -A C=(
 [admhk]="ad ad_MHK_RM1_Fixed - - - -"   [admhkflt]="ad ad_MHK_RM1_Floating - - - -"
 [mhkpolar]="ad ad_MHK_RM1_Fixed polar MHK_RM1_Fixed_AeroDyn.dat 20 -"
 [mhkcav0]="ad ad_MHK_RM1_Fixed cav0 ad_driver.dvr 5 Vrel_cannot_be_zero"
 [mhkseabed]="ad ad_MHK_RM1_Fixed seabed ad_driver.dvr 5 cannot_go_beneath_the_seabed"
 [nacdrag]="glue 5MW_Land_DLL_WTurb_wNacDrag - - 10 -"  [tailfin]="glue Tailfin_FreeYaw1DOF_PolarBased - - - -"
 [quad]="glue 5MW_Land_QuadRotor_DLL_WSt_OLAF - - 2 -"  [kite]="ad ad_Kite_OLAF - - - -"
 [mhkcavwarn]="ad ad_MHK_RM1_Fixed cavwarn ad_driver.dvr 5 Cavitation_occurred"
 [mhkfix]="glue MHK_RM1_Fixed - - 10 -"  [mhkflt]="glue MHK_RM1_Floating - - - -")
variant() {  # variant <file> <polar|cav0|seabed|cavwarn|fullprec>
  python3 -I - "$1" "$2" <<'EOF' || { echo "variant edit failed in $1" >> $LOG; exit 3; }
import sys
f, v = sys.argv[1], sys.argv[2]
L = open(f).read().split('\n')
def idx(key): return [k for k, l in enumerate(L) if key in l.split()[1:5] and not l.startswith('=')][0]
def setv(key, val): k = idx(key); L[k] = val.ljust(23) + L[k][L[k].index(' ' + key + ' ') + 1:]
if v == 'polar': setv('BEM_Mod', '2')
if v == 'cav0': setv('CompSeaSt', '0'); setv('CompInflow', '0'); setv('HWindSpeed', '0'); setv('RotSpeed(1)', '0')
if v == 'seabed': setv('CompSeaSt', '0'); setv('WtrDpth', '25')
if v == 'cavwarn': setv('CompSeaSt', '0'); setv('Pvap', '290000')
if v == 'fullprec': setv('OutFileFmt', '1'); setv('OutFmt', '"ES25.16E3"')
open(f, 'w').write('\n'.join(L))
EOF
}
build_case() {
  local c=$1; set -- ${C[$c]}; local k=$1 src=$2 var=$3 f=$4 tm=$5 d=$W/$1/$c
  rm -rf $d; cp -rL $W/$k/$src $d; rm -f $d/*.outb
  local in; [ $k = ad ] && in=$d/ad_driver.dvr || in=$d/$src.fst
  [ $var = - ] || variant $d/$f $var
  [ $tm = - ] || tmax $in $tm
  [ "${OFK_SYS_FULLPREC:-0}" = 1 ] && variant $in fullprec
  return 0
}
run() {  # run <case dir> <tag> [env...]
  local d=$1 t=$2; shift 2; local o=$d.$t exe in
  case ${C[$(basename $d)]} in ad*) exe=$AD; in=ad_driver.dvr;; *) exe=$OF; in=$(set -- ${C[$(basename $d)]}; echo $2.fst);; esac
  rm -rf $o; cp -r $d $o; touch $o/.start
  ( cd $o && env "$@" "$exe" $in > stdout.log 2>&1; echo $? > rc )
}
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
ALL="OFK_MHK=fortran OFK_RO=fortran OFK_BI=fortran OFK_GS=fortran OFK_TWR=fortran OFK_WW=fortran OFK_ADW=fortran"
CASES=${*:-admhk admhkflt mhkpolar mhkcav0 mhkseabed mhkcavwarn mhkfix mhkflt nacdrag tailfin quad kite}
for c in $CASES; do [ -n "${C[$c]:-}" ] || { echo "unknown case $c"; exit 2; }; build_case $c; done
for c in $CASES; do
  set -- ${C[$c]}; d=$W/$1/$c
  throttle; run $d fmhk OFK_MHK=fortran & throttle; run $d fro OFK_RO=fortran & throttle; run $d fall $ALL & throttle; run $d new &
done
wait
rc=0
for c in $CASES; do
  set -- ${C[$c]}; D=$W/$1/$c.new; msg=${6//_/ }
  echo "=== $c" >> $LOG
  res=""; ok=1
  for t in fmhk fro fall; do
    read n b m < <(python3 -I $H/cmpdir.py $W/$1/$c.$t $D --log $LOG)
    res="$res; $t vs default $b diff of $n"; [ "$b" = 0 ] || ok=0
  done
  r="$(cat $W/$1/$c.fmhk/rc)/$(cat $W/$1/$c.fro/rc)/$(cat $W/$1/$c.fall/rc)/$(cat $D/rc)"
  [ "$r" = "$(cat $D/rc)/$(cat $D/rc)/$(cat $D/rc)/$(cat $D/rc)" ] || ok=0
  nb=$(find $D -name '*.out*' -newer $D/.start | wc -l)
  bm=$(grep -c '^\[ofk_mhk\]' $D/stdout.log); br=$(grep -c '^\[ofk_ro\]' $D/stdout.log)
  bmf=$(grep -c '^\[ofk_mhk\]' $W/$1/$c.fmhk/stdout.log); brf=$(grep -c '^\[ofk_ro\]' $W/$1/$c.fro/stdout.log)
  [ $br -ge 1 ] && [ $bmf = 0 ] && [ $brf = 0 ] || ok=0
  case $c in *mhk*) [ $bm -ge 1 ] || ok=0;; esac
  if [ "$msg" = - ]; then [ "$(cat $D/rc)" = 0 ] && [ $nb -gt 0 ] || ok=0; em=""
  else
    em=" message '$msg':"; for t in fmhk fro fall new; do k=$(grep -c "$msg" $W/$1/$c.$t/stdout.log); em="$em $k"; [ $k -gt 0 ] || ok=0; done
  fi
  [ $ok = 1 ] && v=PASS || { v=FAIL; rc=1; }
  echo "SYS $c: $v (rc fmhk/fro/fall/new $r${res}; $nb out files;$em [ofk_mhk] lines default $bm, OFK_MHK=fortran $bmf; [ofk_ro] lines default $br, OFK_RO=fortran $brf)"
done
exit $rc

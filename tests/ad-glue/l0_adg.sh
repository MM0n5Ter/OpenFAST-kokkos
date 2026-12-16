#!/bin/bash
# Unit ad-glue L0 (system level): aerodyn_driver and openfast on r-test cases (some trimmed or varied; the case table is
# tests/ad-wind/l0_adw.sh's), each run three times in ONE binary: OFK_ADG=fortran (the pin's Fortran glue) twice
# (reproducibility) and the default (the glue in C++ on the type views, src/modules/kokkos/src/ad-glue/ad_glue.cpp).
# Every output file must be byte-identical (tests/wake-wind/cmpdir.py: run date/time text masked in place), including
# stdout (warnings, error text) and the OFK_ADW_DUMP of unit ad-wind (m%Inflow, BEMT_u(1:2), DisturbedInflow after every
# AD_UpdateStates; with FVW m%FVW_u(1)%V_wind after every AD_CalcOutput: full-precision binary).
# One verdict line per case; details in <work>/l0_adg.log.
#   tests/ad-glue/l0_adg.sh <build tree> <work dir> [case ...]
# Glue cases need <build tree>/reg_tests/glue-codes/openfast/5MW_Baseline with the DISCON controllers (run ctest once).
set -u
KO=$1; W=$2; shift 2
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test; H=$R/tests/wake-wind
AD=$KO/modules/aerodyn/aerodyn_driver; OF=$KO/glue-codes/openfast/openfast
LOG=$W/l0_adg.log; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast; : > $LOG
# r-test layout (ad_ cases read ../../../glue-codes/openfast/5MW_Baseline): $W/ad and $W/glue point into it
ln -sfn r/modules/aerodyn $W/ad; ln -sfn r/glue-codes/openfast $W/glue
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/ad/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/glue/; done
ln -sfn ${OFK_BASELINE:-$KO/reg_tests/glue-codes/openfast/5MW_Baseline} $W/glue/5MW_Baseline
# second item (OLAF wake slices): 4b's BAR variants, built by l0_ww.sh with a no-op driver, linked as ad/ww_<name>
bash $H/l0_ww.sh /bin/true $W/ww g2 gedge gend srcpnl grid3d fwlive > /dev/null 2>&1
for x in $W/ww/cases/*; do [ -d $x ] && [ ! -L $x ] && ln -sfn $x $W/ad/ww_$(basename $x); done
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OFK_MODE=strict OMP_NUM_THREADS=1
NP=${OFK_NP:-1}
tmax() { sed -i -E "0,/^( *)[0-9.eE+-]+( +TMax)/s//\1$2\2/" $1; grep -qE "^ *$2 +TMax" $1 || { echo "TMax edit failed in $1" >> $LOG; exit 3; }; }
# case -> "<kind> <r-test dir> <variant>"
declare -A C=(
 [bem]="ad ad_BAR_SineMotion -"            [dbemt]="ad ad_BAR_SineMotion_UA4_DBEMT3 -" [combined]="ad ad_BAR_CombinedCases -"
 [turb]="ad ad_BAR_SineMotion grid3d"      [shutdown]="ad ad_timeseries_shutdown -"    [gs]="ad ad_5MW_GSPotent -"
 [gsshadow]="ad ad_AWT_GSShadow -"         [mhkfix]="ad ad_MHK_RM1_Fixed -"            [mhkflt]="ad ad_MHK_RM1_Floating -"
 [multi]="ad ad_MultipleHAWT -"            [quad]="ad ad_QuadRotor_OLAF t2"            [olaf]="ad ad_BAR_OLAF t2"
 [b1n2]="ad ad_B1n2_OLAF -"
 [glue5mw]="glue 5MW_Land_DLL_WTurb t10"   [gluemhk]="glue MHK_RM1_Floating t10"       [gluequad]="glue 5MW_Land_QuadRotor_DLL_WSt_OLAF t2"
 [glueaa]="glue IEA_LB_RWT-AeroAcoustics t2" [aeromap]="glue 5MW_Land_AeroMap -"       [gluelin]="glue 5MW_Land_Linear_Aero -"
 [olafgrid]="ad ww_g2 -"  [olafgedge]="ad ww_gedge -"  [olafgend]="ad ww_gend -"  [olafsrc]="ad ww_srcpnl -"
 [olafturb]="ad ww_grid3d -"  [olaffw]="ad ww_fwlive -"  [gluemhkmr]="glue MHK_RM1_Floating_MR t2"
 [gluemrsemi]="glue 5MW_MRSemi_DLL_WSt_WavesIrr t2"
 # unit ad-glue: options no case above turns on (found by the mutation checks)
 [bemneg]="ad ad_BAR_SineMotion neg"       [gluesect]="glue AWT_YFix_WSt t10"          [gluenac]="glue 5MW_Land_DLL_WTurb_wNacDrag t10"
 [gluemhknac]="glue MHK_RM1_Floating_wNacDrag t5" [gluelinout]="glue 5MW_Land_Linear_Aero linout" [bemnodal]="ad ad_BAR_SineMotion nodal")
declare -A ID=([bem]=l0_wind_bem [dbemt]=l0_wind_bem [combined]=l0_wind_bem [turb]=l0_wind_bem [shutdown]=l0_wind_bem [glue5mw]=l0_wind_bem
 [gs]=l0_wind_gs [gsshadow]=l0_wind_gs [mhkfix]=l0_wind_mhk [mhkflt]=l0_wind_mhk [gluemhk]=l0_wind_mhk
 [multi]=l0_wind_multirotor [quad]=l0_wind_multirotor [gluequad]=l0_wind_multirotor [glueaa]=l0_wind_aa
 [olaf]=l0_wind_olaf [b1n2]=l0_wind_olaf [aeromap]=l0_wind_constr_resid [gluelin]=l0_wind_lin
 [olafgrid]=l0_wake_grid [olafgedge]=l0_wake_grid [olafgend]=l0_wake_grid [olafsrc]=l0_wake_panels [olafturb]=l0_wake_slices
 [olaffw]=l0_wake_slices [gluemhkmr]=l0_wake_mhk [gluemrsemi]=l0_wake_slices)
build_case() {  # -> prints the case dir
  local c=$1; set -- ${C[$c]}; local k=$1 src=$2 var=$3 d=$W/$1/$c
  rm -rf $d; cp -rL $W/$k/$src $d
  local in; [ $k = ad ] && in=$(ls $d/*.dvr | head -1) || in=$d/$src.fst
  case $var in
    -) ;;
    t*) tmax $in ${var#t};;
    neg) # a channel with a minus sign (OutParam%SignM = -1)
         sed -i 's/^"RtAeroFxh"/"-RtAeroFxh"/' $d/OpenFAST_BAR_00_AeroDyn.dat
         grep -q '^"-RtAeroFxh"' $d/OpenFAST_BAR_00_AeroDyn.dat || { echo "neg edit failed" >> $LOG; exit 3; };;
    nodal) # blade-node channels in the local-polar system (they read m%R_li), on all three blades
         sed -i -E 's/^1( +BldNd_BladesOut)/3\1/; s/^"Fx" *$/"Fx"\n"Fxl"\n"Fyl"\n"VDisxl"\n"VUndyl"/' $d/OpenFAST_BAR_00_AeroDyn.dat
         grep -q '^"VUndyl"' $d/OpenFAST_BAR_00_AeroDyn.dat && grep -qE '^3 +BldNd_BladesOut' $d/OpenFAST_BAR_00_AeroDyn.dat || { echo "nodal edit failed" >> $LOG; exit 3; };;
    linout) # AeroDyn channels in the linearization outputs (the r-test's OutList is empty)
         sed -i -E '/^ +OutList +- /a "RtAeroFxh"\n"-RtAeroMxh"\n"RtAeroPwr"' $d/NRELOffshrBsline5MW_Onshore_AeroDyn.dat
         grep -q '^"-RtAeroMxh"' $d/NRELOffshrBsline5MW_Onshore_AeroDyn.dat || { echo "linout edit failed" >> $LOG; exit 3; };;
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
  ( cd $o && env "$@" OFK_ADW_DUMP=$o/adw.dump "$exe" $in > stdout.log 2>&1; echo $? > rc )
}
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
CASES=${*:-bem dbemt combined turb shutdown gs gsshadow mhkfix mhkflt multi quad olaf b1n2 glue5mw gluemhk gluequad glueaa aeromap gluelin
  olafgrid olafgedge olafgend olafsrc olafturb olaffw gluemhkmr gluemrsemi bemneg gluesect gluenac gluemhknac gluelinout bemnodal}
for c in $CASES; do [ -n "${C[$c]:-}" ] || { echo "unknown case $c"; exit 2; }; build_case $c > /dev/null; done
for c in $CASES; do
  set -- ${C[$c]}; d=$W/$1/$c
  throttle; run $d ref1 OFK_ADG=fortran & throttle; run $d ref2 OFK_ADG=fortran & throttle; run $d adg &
done
wait
rc=0
for c in $CASES; do
  set -- ${C[$c]}; A=$W/$1/$c.ref1; B=$W/$1/$c.ref2; D=$W/$1/$c.adg
  echo "=== $c" >> $LOG
  read n1 b1 m1 < <(python3 -I $H/cmpdir.py $A $B --log $LOG); read n2 b2 m2 < <(python3 -I $H/cmpdir.py $A $D --log $LOG)
  db=$(stat -c %s $A/adw.dump 2>/dev/null || echo 0); nb=$(find $A -name '*.outb' -newer $A/.start | wc -l)
  r="$(cat $A/rc)/$(cat $B/rc)/$(cat $D/rc)"
  if [ "$r" = "0/0/0" ] && [ $b1 = 0 ] && [ $b2 = 0 ] && { [ $db -gt 0 ] || [ $c = aeromap ]; }; then v=PASS; else v=FAIL; rc=1; fi
  echo "L0 adg $c: $v (rc $r; ref/ref $b1 diff, Fortran glue/C++ glue $b2 diff of $n2 files, $m2 equal after date mask; $nb outb; dump $db B)"
done
exit $rc

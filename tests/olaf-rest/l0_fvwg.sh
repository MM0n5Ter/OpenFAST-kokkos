#!/bin/bash
# Unit olaf-rest, sub-unit S1 (fvw-step-glue) L0, system level, in ONE binary (pattern of tests/ad-glue/l0_adg.sh):
# every case runs three times: OFK_FVWG=fortran (the pin's FVW.f90 glue) twice (reproducibility) and the default (the
# glue in C++, src/modules/kokkos/src/olaf-rest/fvw_glue.cpp). Every output file must be byte-identical
# (tests/wake-wind/cmpdir.py; run date/time text masked in place): .out at full precision (ES24.16E3), .outb, all VTK
# (wake, blades, grids), summaries; stdout (FVW notices, warnings) is compared after masking timing lines.
# One verdict line per case; details in <work>/l0_fvwg.log.
#   tests/olaf-rest/l0_fvwg.sh <build tree> <work dir> [case ...]
# Glue cases read the DISCON controllers from OFK_BASELINE (default: a tree where ctest built them).
# The switch of the reference runs is OFK_L0_REF (default OFK_FVWG=fortran, sub-unit S1; OFK_FVWP=fortran for S3,
# OFK_FVWH=fortran for S2); OFK_L0_MODE sets OFK_MODE (default strict).
set -u
KO=$1; W=$2; shift 2
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test; H=$R/tests/wake-wind
AD=$KO/modules/aerodyn/aerodyn_driver; OF=$KO/glue-codes/openfast/openfast
LOG=$W/l0_fvwg.log; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast; : > $LOG
ln -sfn r/modules/aerodyn $W/ad; ln -sfn r/glue-codes/openfast $W/glue
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/ad/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/glue/; done
ln -sfn ${OFK_BASELINE:-/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/main1-fomp/reg_tests/glue-codes/openfast/5MW_Baseline} $W/glue/5MW_Baseline
# the BAR variants of unit wake-wind (source panels, grids, far wake alive), built by l0_ww.sh with a no-op driver
bash $H/l0_ww.sh /bin/true $W/ww g2 gedge gend srcpnl fwlive > /dev/null 2>&1
for x in $W/ww/cases/*; do [ -d $x ] && [ ! -L $x ] && ln -sfn $x $W/ad/ww_$(basename $x); done
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OFK_MODE=${OFK_L0_MODE:-strict} OMP_NUM_THREADS=1
REF=${OFK_L0_REF:-OFK_FVWG=fortran}
NP=${OFK_NP:-1}
declare -A C=(
 [bar]="ad ad_BAR_OLAF -"  [barpart]="ad ad_BAR_OLAF_RegFunctionPart2 -"  [b1n2]="ad ad_B1n2_OLAF -"
 [ell]="ad ad_EllipticalWingInf_OLAF -"  [helix]="ad ad_HelicalWakeInf_OLAF -"  [kite]="ad ad_Kite_OLAF -"
 [quad]="ad ad_QuadRotor_OLAF -"  [sphere]="ad ad_Sphere_OLAF -"  [vawt]="ad ad_VerticalAxis_OLAF -"
 [rk4]="ad ad_BAR_OLAF rk4"  [frozen]="ad ad_BAR_OLAF frozen"  [fwstart]="ad ad_BAR_OLAF fwstart"
 [dtfvw]="ad ad_BAR_OLAF dtfvw"  [noind]="ad ad_BAR_OLAF noind"  [noindcp]="ad ad_BAR_OLAF noindcp"
 [dstall]="ad ad_Kite_OLAF dstall"  [kiterk4]="ad ad_Kite_OLAF rk4"
 [srcpnl]="ad ww_srcpnl -"  [g2]="ad ww_g2 -"  [gedge]="ad ww_gedge -"  [gend]="ad ww_gend -"  [fwlive]="ad ww_fwlive -"
 [gluequad]="glue 5MW_Land_QuadRotor_DLL_WSt_OLAF t2"  [gluemrsemi]="glue 5MW_MRSemi_DLL_WSt_WavesIrr t2"
 [glueell]="glue EllipticalWing_OLAF -"  [gluehelix]="glue HelicalWake_OLAF t2")
olaf() { grep -l 'DTfvw' $1/*.dat $1/*.fvw 2>/dev/null | head -1; }
adv() {  # adv <OLAF file> <line>: append an advanced option (FVW_IO.f90:129-170)
  grep -qi 'advanced options' $1 || printf '\n====== Separator\n--- Advanced options\n' >> $1
  printf '%s\n' "$2" >> $1; }
tmax() { sed -i -E "0,/^( *)[0-9.eE+-]+( +TMax)/s//\1$2\2/" $1; grep -qE "^ *$2 +TMax" $1 || { echo "TMax edit failed in $1" >> $LOG; exit 3; }; }
build_case() {
  local c=$1; set -- ${C[$c]}; local k=$1 src=$2 var=$3 d=$W/$1/$c
  rm -rf $d; cp -rL $W/$k/$src $d 2>>$LOG; rm -f $d/*.out $d/*.outb $d/*.ech
  local in o; [ $k = ad ] && in=$(ls $d/*.dvr | head -1) || in=$d/$src.fst
  # full-precision text output, plus the binary
  sed -i -E 's/^ *"[A-Z0-9.]+"( +OutFmt)/"ES24.16E3"\1/; s/^ *[0-9]( +OutFileFmt)/3\1/' $in
  o=$(olaf $d)
  case $var in
    -) ;;
    t*) tmax $in ${var#t};;
    rk4)     sed -i -E 's/^ *default( +IntMethod)/1\1/' $o; grep -qE '^1 +IntMethod' $o || { echo "rk4 edit failed" >> $LOG; exit 3; };;
    frozen)  sed -i -E 's/^default( nNWPanelsFree)/20\1/; s/^10( +nFWPanelsFree)/0\1/' $o;;
    fwstart) sed -i -E 's/^default( +FreeWakeStart)/2.0\1/' $o;;
    dtfvw)   sed -i -E 's/^ *0\.10( +DTfvw)/0.20\1/' $o; grep -qE '^0.20 +DTfvw' $o || { echo "dtfvw edit failed" >> $LOG; exit 3; };;
    noind)   adv $o 'False   Induction';;
    noindcp) adv $o 'False   InductionAtCP';;
    dstall)  adv $o 'True    DStallOnWake';;
  esac
  echo $d
}
run() {  # run <case dir> <tag> [env...]
  local d=$1 t=$2; shift 2; local o=$d.$t exe in
  case ${C[$(basename $d)]} in ad*) exe=$AD; in=$(cd $d && ls *.dvr | head -1);; *) exe=$OF; in=$(set -- ${C[$(basename $d)]}; echo $2.fst);; esac
  rm -rf $o; cp -r $d $o; touch $o/.start
  ( cd $o && env "$@" "$exe" $in > stdout.log 2>&1; echo $? > rc )
  # stdout without timing and banner lines, compared as a file
  # (wall-clock progress lines, the run directory and the banner dates are volatile)
  tr '\r' '\n' < $o/stdout.log | grep -vE 'Total Real Time|Total CPU Time|Simulation CPU Time|Simulated Time Ratio|Simulation Time|Time Ratio|Estimated final completion|Directory: |  - Time: |  - Date: |^ *Running |^ *Compile|ExecutionTime|on [0-9]{1,2}-[A-Z][a-z]{2}-[0-9]{4} at' > $o/stdout.cmp
}
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
CASES=${*:-bar barpart b1n2 ell helix kite quad sphere vawt rk4 frozen fwstart dtfvw noind noindcp dstall kiterk4 srcpnl g2 gedge gend fwlive gluequad gluemrsemi glueell gluehelix}
for c in $CASES; do [ -n "${C[$c]:-}" ] || { echo "unknown case $c"; exit 2; }; build_case $c > /dev/null; done
for c in $CASES; do
  set -- ${C[$c]}; d=$W/$1/$c
  throttle; run $d ref1 $REF & throttle; run $d ref2 $REF & throttle; run $d fvwg &
done
wait
rc=0
for c in $CASES; do
  set -- ${C[$c]}; A=$W/$1/$c.ref1; B=$W/$1/$c.ref2; D=$W/$1/$c.fvwg
  echo "=== $c" >> $LOG
  read n1 b1 m1 < <(python3 -I $H/cmpdir.py $A $B --log $LOG); read n2 b2 m2 < <(python3 -I $H/cmpdir.py $A $D --log $LOG)
  so=$(cmp -s $A/stdout.cmp $D/stdout.cmp && echo same || echo DIFF)
  nv=$(find $A -name '*.vtk' -newer $A/.start | wc -l); nt=$(find $A -name '*.out' -newer $A/.start | wc -l)
  r="$(cat $A/rc)/$(cat $B/rc)/$(cat $D/rc)"
  if [ "$r" = "0/0/0" ] && [ $b1 = 0 ] && [ $b2 = 0 ] && [ $so = same ] && [ $((nt+nv)) -gt 0 ]; then v=PASS; else v=FAIL; rc=1; fi
  echo "L0 fvwg $c: $v (rc $r; ref/ref $b1 diff, Fortran glue/C++ glue $b2 diff of $n2 files, $m2 equal after date mask; $nt .out, $nv vtk; stdout $so)"
done
exit $rc

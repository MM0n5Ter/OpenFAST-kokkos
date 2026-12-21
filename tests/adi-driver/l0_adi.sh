#!/bin/bash
# Unit adi-driver L0 (system level, as unit ad-glue): aerodyn_driver and the Python C-binding cases on r-test decks
# (some varied), each run three times with ONE build: OFK_ADI=fortran (the pin's Fortran bodies of AeroDyn_Inflow.f90)
# twice (reproducibility) and the default (S1 in C++, src/modules/kokkos/src/adi-driver/adi.cpp). Every output file must
# be byte-identical (tests/wake-wind/cmpdir.py: run date/time text masked in place), and so must stdout (same mask,
# plus the wall-clock lines) and the exit code. Driver decks write text output at full precision (ES24.16E3) and .outb.
# Python cases dump all output channels as raw float64 (py_run.py).
# With PIN=<pin build tree>, a fourth run uses the pin's executable/library (smoke: strict, byte-identical from line 8
# of the .out, all other files equal after the date mask, stdout equal after the mask).
# One verdict line per case; details in <work>/l0_adi.log.
#   tests/adi-driver/l0_adi.sh <build tree> <work dir> [case ...]
set -u
KO=$1; W=$2; shift 2
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test; H=$R/tests/wake-wind; T=$R/tests/adi-driver
PY=${OFK_PY:-/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest/bin/python}
LOG=$W/l0_adi.log; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast; : > $LOG
# r-test layout: ad decks read ../BAR_Baseline and ../../../glue-codes/openfast/5MW_Baseline
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/r/modules/aerodyn/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/r/glue-codes/openfast/; done
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OFK_MODE=strict OMP_NUM_THREADS=1 OMP_PROC_BIND=false PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=$R/deps/openfast/glue-codes/python:$RT/modules
NP=${OFK_NP:-1}
tmax() { sed -i -E "0,/^( *)[0-9.eE+-]+( +TMax)/s//\1$2\2/" $1; grep -qE "^ *$2 +TMax" $1 || { echo "TMax edit failed in $1" >> $LOG; exit 3; }; }
# case -> "<kind> <r-test dir> <variant>"
declare -A C=(
 [bem]="ad ad_BAR_SineMotion -"          [dbemt]="ad ad_BAR_SineMotion_UA4_DBEMT3 -" [combined]="ad ad_BAR_CombinedCases -"
 [turb]="ad ad_BAR_SineMotion grid3d"    [shutdown]="ad ad_timeseries_shutdown -"    [gs]="ad ad_5MW_GSPotent -"
 [gsshadow]="ad ad_AWT_GSShadow -"       [mhkfix]="ad ad_MHK_RM1_Fixed -"            [mhkflt]="ad ad_MHK_RM1_Floating -"
 [multi]="ad ad_MultipleHAWT -"          [quad]="ad ad_QuadRotor_OLAF t2"            [olaf]="ad ad_BAR_OLAF -"
 [b1n2]="ad ad_B1n2_OLAF -"              [rna]="ad ad_BAR_RNAMotion -"               [regf]="ad ad_BAR_OLAF_RegFunctionPart2 t2"
 [sphere]="ad ad_Sphere_OLAF t2"         [kite]="ad ad_Kite_OLAF t2"                 [vawt]="ad ad_VerticalAxis_OLAF t2"
 [ellip]="ad ad_EllipticalWingInf_OLAF t2" [helix]="ad ad_HelicalWakeInf_OLAF t2"
 [vtk]="ad ad_BAR_SineMotion vtk"        [twr9]="ad ad_BAR_SineMotion twr9"          [twr10]="ad ad_BAR_SineMotion twr10"
 [twrneg]="ad ad_BAR_SineMotion twrneg"
 [py5mw]="py py_ad_5MW_OC4Semi_WSt_WavesWN -" [pyb1n2]="py py_ad_B1n2_OLAF -" [pymhk]="py py_ad_MHK_RM1_Fixed -"
 [pyhh]="py py_ad_5MW_OC4Semi_WSt_WavesWN hhvtk")
build_case() {
  local c=$1; set -- ${C[$c]}; local k=$1 src=$2 var=$3 d=$W/r/modules/aerodyn/$c
  rm -rf $d; cp -rL $W/r/modules/aerodyn/$src $d 2>/dev/null; rm -f $d/*.out $d/*.outb $d/*.ech
  rm -rf $d/$src   # a stray self-link <dir>/<dir> some r-test dirs carry (not ours; cp -rL skips it as cyclic)
  if [ $k = ad ]; then
    local in=$(ls $d/*.dvr | head -1)
    sed -i -E 's/^( *)"ES[0-9.]+E[0-9]"( +OutFmt)/\1"ES24.16E3"\2/; s/^( *)[0-9]( +OutFileFmt)/\13\2/' $in
    grep -qE '^ *"ES24.16E3" +OutFmt' $in || { echo "OutFmt edit failed in $c" >> $LOG; exit 3; }
  fi
  case $var in
    -) ;;
    t[0-9]*) tmax $in ${var#t};;
    grid3d) python3 -I $H/mkbts.py $d/grid.bts
            sed -i -E 's/^( *)0( +CompInflow)/\11\2/' $in
            sed -i -E 's/^1( +WindType)/3\1/; s/^"NA"( +Filename_BTS)/"grid.bts"\1/' $d/OpenFAST_BAR_00_InflowFile.dat
            grep -qE '^3 +WindType' $d/OpenFAST_BAR_00_InflowFile.dat || { echo "grid3d edit failed" >> $LOG; exit 3; };;
    vtk) tmax $in 1.0; sed -i -E 's/^0( +WrVTK )/2\1/; s/^1( +WrVTK_Type)/3\1/' $in
         grep -qE '^2 +WrVTK ' $in || { echo "vtk edit failed" >> $LOG; exit 3; };;
    twr9|twr10) local z=149; [ $var = twr10 ] && z=160   # AD tower top 137 m vs nacelle at z: 8.1 % (passes) / 14.4 % (fatal)
         sed -i -E "s/^0,0,137( +NacOrigin_t)/0,0,$z\1/" $in
         grep -qE "^0,0,$z +NacOrigin_t" $in || { echo "$var edit failed" >> $LOG; exit 3; };;
    twrneg) # AeroDyn tower nodes going down (first above last): the "should be smaller" fatal error
         sed -i -E '116,123s/^([0-9])/-\1/' $d/OpenFAST_BAR_00_AeroDyn.dat
         sed -n 123p $d/OpenFAST_BAR_00_AeroDyn.dat | grep -q '^-1.37' || { echo "twrneg edit failed" >> $LOG; exit 3; };;
    hhvtk) ;;   # py_run.py: store_hub_height_velocity and write_vtk=2
  esac
  echo $d
}
run() {  # run <case dir> <tag> <tree> [env...]
  local d=$1 t=$2 tree=$3; shift 3; local o=$d.$t c=$(basename $d)
  set -- "$@"; rm -rf $o; cp -r $d $o; touch $o/.start
  case ${C[$c]} in
    ad*) ( cd $o && env "$@" $tree/modules/aerodyn/aerodyn_driver $(ls *.dvr | head -1) > stdout.log 2>&1; echo $? > rc ) ;;
    py*) local v=${C[$c]##* }
         ( cd $o && env "$@" $PY $T/py_run.py py_ad_driver.py $tree/modules/aerodyn/libaerodyn_inflow_c_binding.so \
             $o/channels.f64 $v > stdout.log 2>&1; echo $? > rc ) ;;
  esac
}
mask() { tr '\r' '\n' < "$1" | sed -E '/^[[:space:]]*$/d; /Simulated Time:/d; s/\.(ref1|ref2|adi|pin)\b/.<run>/g; s/[0-9]{1,2}-[A-Z][a-z]{2}-[0-9]{4}/#/g; s/[0-9]{2}:[0-9]{2}:[0-9]{2}/#/g; /(Total Real Time|Total CPU Time|Simulation CPU Time|Simulated Time Ratio|Simulation Time|Time Ratio|Estimated final completion|Loading library from|Importing .driver_utilities|vtkXMLDataReader)/d'; }
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
CASES=${*:-bem dbemt combined turb shutdown gs gsshadow mhkfix mhkflt multi quad olaf b1n2 rna regf sphere kite vawt ellip helix
  vtk twr9 twr10 twrneg py5mw pyb1n2 pymhk pyhh}
for c in $CASES; do [ -n "${C[$c]:-}" ] || { echo "unknown case $c"; exit 2; }; build_case $c > /dev/null; done
for c in $CASES; do
  d=$W/r/modules/aerodyn/$c
  throttle; run $d ref1 $KO OFK_ADI=fortran & throttle; run $d ref2 $KO OFK_ADI=fortran & throttle; run $d adi $KO &
  [ -n "${PIN:-}" ] && { throttle; run $d pin $PIN & }
done
wait
rc=0
for c in $CASES; do
  d=$W/r/modules/aerodyn/$c; A=$d.ref1; B=$d.ref2; D=$d.adi
  echo "=== $c" >> $LOG
  read n1 b1 m1 < <(python3 -I $H/cmpdir.py $A $B --log $LOG); read n2 b2 m2 < <(python3 -I $H/cmpdir.py $A $D --log $LOG)
  so=0; cmp -s <(mask $A/stdout.log) <(mask $D/stdout.log) || { so=1; echo "stdout differs: $c" >> $LOG; }
  r="$(cat $A/rc)/$(cat $B/rc)/$(cat $D/rc)"
  nout=$(find $A -newer $A/.start -type f ! -name stdout.log ! -name rc | wc -l)
  expect0=0; case $c in twr10|twrneg) expect0=1;; esac
  okrc=0; if [ $expect0 = 1 ]; then [ "$(cat $A/rc)" != 0 ] && [ "$r" = "$(cat $A/rc)/$(cat $A/rc)/$(cat $A/rc)" ] && okrc=1
          else [ "$r" = "0/0/0" ] && okrc=1; fi
  if [ $okrc = 1 ] && [ $b1 = 0 ] && [ $b2 = 0 ] && [ $so = 0 ] && { [ $nout -gt 0 ] || [ $expect0 = 1 ]; }; then v=PASS; else v=FAIL; rc=1; fi
  line="L0 adi $c: $v (rc $r; ref/ref $b1 diff, Fortran/C++ $b2 diff of $n2 files, $m2 equal after date mask; stdout $([ $so = 0 ] && echo equal || echo DIFFERS); $nout new files)"
  if [ -n "${PIN:-}" ]; then
    P=$d.pin; read n3 b3 < <(python3 -I $T/smoke_cmp.py $P $D --log $LOG)
    so3=$(python3 -I $T/smoke_cmp.py --stdout $P/stdout.log $D/stdout.log); [ $so3 = 0 ] || echo "pin stdout differs: $c" >> $LOG
    o8="no .out"; for f in $P/*.out; do [ -f "$f" ] || continue; g=$D/$(basename $f)
      if cmp -s <(tail -n +8 $f) <(tail -n +8 $g); then o8="identical from line 8 ($(wc -l < $f) lines)"; else o8="DIFFERS from line 8"; rc=1; fi; done
    [ -f $P/channels.f64 ] && { cmp -s $P/channels.f64 $D/channels.f64 && o8="channels.f64 identical ($(stat -c %s $P/channels.f64) B)" || { o8="channels.f64 DIFFER"; rc=1; }; }
    pv=PASS; { [ "$(cat $P/rc)" = "$(cat $D/rc)" ] && [ $b3 = 0 ] && [ $so3 = 0 ]; } || { pv=FAIL; rc=1; }
    line="$line | SMOKE vs pin: $pv (rc $(cat $P/rc); $o8; $b3 diff of $n3 files (.out from line 8, .outb after the version string, text masked); stdout $([ $so3 = 0 ] && echo equal || echo DIFFERS))"
  fi
  echo "$line"
done
exit $rc

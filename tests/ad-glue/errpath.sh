#!/bin/bash
# Unit ad-glue, error path at system level: the tower-strike case of tests/tower-influence/strike.sh (r-test
# ad_BAR_CombinedCases reduced to one case, tower diameters scaled by F so that a blade strikes the tower a few steps
# into the run; F=3.9 strikes in the first AD_CalcOutput, F=3.8 in a later AD_UpdateStates). The fatal error and the warning before it climb through SetDisturbedInflow, SetInputs, RotCalcOutput
# and AD_CalcOutput, i.e. through the SetErrStat chain that ad_glue.cpp reproduces. Runs aerodyn_driver with the default
# (C++ glue) and OFK_ADG=fortran (twice) and checks: all abort, same stdout after masking wall-clock text (the whole
# error text, routine prefixes included), same output files (cmpdir.py).
#   tests/ad-glue/errpath.sh <build tree> <work dir> [F]
set -u
KO=$1; W=$2; F=${3:-3.8}
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test/modules/aerodyn
EXE=$KO/modules/aerodyn/aerodyn_driver
rm -rf $W; mkdir -p $W/case
ln -sfn $RT/BAR_Baseline $W/BAR_Baseline
cp -rL $RT/ad_BAR_CombinedCases/. $W/case/
rm -f $W/case/*.outb
python3 - $W/case $F <<'EOF'
import sys, re
d, F = sys.argv[1], float(sys.argv[2])
ad = d + '/OpenFAST_BAR_00_AeroDyn.dat'
L = open(ad).read().split('\n')
i = [k for k, l in enumerate(L) if 'NumTwrNds' in l][0]
n = int(L[i].split()[0])
for k in range(i + 3, i + 3 + n):
    c = L[k].split()
    c[1] = repr(float(c[1]) * F)
    L[k] = '  '.join(c)
open(ad, 'w').write('\n'.join(L))
dv = d + '/ad_driver.dvr'
L = open(dv).read().split('\n')
i = [k for k, l in enumerate(L) if 'NumCases' in l][0]
L[i] = '         1  NumCases     - Number of cases to run'
L[i + 3] = '  08           0.0          6.         0.            0.     0.1     20      0      0        0'
del L[i + 4:i + 6 + 1]
open(dv, 'w').write('\n'.join(L))
EOF
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
for v in adg fortran fortran2; do
  rm -rf $W/$v; cp -r $W/case $W/$v
  e="OFK_MODE=strict OMP_NUM_THREADS=1"; [ $v != adg ] && e="$e OFK_ADG=fortran"
  ( cd $W/$v && env $e $EXE ad_driver.dvr > stdout.log 2>&1; echo $? > rc )
  grep -vE 'Date:|Time|Ratio|CPU|[0-9]{2}:[0-9]{2}:[0-9]{2}|^Kokkos::|^  In general|^  For (best|unit)|^\[ofk|^ *$' $W/$v/stdout.log > $W/$v.stdout.masked
done
H=$R/tests/wake-wind
rc="$(cat $W/adg/rc)/$(cat $W/fortran/rc)/$(cat $W/fortran2/rc)"
chain=$(grep -c 'SetInputs:SetDisturbedInflow:TwrInfl' $W/adg/stdout.log); path=$(grep -m1 -oE '[A-Za-z_:]*SetInputs:SetDisturbedInflow:TwrInfl' $W/adg/stdout.log)
read n0 b0 m0 < <(python3 -I $H/cmpdir.py $W/fortran $W/fortran2); read n1 b1 m1 < <(python3 -I $H/cmpdir.py $W/fortran $W/adg)
cmp -s $W/fortran.stdout.masked $W/fortran2.stdout.masked; s0=$?; cmp -s $W/fortran.stdout.masked $W/adg.stdout.masked; s1=$?
v=FAIL; [ "$rc" = 1/1/1 ] && [ $chain -ge 1 ] && [ $b0 = 0 ] && [ $b1 = 0 ] && [ $s0 = 0 ] && [ $s1 = 0 ] && v=PASS
echo "L0 adg errpath (tower strike, F=$F): $v (rc $rc; error chain "$path"; stdout ref/ref $s0, Fortran/C++ $s1; files ref/ref $b0 diff, Fortran/C++ $b1 diff of $n1; $(wc -l < $W/adg.stdout.masked) stdout lines compared)"
[ $v = PASS ]

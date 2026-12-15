#!/bin/bash
# Unit 5 S2 (tower-influence), system-level tower strike: r-test ad_BAR_CombinedCases reduced to one case (8 m/s, 6 rpm,
# dt 0.1 s, TMax 20 s) with every tower diameter scaled by F (default 3.8; 3.6 never strikes, 3.9 strikes at t = 0), so that the blades strike the tower when a
# blade passes the bottom, a few steps into the run. Runs aerodyn_driver with the default (kernel) and OFK_TWR=fortran
# (the pin's body) and checks: both abort (rc /= 0), same "Tower strike." message and warning, same stdout after masking
# wall-clock text, same output files (cmpdir.py), and prints the abort time.
#   tests/tower-influence/strike.sh <build tree> <work dir> [F]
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
grep -A3 NumCases $W/case/ad_driver.dvr | head -4 > $W/case.txt
for v in twr fortran fortran2; do
  rm -rf $W/$v; cp -r $W/case $W/$v
  e="OFK_MODE=strict OMP_NUM_THREADS=1"; [ $v != twr ] && e="$e OFK_TWR=fortran"
  ( cd $W/$v && env $e $EXE ad_driver.dvr > stdout.log 2>&1; echo $? > rc )
  grep -vE 'Date:|Time|Ratio|CPU|[0-9]{2}:[0-9]{2}:[0-9]{2}|^Kokkos::|^  In general|^  For (best|unit)|^\[ofk|^ *$' $W/$v/stdout.log > $W/$v.stdout.masked
done
H=$R/tests/wake-wind
s1=$(grep -c 'Tower strike' $W/twr/stdout.log); s2=$(grep -c 'Tower strike' $W/fortran/stdout.log)
t1=$(grep -m1 -oE 'at simulation time +[0-9.E+-]+ *of' $W/twr/stdout.log)
t2=$(grep -m1 -oE 'at simulation time +[0-9.E+-]+ *of' $W/fortran/stdout.log)
cmp -s $W/twr.stdout.masked $W/fortran.stdout.masked && so=SAME || so=DIFFERENT
cmp -s $W/fortran.stdout.masked $W/fortran2.stdout.masked && sr=SAME || sr=DIFFERENT
echo "strike F=$F: rc kernel $(cat $W/twr/rc) fortran $(cat $W/fortran/rc); 'Tower strike' lines $s1 / $s2; abort in: $(grep -m1 -oE '^ *Dvr_[A-Za-z]+' $W/twr/stdout.log) / $(grep -m1 -oE '^ *Dvr_[A-Za-z]+' $W/fortran/stdout.log); .outb bytes $(cat $W/twr/*.outb | wc -c) / $(cat $W/fortran/*.outb | wc -c)"
echo "strike stdout (masked) kernel vs fortran: $so (fortran vs fortran: $sr); outputs kernel vs fortran: $(python3 -I $H/cmpdir.py $W/twr $W/fortran --log $W/cmp.log) [files differ masked]"

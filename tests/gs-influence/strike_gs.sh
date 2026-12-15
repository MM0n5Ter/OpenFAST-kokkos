#!/bin/bash
# Unit 5 S3 (gs-influence), system-level GS strike (no r-test has one; built like tests/tower-influence/strike.sh):
# r-test ad_5MW_GSPotent (one GS member along the tower, 9.16 rpm, dt 0.0125 s) with the member's bottom diameter (GSMDia1) scaled by F
# (default 6.5: strike at t = 1.025 s; 5 never strikes; any factor on the top diameter >= 3 strikes at t = 0 at the blade roots) and TMax 4 s, so that a blade strikes the member when it passes the bottom, some
# steps into the run (not at t = 0). Runs aerodyn_driver with the default (kernel) and OFK_GS=fortran (the pin's body,
# twice) and checks: both abort (rc /= 0), same "Generalized support structure strike." message and warning, same stdout
# after masking wall-clock text and the Kokkos/[ofk] banner, same output files (cmpdir.py), and prints the abort time.
#   tests/gs-influence/strike_gs.sh <build tree> <work dir> [F]
set -u
KO=$1; W=$2; F=${3:-6.5}
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test
EXE=$KO/modules/aerodyn/aerodyn_driver
rm -rf $W; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast
for x in $RT/glue-codes/openfast/5MW_Baseline; do ln -sfn $x $W/r/glue-codes/openfast/; done
cp -rL $RT/modules/aerodyn/ad_5MW_GSPotent $W/r/modules/aerodyn/case; ln -sfn r/modules/aerodyn/case $W/case
rm -f $W/case/*.outb
python3 -I - $W/case $F <<'EOF'
import sys
d, F = sys.argv[1], float(sys.argv[2])
f = d + '/AeroDyn.dat'
L = open(f).read().split('\n')
i = [k for k, l in enumerate(L) if len(l.split()) > 1 and l.split()[1] == 'NumGSMembers'][0]
n = int(L[i].split()[0])
for k in range(i + 3, i + 3 + n):
    c = L[k].split()
    c[3] = repr(float(c[3]) * F)   # bottom diameter only: a larger top diameter reaches the blade roots at t = 0
    L[k] = '  '.join(c)
open(f, 'w').write('\n'.join(L))
EOF
sed -i -E "0,/^( *)[0-9.eE+-]+( +TMax)/s//\14\2/" $W/case/ad_driver.dvr
for v in gs fortran fortran2; do
  rm -rf $W/r/modules/aerodyn/$v; cp -r $W/r/modules/aerodyn/case $W/r/modules/aerodyn/$v; ln -sfn r/modules/aerodyn/$v $W/$v
  e="OFK_MODE=${OFK_SYS_MODE:-strict} OMP_NUM_THREADS=1"; [ $v != gs ] && e="$e OFK_GS=fortran"
  ( cd $W/$v && env $e $EXE ad_driver.dvr > stdout.log 2>&1; echo $? > rc )
  grep -vE 'Date:|Time|Ratio|CPU|[0-9]{2}:[0-9]{2}:[0-9]{2}|^Kokkos::|^  In general|^  For (best|unit)|^\[ofk|^ *$' $W/$v/stdout.log > $W/$v.stdout.masked
done
H=$R/tests/wake-wind
s1=$(grep -c 'Generalized support structure strike' $W/gs/stdout.log); s2=$(grep -c 'Generalized support structure strike' $W/fortran/stdout.log)
cmp -s $W/gs.stdout.masked $W/fortran.stdout.masked && so=SAME || so=DIFFERENT
cmp -s $W/fortran.stdout.masked $W/fortran2.stdout.masked && sr=SAME || sr=DIFFERENT
# abort step: the driver fills the .outb rows after the abort with the last computed row
ab() { python3 -I - $R/deps/openfast/reg_tests/lib $1/ad_driver.outb <<'PY'
import sys; sys.path.insert(0, sys.argv[1])
from fast_io import load_output
import numpy as np
d = load_output(sys.argv[2])[0]
k = next((i for i in range(1, len(d)) if all(np.array_equal(d[j, 1:], d[i - 1, 1:]) for j in range(i, len(d)))), len(d))
print(f"last computed row {k - 1} (t = {d[k - 1, 0]:.4f} s) of {len(d)}")
PY
}
t1=$(ab $W/gs 2>&1); t2=$(ab $W/fortran 2>&1)
echo "strike F=$F: rc kernel $(cat $W/gs/rc) fortran $(cat $W/fortran/rc); 'Generalized support structure strike' lines $s1 / $s2; abort: '$t1' / '$t2'; in: $(grep -m1 -oE '^ *Dvr_[A-Za-z]+[^ ]*' $W/gs/stdout.log) / $(grep -m1 -oE '^ *Dvr_[A-Za-z]+[^ ]*' $W/fortran/stdout.log); .out* bytes $(cat $W/gs/*.out* 2>/dev/null | wc -c) / $(cat $W/fortran/*.out* 2>/dev/null | wc -c)"
echo "strike stdout (masked) kernel vs fortran: $so (fortran vs fortran: $sr); outputs kernel vs fortran: $(python3 -I $H/cmpdir.py $W/gs $W/fortran --log $W/cmp.log) [files differ masked]"

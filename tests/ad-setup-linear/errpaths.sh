#!/bin/bash
# Unit ad-setup-linear, error-path gate (phase 2): invalid AeroDyn decks for the validation branches
# that phase 2 brought into C++ (general support structure in ValidateInputData / ParsePrimaryFileInfo,
# tower-table check). Each variant is a copy of r-test ad_5MW_GSPotent with one edit; pin and overlay
# aerodyn_driver run it, and the exit code plus every line mentioning an error/warning are compared.
#   tests/ad-setup-linear/errpaths.sh <pin build> <overlay build> <work dir>
# One verdict line per variant, then a summary line.
set -u
P=$1; O=$2; W=$3
R=$(cd "$(dirname "$0")/../.." && pwd); SRC=$R/deps/openfast/reg_tests/r-test/modules/aerodyn/ad_5MW_GSPotent
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OMP_NUM_THREADS=1 OFK_MODE=strict
# name|sed script applied to AeroDyn.dat (line numbers of the r-test deck)
VARIANTS=(
 "gspotent_bad|10s/^1 /7 /"
 "gsshadow_bad|11s/^0 /9 /"
 "joints_one|106s/^2 /1 /;110d"
 "joint_neg|109s/^1 /-1/"
 "joint_dup|110s/^2 /1 /"
 "members_neg|112s/^1 /-1/;115d"
 "members_zero_warn|112s/^1 /0 /;115d"
 "member_dup2|112s/^1 /2 /;115p"
 "mjoint_neg|115s/^1              1 /1              -1/"
 "mjoint_same|115s/^1              1            2 /1              1            1 /"
 "mdia1_neg|115s/6.0000000E+00/-6.000000E+00/"
 "mdia1_zero|115s/6.0000000E+00/0.0000000E+00/"
 "mdia2_neg|115s/3.8117400E+00/-3.811740E+00/"
 "mcd_neg|115s/1.0000000E+00 1.0000000E+00 1.0000000E-01/-1.000000E+00 1.0000000E+00 1.0000000E-01/"
 "mti_neg|115s/1.0000000E-01 1.0000000E-01 7.3/-1.000000E-01 1.0000000E-01 7.3/"
 "eames_ti_low|11s/^0 /2 /;115s/1.0000000E-01 1.0000000E-01 7.3/1.0000000E-02 1.0000000E-01 7.3/"
 "eames_ti_warn|11s/^0 /2 /;115s/1.0000000E-01 1.0000000E-01 7.3/5.0000000E-01 1.0000000E-01 7.3/"
 "twr_diam_neg|7s/^0 /1 /;93s/^\([^ ]*  *\)\([0-9]\)/\1-\2/"
)
pass=0; fail=0
for v in "${VARIANTS[@]}"; do
  n=${v%%|*}; s=${v#*|}
  for t in pin ov; do
    # decks use ../../../glue-codes/openfast/5MW_Baseline: mirror the r-test layout
    mkdir -p $W/$t/glue-codes/openfast; ln -sfn $R/deps/openfast/reg_tests/r-test/glue-codes/openfast/5MW_Baseline $W/$t/glue-codes/openfast/5MW_Baseline
    d=$W/$t/modules/aerodyn/$n; rm -rf $d; mkdir -p $d; cp -rL $SRC/. $d/
    sed -i "$s" $d/AeroDyn.dat
    sed -i -E 's/^ *[0-9.]+ +TMax/   0.2   TMax/' $d/ad_driver.dvr
    tree=$P; [ $t = ov ] && tree=$O
    ( cd $d && timeout 600 $tree/modules/aerodyn/aerodyn_driver ad_driver.dvr > run.log 2>&1; echo $? > rc )
    grep -iE 'error|warn|fatal|abort|invalid|must|cannot|negative' $d/run.log | sed "s#$W/$t/#W/#g" > $d/msg
  done
  a=$W/pin/modules/aerodyn/$n; b=$W/ov/modules/aerodyn/$n
  rp=$(cat $a/rc); ro=$(cat $b/rc); nm=$(wc -l < $a/msg)
  if [ "$rp" = "$ro" ] && cmp -s $a/msg $b/msg && [ "$nm" -gt 0 ]; then
    echo "errpath $n: PASS (rc $rp, $nm message lines identical; first: $(head -1 $a/msg | cut -c1-110))"; pass=$((pass+1))
  else
    echo "errpath $n: FAIL (rc pin $rp ov $ro; msg lines pin $nm ov $(wc -l < $b/msg))"; fail=$((fail+1))
  fi
done
echo "errpaths: $pass PASS, $fail FAIL"

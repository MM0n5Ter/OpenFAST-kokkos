#!/bin/bash
# Unit ad-glue: resid_test (AD_CalcConstrStateResidual, Fortran glue against C++ glue) on a copy of r-test ad_BAR_SineMotion.
#   tests/ad-glue/resid.sh <build tree> <work dir>
set -u
KO=$1; W=$2
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test/modules/aerodyn
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
rm -rf $W; mkdir -p $W; ln -sfn $RT/BAR_Baseline $W/BAR_Baseline; cp -rL $RT/ad_BAR_SineMotion $W/case
( cd $W/case && OFK_MODE=strict OMP_NUM_THREADS=1 $KO/ofk_ad_glue_resid_test ad_driver.dvr > stdout.log 2>&1; echo $? > rc )
l=$(grep '^resid_test: phi' $W/case/stdout.log)
if [ "$(cat $W/case/rc)" = 0 ] && grep -q '^resid_test: PASS' $W/case/stdout.log; then echo "L0 adg resid: PASS ($l)"; else echo "L0 adg resid: FAIL (rc $(cat $W/case/rc); $l)"; tail -3 $W/case/stdout.log; exit 1; fi

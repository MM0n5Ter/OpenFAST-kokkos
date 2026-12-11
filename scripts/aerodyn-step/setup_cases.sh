#!/bin/bash
# aerodyn-step analysis (notes/aerodyn-step-placement.md section 2): copy the profile cases out of the pin's
# r-test into $C (mirrors the r-test layout so relative paths resolve), lengthen the short AD-driver
# cases so a 1 kHz sampler gets enough samples, and drop in the DISCON controller from a built tree.
#   setup_cases.sh <cases dir> <build tree that built regression_test_controllers>
set -euo pipefail
C=$1; BT=$2
R=$(cd "$(dirname "$0")/../.." && pwd)/deps/openfast/reg_tests/r-test
G=$C/r-test/glue-codes/openfast; M=$C/r-test/modules/aerodyn
mkdir -p $G $M
for d in 5MW_Baseline 5MW_Land_DLL_WTurb MHK_RM1_Fixed AWT27 AWT_YFix_WSt; do rm -rf $G/$d; cp -r $R/glue-codes/openfast/$d $G/; done
for d in ad_5MW_GSPotent ad_MHK_RM1_Fixed; do rm -rf $M/$d; cp -r $R/modules/aerodyn/$d $M/; done
cp $BT/reg_tests/glue-codes/openfast/5MW_Baseline/ServoData/DISCON.dll $G/5MW_Baseline/ServoData/
# TMax: ad_5MW_GSPotent 30 s -> 120 s (9600 steps), ad_MHK_RM1_Fixed 60 s -> 600 s (6000 steps)
sed -i -E 's/^(\s*)30(\s+TMax)/\1120\2/' $M/ad_5MW_GSPotent/ad_driver.dvr
sed -i -E 's/^(\s*)60(\s+TMax)/\1600\2/' $M/ad_MHK_RM1_Fixed/ad_driver.dvr
# OLAF: the unit-4 case bar-r8-tree (300 steps), as in notes/olaf-unit4.md section 1
mkdir -p $C/olaf; rm -rf $C/olaf/bar-r8-tree
cp -r $(dirname "$0")/../../../opt/build/iv-cases/bar-r8-tree $C/olaf/ 2>/dev/null || cp -r /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/iv-cases/bar-r8-tree $C/olaf/
ln -sfn /weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build/iv-cases/BAR_Baseline $C/olaf/BAR_Baseline
grep -H -E 'TMax' $M/*/ad_driver.dvr | cut -c1-90

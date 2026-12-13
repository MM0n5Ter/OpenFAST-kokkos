#!/bin/bash
# Unit 5 S1 second item: poison and control runs (proof that a wake-wind slice is unread, both directions).
# Needs a tree built from a COPY of src/ patched with tests/ad-wind/poison_patch.py (OFK_ADW_POISON letters, see there).
# Each case runs in ONE binary, OFK_MODE=strict, 1 thread: unpoisoned (ref) and once per poison set. Every output file
# (tests/wake-wind/cmpdir.py: .outb, .out, every VTK incl. grids, .sum, .ech; run date/time masked) is compared with ref.
#   AB (both proof slices): must be byte-identical (PASS) on every case;
#   X (live grids of AD_CalcOutput), Y (LL of u(i>=2)), Z (panels of u(i>=2)): controls, must CHANGE outputs where the
#   slice exists and is live (X: cases with grid output; Z: cases with source panels; Y: every OLAF case).
# Cases: 4b's l0_ww.sh BAR variants (built by l0_ww.sh with a no-op driver), the r-test ad_*OLAF and the glue cases with
# Wake_Mod = 3 (grep of the r-test inputs: also MHK_RM1_Floating_MR and 5MW_MRSemi_DLL_WSt_WavesIrr).
#   tests/ad-wind/poison.sh <poison tree> <work dir> [case ...]
set -u
KO=$1; W=$2; shift 2
R=$(cd "$(dirname "$0")/../.." && pwd); RT=$R/deps/openfast/reg_tests/r-test; H=$R/tests/wake-wind
AD=$KO/modules/aerodyn/aerodyn_driver; OF=$KO/glue-codes/openfast/openfast
LOG=$W/poison.log; mkdir -p $W/r/modules/aerodyn $W/r/glue-codes/openfast; : > $LOG
ln -sfn r/modules/aerodyn $W/ad; ln -sfn r/glue-codes/openfast $W/glue
for x in $RT/modules/aerodyn/*; do ln -sfn $x $W/ad/; done
for x in $RT/glue-codes/openfast/*; do ln -sfn $x $W/glue/; done
ln -sfn ${OFK_BASELINE:-$KO/reg_tests/glue-codes/openfast/5MW_Baseline} $W/glue/5MW_Baseline
bash $H/l0_ww.sh /bin/true $W/ww > /dev/null 2>&1   # builds the 11 BAR variants in $W/ww/cases (no runs)
for x in $W/ww/cases/*; do [ -d $x ] && [ ! -L $x ] && ln -sfn $x $W/ad/ww_$(basename $x); done
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
export OFK_MODE=strict OMP_NUM_THREADS=1
NP=${OFK_NP:-1}
CASES=${*:-ww_base ww_grid3d ww_quad ww_g0 ww_g2 ww_fw0 ww_fwlive ww_srcpnl ww_dtfvw ww_gedge ww_gend \
  ad_B1n2_OLAF ad_BAR_OLAF ad_BAR_OLAF_RegFunctionPart2 ad_EllipticalWingInf_OLAF ad_HelicalWakeInf_OLAF ad_Kite_OLAF \
  ad_QuadRotor_OLAF ad_Sphere_OLAF ad_VerticalAxis_OLAF 5MW_Land_QuadRotor_DLL_WSt_OLAF HelicalWake_OLAF EllipticalWing_OLAF \
  MHK_RM1_Floating_MR 5MW_MRSemi_DLL_WSt_WavesIrr}
SETS=${OFK_POISON_SETS:-AB X Y Z}
run() {  # run <case> <tag> [env...]
  local c=$1 t=$2 k exe in; shift 2
  case $c in ad_*|ww_*) k=ad; exe=$AD;; *) k=glue; exe=$OF;; esac
  local o=$W/$k/$c.$t; rm -rf $o; cp -rL $W/$k/$c $o; touch $o/.start
  case $k in ad) in=$(cd $o && ls *.dvr | head -1);; *) in=$c.fst;; esac
  ( cd $o && env "$@" "$exe" $in > stdout.log 2>&1; echo $? > rc )
}
throttle() { while [ $(jobs -rp | wc -l) -ge $NP ]; do wait -n; done; }
for c in $CASES; do
  throttle; run $c ref &
  for s in $SETS; do throttle; run $c p$s OFK_ADW_POISON=$s & done
done
wait
nfail=0
for c in $CASES; do
  case $c in ad_*|ww_*) k=ad;; *) k=glue;; esac
  A=$W/$k/$c.ref; ng=$(find $A -name '*Grid*.vtk' -newer $A/.start | wc -l); nv=$(find $A -name '*.vtk' -newer $A/.start | wc -l)
  for s in $SETS; do
    B=$W/$k/$c.p$s; echo "=== $c $s" >> $LOG
    read n bad msk < <(python3 -I $H/cmpdir.py $A $B --log $LOG)
    r="$(cat $A/rc)/$(cat $B/rc)"
    if [ $s = AB ]; then
      v=PASS; { [ "$r" = 0/0 ] && [ "$bad" = 0 ]; } || { v=FAIL; nfail=$((nfail+1)); }
      echo "POISON $c $s: $v (rc $r; $bad of $n files differ, $msk equal after date mask; $nv vtk, $ng grid vtk)"
    else
      v=UNCHANGED; [ "$bad" != 0 ] || [ "$r" != 0/0 ] && v=CHANGED
      echo "CONTROL $c $s: $v (rc $r; $bad of $n files differ; $nv vtk, $ng grid vtk)"
    fi
  done
done
echo "poison: $([ $nfail = 0 ] && echo PASS || echo FAIL) ($nfail failing AB cases)"
exit $((nfail > 0))

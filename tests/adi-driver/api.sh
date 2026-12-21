#!/bin/bash
# Unit adi-driver: A1 and A3, one verdict line each.
#  A1: `_MOD_` symbols of libadilib.a, libaerodyn_driver_subs.a, libaerodynlib.a: none of the pin's disappears in the off
#      and omp trees; the off tree has exactly the pin's list.
#  A3: dynamic symbols of libaerodyn_inflow_c_binding.so: every exported symbol of the pin is exported by the port with
#      the same type; the 12 ADI_C_* entry points are present; new exports are listed by family (ofk_*, Kokkos, C++
#      runtime/std, other). The ABI (argument lists) of the bind(C) routines is that of the unchanged source file
#      AeroDyn_Inflow_C_Binding.f90 (diff against the pin printed).
#   tests/adi-driver/api.sh <pin tree> <off tree> <omp tree> <work dir>
set -u
PIN=$1; OFF=$2; OMP=$3; W=$4; mkdir -p $W
R=$(cd "$(dirname "$0")/../.." && pwd)
rc=0
for lib in modules/aerodyn/libadilib.a modules/aerodyn/libaerodyn_driver_subs.a modules/aerodyn/libaerodynlib.a; do
  n=$(basename $lib .a)
  for t in PIN OFF OMP; do
    eval d=\$$t
    nm $d/$lib 2>/dev/null | awk '$2 ~ /^[TDBR]$/ && $3 ~ /_MOD_/ {print $3}' | sort -u > $W/$n.$t.mod
  done
  miss_off=$(comm -23 $W/$n.PIN.mod $W/$n.OFF.mod | wc -l); add_off=$(comm -13 $W/$n.PIN.mod $W/$n.OFF.mod | wc -l)
  miss_omp=$(comm -23 $W/$n.PIN.mod $W/$n.OMP.mod | wc -l); add_omp=$(comm -13 $W/$n.PIN.mod $W/$n.OMP.mod | wc -l)
  v=PASS; { [ $miss_off = 0 ] && [ $add_off = 0 ] && [ $miss_omp = 0 ] && [ -s $W/$n.PIN.mod ]; } || { v=FAIL; rc=1; }
  echo "A1 $n: $v (pin $(wc -l < $W/$n.PIN.mod) _MOD_; off missing $miss_off added $add_off; omp missing $miss_omp added $add_omp: $(comm -13 $W/$n.PIN.mod $W/$n.OMP.mod | sed 's/.*_MOD_//' | tr '\n' ' '))"
done
so=modules/aerodyn/libaerodyn_inflow_c_binding.so
for t in PIN OMP; do eval d=\$$t; nm -D --defined-only $d/$so | awk '{print $3, $2}' | sort -u > $W/so.$t; done
miss=$(join -v1 $W/so.PIN $W/so.OMP | wc -l)
typ=$(join $W/so.PIN $W/so.OMP | awk '$2 != $3' | wc -l)
nadi=$(grep -c '^ADI_C_[A-Za-z_]* T$' $W/so.OMP)
comm -13 <(cut -d' ' -f1 $W/so.PIN) <(cut -d' ' -f1 $W/so.OMP) > $W/so.new
nofk=$(grep -c '^ofk_' $W/so.new); nkk=$(grep -c 'Kokkos' $W/so.new); nstd=$(grep -v 'Kokkos' $W/so.new | grep -cE '^_ZN?K?St|^_ZNKSt|^_ZTVN?St|^_ZTSN?St|^_ZTIN?St|^_ZGVZN?St|^_ZThn|^_ZNSt|^_ZSt|^_ZN9__gnu_cxx|^_ZTV|^_ZTI|^_ZTS')
noth=$(grep -v '^ofk_' $W/so.new | grep -v Kokkos | grep -vE '^_ZN?K?St|^_ZNKSt|^_ZTVN?St|^_ZTSN?St|^_ZTIN?St|^_ZGVZN?St|^_ZThn|^_ZNSt|^_ZSt|^_ZN9__gnu_cxx|^_ZTV|^_ZTI|^_ZTS' > $W/so.other; wc -l < $W/so.other)
src=$(diff -q $R/deps/openfast/modules/aerodyn/src/AeroDyn_Inflow_C_Binding.f90 $R/src/modules/aerodyn/src/AeroDyn_Inflow_C_Binding.f90 2>/dev/null >/dev/null && echo unchanged || { [ -f $R/src/modules/aerodyn/src/AeroDyn_Inflow_C_Binding.f90 ] && echo CHANGED || echo "not overlaid (pin's file)"; })
v=PASS; { [ $miss = 0 ] && [ $typ = 0 ] && [ $nadi = 12 ]; } || { v=FAIL; rc=1; }
echo "A3 libaerodyn_inflow_c_binding.so: $v (pin $(wc -l < $W/so.PIN) exports, missing $miss, type changed $typ; ADI_C_* $nadi/12; new: ofk_* $nofk, Kokkos $nkk, C++ std/runtime $nstd, other $noth ($W/so.other); C binding source: $src)"
exit $rc

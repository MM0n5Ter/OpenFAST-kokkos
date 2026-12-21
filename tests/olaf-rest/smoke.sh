#!/bin/bash
# Unit olaf-rest smoke system check: the pin's aerodyn_driver against the overlay's (OFK_MODE=strict, C++ glue on) on
# the r-test OLAF decks ad_BAR_OLAF, ad_B1n2_OLAF, ad_EllipticalWingInf_OLAF, ad_Kite_OLAF. Text output at full
# precision (ES24.16E3), compared byte for byte from line 8 (lines 1-7: banner with version and date); every VTK file
# compared byte for byte. One verdict line per deck.
#   smoke.sh <pin aerodyn_driver> <port aerodyn_driver> <work dir> [deck ...]
# A deck glue:<name> runs the r-test OpenFAST glue deck <name> with the openfast of the same two build trees
# (<tree>/glue-codes/openfast/openfast).
set -u
PIN=$1; PORT=$2; W=$3; shift 3
RT=$(cd "$(dirname "$0")/../.." && pwd)/deps/openfast/reg_tests/r-test/modules/aerodyn
RG=$(cd "$(dirname "$0")/../.." && pwd)/deps/openfast/reg_tests/r-test/glue-codes/openfast
mkdir -p $W; for x in $RT/*; do [ -e $W/$(basename $x) ] || ln -sfn $x $W/; done
PINOF=${PIN%/modules/aerodyn/aerodyn_driver}/glue-codes/openfast/openfast
PORTOF=${PORT%/modules/aerodyn/aerodyn_driver}/glue-codes/openfast/openfast
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
rc=0
for deck in ${*:-ad_BAR_OLAF ad_B1n2_OLAF ad_EllipticalWingInf_OLAF ad_Kite_OLAF}; do
  name=${deck#glue:}
  for side in pin port; do
    d=$W/$name-$side; rm -rf $d
    if [ "$name" != "$deck" ]; then
      cp -rL $RG/$name $d 2>/dev/null; rm -f $d/*.outb $d/*.out $d/*.ech; dv=$d/$name.fst
      bin=$PORTOF; [ $side = pin ] && bin=$PINOF
    else
      cp -rL $RT/$deck $d; rm -f $d/*.outb $d/*.out $d/*.ech; dv=$(ls $d/*.dvr | head -1)
      bin=$PORT; [ $side = pin ] && bin=$PIN
    fi
    sed -i -E 's/^ *"[A-Z0-9.]+"( +OutFmt)/"ES24.16E3"\1/; s/^ *[0-9]( +OutFileFmt)/1\1/' $dv
    (cd $d && OFK_MODE=strict OMP_NUM_THREADS=1 $bin $(basename $dv) > run.log 2>&1); echo "$?" > $d/rc
  done
  A=$W/$name-pin; B=$W/$name-port
  p=$(ls $A/*.out 2>/dev/null | head -1); q=$(ls $B/*.out 2>/dev/null | head -1)
  if [ -z "$p" ] || [ -z "$q" ] || [ "$(cat $A/rc)" != 0 ] || [ "$(cat $B/rc)" != 0 ]; then
    echo "SMOKE $deck: RUN FAILED (rc pin $(cat $A/rc), port $(cat $B/rc))"; rc=1; continue; fi
  n=$(wc -l < "$p")
  if cmp -s <(tail -n +8 "$p") <(tail -n +8 "$q"); then t="out identical from line 8 ($n lines)"; else t="out DIFFERS ($(diff <(tail -n +8 "$p") <(tail -n +8 "$q") | grep -c '^<') lines)"; rc=1; fi
  nv=0; dv=0
  while read -r f; do nv=$((nv+1)); cmp -s "$A/$f" "$B/$f" || dv=$((dv+1)); done < <(cd $A && find . -name '*.vtk' | sort)
  nb=$(cd $B && find . -name '*.vtk' | wc -l); [ $nb = $nv ] || dv=$((dv+1))
  [ $dv = 0 ] || rc=1
  grep -q 'OFK_MODE=strict' $B/run.log || { t="$t (port log has no OFK_MODE line)"; rc=1; }
  echo "SMOKE $deck: $t; vtk $((nv-dv))/$nv identical (port has $nb)"
done
exit $rc

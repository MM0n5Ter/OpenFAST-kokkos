#!/bin/bash
# Smoke system check of unit wake-convection: ad_BAR_OLAF (r-test copy, text output at full precision, VTK off) with
# the pin's aerodyn_driver and the overlay's, OFK_MODE=strict and fast; the .out files compared byte for byte from
# line 8 (lines 1-7: banner with version and date). Extra decks (same copy, one input changed): rk4 (IntMethod=1),
# frozen (nNWPanelsFree=20 < nNWPanels=35, nFWPanelsFree=0), fwstart (FreeWakeStart=2.0 inside the run). One verdict line per deck.
#   smoke_bar.sh <pin aerodyn_driver> <port aerodyn_driver> <work dir>
set -u
PIN=$1; PORT=$2; W=$3
SRC=$(cd "$(dirname "$0")/../.." && pwd)/deps/openfast/reg_tests/r-test/modules/aerodyn
mkdir -p $W; ln -sfn $SRC/BAR_Baseline $W/BAR_Baseline
rc=0
for deck in ${DECKS:-base rk4 frozen fwstart}; do
  for side in pin strict fast; do
    d=$W/$deck-$side; rm -rf $d; cp -r $SRC/ad_BAR_OLAF $d; rm -f $d/*.outb $d/*.out $d/*.ech
    sed -i -E 's/^"ES15\.8E2"( +OutFmt)/"ES24.16E3"\1/; s/^2( +OutFileFmt)/1\1/' $d/ad_driver.dvr
    sed -i -E 's/^2( +WrVTk)/0\1/' $d/OLAF.dat
    case $deck in
      rk4)     sed -i -E 's/^default( +IntMethod)/1\1/' $d/OLAF.dat ;;
      frozen)  sed -i -E 's/^default( nNWPanelsFree)/20\1/; s/^10( +nFWPanelsFree)/0\1/' $d/OLAF.dat ;;  # a fixed NW needs no free FW (FVW_IO)
      fwstart) sed -i -E 's/^default( +FreeWakeStart)/2.0\1/' $d/OLAF.dat ;;
    esac
    bin=$PORT; [ $side = pin ] && bin=$PIN
    (cd $d && OFK_MODE=$side OMP_NUM_THREADS=4 OMP_PROC_BIND=false $bin ad_driver.dvr > run.log 2>&1); echo "$?" > $d/rc
  done
  p=$(ls $W/$deck-pin/*.out 2>/dev/null | head -1)
  msg=""
  for side in strict fast; do
    q=$(ls $W/$deck-$side/*.out 2>/dev/null | head -1)
    if [ -z "$p" ] || [ -z "$q" ] || [ "$(cat $W/$deck-pin/rc)" != 0 ] || [ "$(cat $W/$deck-$side/rc)" != 0 ]; then
      msg="$msg $side: RUN FAILED (rc pin $(cat $W/$deck-pin/rc), port $(cat $W/$deck-$side/rc));"; rc=1; continue
    fi
    n=$(wc -l < "$p")
    if cmp -s <(tail -n +8 "$p") <(tail -n +8 "$q"); then msg="$msg $side: identical from line 8 ($n lines);"
    else msg="$msg $side: DIFFERS ($(diff <(tail -n +8 "$p") <(tail -n +8 "$q") | grep -c '^<') lines);"; rc=1; fi
  done
  grep -q 'OFK_MODE=strict' $W/$deck-strict/run.log || { msg="$msg (port log has no OFK_MODE line: kernels not reached?)"; rc=1; }
  echo "SMOKE $deck:$msg"
done
exit $rc

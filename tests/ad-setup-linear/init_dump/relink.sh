#!/bin/bash
# Relink a tree's aerodyn_driver (or openfast) with the AD_Init dump wrapper, into <out>; the tree is only read.
#   relink.sh <build tree> <out exe> [driver|openfast]
set -eu
T=$1; OUT=$2; K=${3:-driver}
D=$(cd "$(dirname "$0")" && pwd)
module load gcc/12.3.0 openblas/0.3.28 >/dev/null 2>&1 || true
tmp=$(mktemp -d); trap 'rm -rf $tmp' EXIT
FF=$(grep '^Fortran_FLAGS' $T/modules/aerodyn/CMakeFiles/aerodynlib.dir/flags.make | cut -d= -f2-)
FF=$(echo "$FF" | sed -E "s/-J *[^ ]+//g")
FD=$(grep '^Fortran_DEFINES' $T/modules/aerodyn/CMakeFiles/aerodynlib.dir/flags.make | cut -d= -f2-)
gfortran $FF $FD -I$T/ftnmods -c $D/dump_ad_init.f90 -o $tmp/dump.o
gcc -O2 -c $D/wrap.c -o $tmp/wrap.o
if [ $K = driver ]; then dir=$T/modules/aerodyn; tgt=aerodyn_driver; else dir=$T/glue-codes/openfast; tgt=openfast; fi
cmd=$(cat $dir/CMakeFiles/$tgt.dir/link.txt)
cmd=${cmd/ -o $tgt / -o $OUT $tmp/dump.o $tmp/wrap.o -Wl,--wrap=__aerodyn_MOD_ad_init }
( cd $dir && eval "$cmd" )
nm $OUT | grep -q __wrap___aerodyn_MOD_ad_init && echo "relink OK: $OUT"

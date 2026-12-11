#!/bin/bash
# Unit bemt-inputs, R7 at L0: two processes (and 1 vs 8 OpenMP threads, which the serial kernels must ignore)
# give the same strict-variant outputs, bit for bit (md5 of OFK_L0_DUMP).  r7.sh <l0_bi> <dir>
set -e
exe=$1; d=$2; mkdir -p $d
OMP_NUM_THREADS=1 OFK_L0_SEED=5 OFK_L0_CASES=100 OFK_L0_DUMP=$d/a.bin $exe > $d/a.log
OMP_NUM_THREADS=8 OFK_L0_SEED=5 OFK_L0_CASES=100 OFK_L0_DUMP=$d/b.bin $exe > $d/b.log
a=$(md5sum < $d/a.bin); b=$(md5sum < $d/b.bin)
echo "r7: $a | $b"
[ "$a" = "$b" ] && echo "r7: PASS" || { echo "r7: FAIL"; exit 1; }

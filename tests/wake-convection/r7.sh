#!/bin/bash
# R7 at L0: the port's outputs (strict and fast, every case) dumped at 1, 4 and 8 OpenMP threads and in two processes
# at 8 threads must be byte-identical; empty dumps are rejected. One verdict line.
set -u
bin=$1; dir=$2; mkdir -p "$dir"
for run in t1 t4 t8 t8b; do
  n=${run#t}; n=${n%b}
  OFK_L0_SEED=5 OMP_NUM_THREADS=$n OMP_PROC_BIND=false OFK_L0_DUMP="$dir/$run.bin" "$bin" > "$dir/$run.log" 2>&1 || { echo "FAIL: R7 run $run (see $dir/$run.log)"; exit 1; }
done
sz=$(stat -c %s "$dir/t1.bin")
[ "$sz" -gt 1000 ] || { echo "FAIL: R7 dump too small ($sz bytes)"; exit 1; }
n=$(md5sum "$dir"/t1.bin "$dir"/t4.bin "$dir"/t8.bin "$dir"/t8b.bin | awk '{print $1}' | sort -u | wc -l)
if [ "$n" = 1 ]; then echo "PASS: R7 L0 dumps identical at 1/4/8 threads and across 2 processes ($sz bytes each)"; else echo "FAIL: R7 dumps differ ($n distinct)"; exit 1; fi

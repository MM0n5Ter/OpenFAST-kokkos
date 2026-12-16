#!/bin/bash
# One benchmark run: one case, one build tree, one configuration -> a self-contained run directory (notes/benchmarks.md §2).
#   benchmarks/run.sh <benchmark dir> <tree> <label> [ENV=VALUE ...]
#     <benchmark dir>/input/        the deck (never changed here); input/CMD holds the command line after the executable,
#                                   first word = aerodyn_driver | openfast, e.g. "aerodyn_driver ad_driver.dvr"
#     <tree>                        a tree built by tools/openfast-build.sh (pin or overlay)
#     <label>                       run name, e.g. pin-omp1, port-strict-omp8, port-fast-h100
#   Writes <benchmark dir>/runs/<label>/: a copy of the deck, cmd.txt, stdout.log, rc, time.txt (wall seconds), node.txt,
#   input.sha256 (checksums of the deck as run: equal across runs proves the same input).
set -u
D=$(cd "$1" && pwd); T=$(cd "$2" && pwd); L=$3; shift 3
source /etc/profile.d/zz-dsai_lmod.sh >/dev/null 2>&1; module load gcc/12.3.0 cuda/12.3.0 openblas/0.3.28 >/dev/null 2>&1
read -r exe args < "$D/input/CMD" || { echo "no $D/input/CMD"; exit 2; }
case $exe in aerodyn_driver) X=$T/modules/aerodyn/aerodyn_driver;; openfast) X=$T/glue-codes/openfast/openfast;; *) echo "unknown executable $exe"; exit 2;; esac
[ -x "$X" ] || { echo "not built: $X"; exit 2; }
O=$D/runs/$L; rm -rf "$O"; mkdir -p "$D/runs"; cp -rL "$D/input" "$O"
( cd "$O" && find . -type f ! -name CMD | sort | xargs sha256sum > ../$L.input.sha256 ); mv "$D/runs/$L.input.sha256" "$O/input.sha256"
{ echo "tree: $T"; echo "repo commit: $(git -C "$(dirname "$0")/.." rev-parse --short HEAD)"; echo "command: env $* $X $args"; } > "$O/cmd.txt"
{ hostname; lscpu | grep 'Model name'; nvidia-smi -L 2>/dev/null; echo "OMP_NUM_THREADS=${OMP_NUM_THREADS:-unset}"; } > "$O/node.txt"
t0=$(date +%s.%N)
( cd "$O" && env "$@" "$X" $args > stdout.log 2>&1; echo $? > rc )
t1=$(date +%s.%N)
python3 -c "print('%.3f' % ($t1 - $t0))" > "$O/time.txt"
echo "run $L: rc $(cat "$O/rc"), $(cat "$O/time.txt") s, $(find "$O" -name '*.outb' -o -name '*.out' | wc -l) output files"

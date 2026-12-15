#!/bin/bash -l
#SBATCH --job-name=ofk-ua-cpu
#SBATCH --partition=interactive
#SBATCH --cpus-per-task=8
#SBATCH --mem=8G
#SBATCH --time=00:20:00

# Submit with paths to the frozen and production executables, then a shared results directory.
set -euo pipefail
if [[ $# -ne 3 || ${SLURM_CPUS_PER_TASK:-0} -lt 8 ]]; then
    echo "Usage: sbatch discovery-cpu.sh PIN_EXE PORT_EXE RESULTS_DIR (at least 8 CPUs)" >&2
    exit 2
fi
repo=${UA_REPO:-$SLURM_SUBMIT_DIR}
pin=$(realpath "$1")
port=$(realpath "$2")
mkdir -p "$3"
out=$(realpath "$3")
# The original 12,000-step sweep used shared scratch; the size sweep used node-local storage.
shared=$(mktemp -d "$out/ua-shared.XXXXXX")
local_tmp=$(mktemp -d "${SLURM_TMPDIR:-/tmp}/ua-local.XXXXXX")
trap 'rm -rf -- "$shared" "$local_tmp"' EXIT
module load gcc/13.1.0 openblas/dynamic/0.3.18
export OMP_PROC_BIND=false OPENBLAS_NUM_THREADS=1
failed=0
measure() {
    local gate=$1 cycles=$2 repeats=$3 threads=$4
    python3 "$repo/tests/unsteadyaero/time_drivers.py" --pin "$pin" --port "$port" \
        --models 2 3 4 5 6 7 --amplitude 2 --cycles "$cycles" --repeats "$repeats" --threads "$threads" \
        --require-identical --gate "$gate" --output "$out/$gate-$cycles-$threads.json" || failed=1
}
export TMPDIR=$local_tmp
measure P4 1 7 1
measure P2 1000 7 1
export TMPDIR=$shared
for threads in 1 4 8; do
    measure P2 200 5 "$threads"
done
exit "$failed"

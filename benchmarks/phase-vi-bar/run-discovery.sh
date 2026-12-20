#!/bin/bash -l
#SBATCH --cpus-per-task=8
#SBATCH --mem=16G
#SBATCH --time=00:40:00
#SBATCH --job-name=b3-rotors
set -eo pipefail
module load gcc/13.1.0 cmake/4.4.3 openblas/dynamic/0.3.18
if [[ $1 != cpu ]]; then
    module load cuda12.8/toolkit/12.8.1
    nvidia-smi -L
fi
repo=${B3_SOURCE:-"$PWD/source"}
pin=${B3_PIN:-"$repo/deps/openfast"}
scripts=${B3_SCRIPTS:-"$repo/benchmarks/phase-vi-bar"}
work="$1-${SLURM_JOB_ID}"
python3 "$scripts/run.py" "$work" --repo "$repo" --pin "$pin" --device "$1"
python3 "$scripts/metrics.py" "$work" "$work-tables" --pin "$pin"
tar -C "$work" -cf - input runs | xz -T4 -4 > "$work.tar.xz"
sha256sum "$work.tar.xz"

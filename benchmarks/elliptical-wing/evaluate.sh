#!/usr/bin/env bash
# One entry point for the two CPU cases. Nothing under deps is patched.
set -euo pipefail
cd "$(dirname "$0")/../.."
d=benchmarks/elliptical-wing
b=${BUILD_ROOT:-"$PWD/build"}
py=${PYTHON:-python3}
if [[ -z "${PYTHON:-}" && -x "$b/wing-env/bin/python" ]]; then py="$b/wing-env/bin/python"; fi
result=${1:-"$PWD/out/wing-$(date -u +%Y%m%dT%H%M%SZ)"}
if [[ -e "$result" ]]; then echo "Choose a new output directory. Already exists: $result" >&2; exit 2; fi
"$py" -c 'import numpy, matplotlib, reportlab'
if [[ "${SKIP_BUILD:-0}" != 1 ]]; then "$d/build.sh"; fi
"$py" "$d/run.py" --pin "$b/pin" --port "$b/port" --repeats "${REPEATS:-24}" --out "$result/raw"
"$py" "$d/render.py" "$result/raw" --out "$result"
"$py" "$d/pack.py" pack "$result/raw" "$result/elliptical-wing"

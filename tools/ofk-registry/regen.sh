#!/bin/bash
# Regenerate the type views of the AeroDyn family from the pin's registry files.
#
#   tools/ofk-registry/regen.sh            write into the repo
#   tools/ofk-registry/regen.sh --check    regenerate into a temporary directory and compare:
#                                          exit 1 if the checked-in files are stale
#
# Outputs: src/modules/aerodyn/views/<Mod>_Views.f90, src/modules/kokkos/src/types/<Mod>_Views.hpp,
#          tests/types-views/gen/<Mod>_ViewsTest.{f90,cpp}
# The tool is built in ${OFK_REGISTRY_BUILD:-build-ofk-registry} (git-ignored).
set -euo pipefail
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
source /etc/profile.d/zz-dsai_lmod.sh >/dev/null 2>&1 || true
module load gcc/12.3.0 cmake/3.31.12 >/dev/null 2>&1 || true
bld=${OFK_REGISTRY_BUILD:-$REPO/build-ofk-registry}
cmake -S "$REPO/tools/ofk-registry" -B "$bld" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ >/dev/null
cmake --build "$bld" -j 4 >/dev/null

# Modules with views, in dependency order. Fields of any other derived type are opaque handles.
MODS="AirfoilInfo UnsteadyAero AeroAcoustics BEMT DBEMT FVW AeroDyn AeroDyn_Inflow AeroDyn_Driver"
pin=$REPO/deps/openfast/modules
inc=()
for d in nwtc-library aerodyn inflowwind seastate; do inc+=(-I "$pin/$d/src"); done

if [ "${1:-}" = "--check" ]; then out=$(mktemp -d); else out=$REPO; fi
F=$out/src/modules/aerodyn/views; H=$out/src/modules/kokkos/src/types; T=$out/tests/types-views/gen
mkdir -p "$F" "$H" "$T"
for m in $MODS; do
  "$bld/ofk_registry" "$pin/aerodyn/src/${m}_Registry.txt" "${inc[@]}" -views "${MODS// /,}" -F "$F" -H "$H" -T "$T"
done

if [ "${1:-}" = "--check" ]; then
  rc=0
  for m in $MODS; do
    for f in src/modules/aerodyn/views/${m}_Views.f90 src/modules/kokkos/src/types/${m}_Views.hpp \
             tests/types-views/gen/${m}_ViewsTest.f90 tests/types-views/gen/${m}_ViewsTest.cpp; do
      cmp -s "$out/$f" "$REPO/$f" || { echo "STALE: $f"; rc=1; }
    done
  done
  rm -rf "$out"
  [ $rc = 0 ] && echo "regen check: PASS (checked-in views match the generator)" || echo "regen check: FAIL"
  exit $rc
fi

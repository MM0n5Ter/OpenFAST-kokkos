#!/usr/bin/env bash
# Build both physical drivers with identical flags, without cluster module imports.
set -euo pipefail
cd "$(dirname "$0")/../.."
B=${BUILD_ROOT:-"$PWD/build"}
jobs=${OFK_JOBS:-6}
mkdir -p "$B"
B=$(cd "$B" && pwd)
if [[ ! -f deps/openfast/CMakeLists.txt ]]; then
  git submodule update --init --depth 1 deps/openfast
fi
test "$(git -C deps/openfast rev-parse HEAD)" = "$(git rev-parse HEAD:deps/openfast)" || {
  echo "Check the OpenFAST submodule revision before building." >&2; exit 1; }
src="$PWD/deps/openfast"
if [[ ! -e "$src/reg_tests/r-test/.git" ]]; then
  git -C "$src" submodule init reg_tests/r-test
  (
    cd "$src/reg_tests/r-test"
    git init -q
    git remote add origin https://github.com/OpenFAST/r-test.git
    git sparse-checkout init --cone
    git sparse-checkout set modules/aerodyn/ad_EllipticalWingInf_OLAF glue-codes/openfast/EllipticalWing_OLAF
    git fetch --depth 1 --filter=blob:none origin "$(git -C "$src" rev-parse HEAD:reg_tests/r-test)"
    git checkout --detach FETCH_HEAD
  )
fi
test "$(git -C "$src/reg_tests/r-test" rev-parse HEAD)" = "$(git -C "$src" rev-parse HEAD:reg_tests/r-test)" || {
  echo "r-test does not match the OpenFAST pin. Check your submodule before running." >&2; exit 1; }
if [[ -z "${Kokkos_ROOT:-}" ]]; then
  if [[ ! -d "$B/kokkos-src/.git" ]]; then
    git clone --depth 1 -b 5.3.0 https://github.com/kokkos/kokkos.git "$B/kokkos-src"
  fi
  test "$(git -C "$B/kokkos-src" rev-parse HEAD)" = dc826b0fad122b57fee60223e86154aecb8e60f4
  Kokkos_ROOT="$B/kokkos"
  cmake -S "$B/kokkos-src" -B "$B/kk" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$Kokkos_ROOT" \
    -DKokkos_ENABLE_SERIAL=ON -DKokkos_ENABLE_TESTS=OFF -DCMAKE_CXX_STANDARD=20 -DCMAKE_POSITION_INDEPENDENT_CODE=ON
  cmake --build "$B/kk" --target install -j "$jobs"
fi
common=(-DCMAKE_BUILD_TYPE=Release -DDOUBLE_PRECISION=ON -DBUILD_TESTING=OFF -DBUILD_FASTFARM=OFF -DOPENMP=OFF)
cmake -S "$src" -B "$B/pin" "${common[@]}" "$@"
cmake -S "$src" -B "$B/port" "${common[@]}" "$@" -DOPENFAST_KOKKOS=ON \
  -DCMAKE_PROJECT_INCLUDE="$PWD/src/cmake/ofk_overlay.cmake" -DKokkos_ROOT="$Kokkos_ROOT"
for tree in pin port; do
  cmake --build "$B/$tree" --target aerodyn_driver openfast -j "$jobs"
done

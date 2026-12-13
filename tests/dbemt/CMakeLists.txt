# Use the same GNU Fortran compiler and precision as the serial pin build.
cmake_minimum_required(VERSION 3.22)
project(ofk_test_dbemt LANGUAGES Fortran CXX)
enable_testing()

get_filename_component(OFK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(OPENFAST_SOURCE "${OFK_ROOT}/deps/openfast" CACHE PATH "Frozen OpenFAST source")
set(OPENFAST_PIN_BUILD "" CACHE PATH "Serial OpenFAST build")
if(NOT EXISTS "${OPENFAST_PIN_BUILD}/ftnmods/dbemt_types.mod")
  message(FATAL_ERROR "Set OPENFAST_PIN_BUILD to the serial OpenFAST build containing dbemt_types.mod")
endif()
if(NOT CMAKE_Fortran_COMPILER_ID STREQUAL "GNU")
  message(FATAL_ERROR "Use the GNU Fortran compiler that built OPENFAST_PIN_BUILD")
endif()

# Read the precision from the pin cache so the overlay and oracle use its ABI.
load_cache("${OPENFAST_PIN_BUILD}" READ_WITH_PREFIX PIN_ DOUBLE_PRECISION)
if(NOT DEFINED PIN_DOUBLE_PRECISION)
  message(FATAL_ERROR "OPENFAST_PIN_BUILD must contain its CMake cache")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(pin_source "${OPENFAST_SOURCE}/modules/aerodyn/src/DBEMT.f90")
set(rename_helper "${OFK_ROOT}/examples/fortran-kokkos/rename_modules.py")
set(oracle_source "${CMAKE_CURRENT_BINARY_DIR}/DBEMT_ref.f90")
add_custom_command(OUTPUT "${oracle_source}"
  COMMAND Python3::Interpreter "${rename_helper}" "${pin_source}" "${oracle_source}" DBEMT
  DEPENDS "${pin_source}" "${rename_helper}"
  VERBATIM)

include("${OFK_ROOT}/src/cmake/ofk_sources.cmake")
ofk_port_sources(candidate modules/aerodyn/src/DBEMT.f90)
add_executable(l0_dbemt l0_dbemt.f90 "${oracle_source}" ${candidate}
  "${OFK_ROOT}/src/modules/kokkos/src/dbemt/dbemt_step.cpp")
target_include_directories(l0_dbemt PRIVATE "${OPENFAST_PIN_BUILD}/ftnmods"
  "${OPENFAST_SOURCE}/modules/nwtc-library/include")
target_compile_options(l0_dbemt PRIVATE $<$<COMPILE_LANGUAGE:Fortran>:-ffree-line-length-none;-cpp;-fstack-reuse=none> -ffp-contract=off)
target_compile_definitions(l0_dbemt PRIVATE HAS_FORTRAN2008_FEATURES OPENFAST_KOKKOS)
if(PIN_DOUBLE_PRECISION)
  target_compile_definitions(l0_dbemt PRIVATE OPENFAST_DOUBLE_PRECISION)
  target_compile_options(l0_dbemt PRIVATE "$<$<COMPILE_LANGUAGE:Fortran>:-fdefault-real-8;-fdefault-double-8>")
endif()
find_package(BLAS REQUIRED)
find_package(LAPACK REQUIRED)
target_link_libraries(l0_dbemt PRIVATE
  "${OPENFAST_PIN_BUILD}/modules/aerodyn/libaerodynlib.a"
  "${OPENFAST_PIN_BUILD}/modules/nwtc-library/libnwtclibs.a"
  "${OPENFAST_PIN_BUILD}/modules/version/libversioninfolib.a"
  LAPACK::LAPACK BLAS::BLAS)
add_test(NAME l0_dbemt_port_vs_reference COMMAND l0_dbemt)
target_include_directories(l0_dbemt PRIVATE "${OFK_ROOT}/tests/bemt")
add_test(NAME l0_dbemt_seed7 COMMAND l0_dbemt 7)
add_test(NAME l0_dbemt_guards COMMAND l0_dbemt --guards)

option(OFK_TEST_DBEMT_BATCH "Build the experimental Kokkos DBEMT batch test" OFF)
if(OFK_TEST_DBEMT_BATCH)
  find_package(Kokkos 5.3...<6 REQUIRED)
  add_executable(l0_dbemt_batch l0_dbemt_batch.cpp
    "${OFK_ROOT}/src/modules/kokkos/src/dbemt/dbemt_step.cpp")
  target_include_directories(l0_dbemt_batch PRIVATE "${OFK_ROOT}/src/modules/kokkos/src")
  target_link_libraries(l0_dbemt_batch PRIVATE Kokkos::kokkos)
  target_compile_features(l0_dbemt_batch PRIVATE cxx_std_20)
  target_compile_options(l0_dbemt_batch PRIVATE -ffp-contract=off)
  kokkos_check(DEVICES CUDA RETURN_VALUE OFK_DBEMT_TEST_CUDA)
  if(OFK_DBEMT_TEST_CUDA)
    target_compile_options(l0_dbemt_batch PRIVATE --fmad=false)
  endif()
  add_test(NAME l0_dbemt_kokkos_batch COMMAND l0_dbemt_batch)
endif()

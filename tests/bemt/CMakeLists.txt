# Use the same GNU Fortran compiler and precision as the serial pin build.
cmake_minimum_required(VERSION 3.22)
project(ofk_test_bemt LANGUAGES Fortran CXX)
enable_testing()

get_filename_component(OFK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(OPENFAST_SOURCE "${OFK_ROOT}/deps/openfast" CACHE PATH "Frozen OpenFAST source")
set(OPENFAST_PIN_BUILD "" CACHE PATH "Serial OpenFAST build")
if(NOT EXISTS "${OPENFAST_PIN_BUILD}/ftnmods/bemtuncoupled.mod")
  message(FATAL_ERROR "Set OPENFAST_PIN_BUILD to the serial OpenFAST build containing bemtuncoupled.mod")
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
set(pin_source "${OPENFAST_SOURCE}/modules/aerodyn/src/BEMTUncoupled.f90")
set(rename_helper "${OFK_ROOT}/examples/fortran-kokkos/rename_modules.py")
set(oracle_source "${CMAKE_CURRENT_BINARY_DIR}/BEMTUnCoupled_ref.f90")
add_custom_command(OUTPUT "${oracle_source}"
  COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/make_reference.py" "${rename_helper}" "${pin_source}" "${oracle_source}"
  DEPENDS "${pin_source}" "${rename_helper}" "${CMAKE_CURRENT_SOURCE_DIR}/make_reference.py"
  VERBATIM)

include("${OFK_ROOT}/src/cmake/ofk_sources.cmake")
ofk_port_sources(candidate modules/aerodyn/src/BEMTUncoupled.f90)
add_executable(l0_bemt l0_bemt.f90 "${oracle_source}" ${candidate}
  "${OFK_ROOT}/src/modules/kokkos/src/bemt/bemt_projection.cpp")
target_include_directories(l0_bemt PRIVATE "${OPENFAST_PIN_BUILD}/ftnmods"
  "${OPENFAST_SOURCE}/modules/nwtc-library/include")
target_compile_options(l0_bemt PRIVATE $<$<COMPILE_LANGUAGE:Fortran>:-ffree-line-length-none;-cpp;-fstack-reuse=none> -ffp-contract=off)
target_compile_definitions(l0_bemt PRIVATE HAS_FORTRAN2008_FEATURES OPENFAST_KOKKOS OFK_BEMT_L0)
if(PIN_DOUBLE_PRECISION)
  target_compile_definitions(l0_bemt PRIVATE OPENFAST_DOUBLE_PRECISION)
  target_compile_options(l0_bemt PRIVATE "$<$<COMPILE_LANGUAGE:Fortran>:-fdefault-real-8;-fdefault-double-8>")
endif()
find_package(BLAS REQUIRED)
find_package(LAPACK REQUIRED)
target_link_libraries(l0_bemt PRIVATE
  "${OPENFAST_PIN_BUILD}/modules/aerodyn/libaerodynlib.a"
  "${OPENFAST_PIN_BUILD}/modules/aerodyn/libbasicaerolib.a"
  "${OPENFAST_PIN_BUILD}/modules/nwtc-library/libnwtclibs.a"
  "${OPENFAST_PIN_BUILD}/modules/version/libversioninfolib.a"
  LAPACK::LAPACK BLAS::BLAS)
add_test(NAME l0_bemt_port_vs_reference COMMAND l0_bemt)

add_executable(l0_brent l0_brent.f90
  "${OFK_ROOT}/src/modules/kokkos/src/bemt/bemt_projection.cpp")
target_include_directories(l0_brent PRIVATE "${OPENFAST_PIN_BUILD}/ftnmods")
target_compile_options(l0_brent PRIVATE -ffp-contract=off)
if(PIN_DOUBLE_PRECISION)
  target_compile_definitions(l0_brent PRIVATE OPENFAST_DOUBLE_PRECISION)
  target_compile_options(l0_brent PRIVATE "$<$<COMPILE_LANGUAGE:Fortran>:-fdefault-real-8;-fdefault-double-8>")
endif()
add_test(NAME l0_bemt_brent_step COMMAND l0_brent)
add_test(NAME l0_bemt_seed7 COMMAND l0_bemt 7)
add_test(NAME l0_bemt_guards COMMAND l0_bemt --guards)
add_test(NAME l0_brent_seed7 COMMAND l0_brent 7)

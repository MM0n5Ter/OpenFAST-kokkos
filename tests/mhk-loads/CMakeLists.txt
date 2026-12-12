# Unit mhk-loads (aerodyn-step S6): L0 tree. Oracle = the pin's MHK routines extracted verbatim from
# deps/openfast AeroDyn.f90 (extract_oracle.py; *_ref, built with the pin's aerodynlib flags; the routines have no
# OpenMP), on the reduced registry types (ad_mhk_types.f90) and the pin build's NWTC_Library (real ModMesh
# meshes). Port = the shim blocks (mhk_shim_l0.f90) over ofk_kernels (src/modules/kokkos).
#
#   cmake -S tests/mhk-loads -B <build> -DKokkos_ROOT=<kokkos install> -DBLA_VENDOR=OpenBLAS \
#         [-DOFK_MHK_SP=ON]  (single precision: the pin's openfast-pin-sp NWTC library, no -fdefault-real-8)
#         [-DOFK_ROOT=<copy with src/>]  (mutation runs: build the port from a copy of src/)
#   cmake --build <build> -j 4 && ctest --test-dir <build> --output-on-failure
cmake_minimum_required(VERSION 3.22)
project(ofk_test_mhk_loads Fortran C CXX)
enable_testing()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

get_filename_component(_repo ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
set(OFK_ROOT ${_repo} CACHE PATH "Root whose src/ provides the port (a copy for mutation runs)")
set(OPENFAST_SOURCE ${_repo}/deps/openfast CACHE PATH "The frozen baseline (pin)")
option(OFK_MHK_SP "Single-precision test tree (ReKi = 4 bytes)" OFF)
get_filename_component(_opt ${_repo}/.. ABSOLUTE)
if(OFK_MHK_SP)
  set(_pin_default ${_opt}/opt/build/openfast-pin-sp)
else()
  set(_pin_default ${_opt}/opt/build/openfast-pin)
endif()
set(OPENFAST_PIN_BUILD ${_pin_default} CACHE PATH "Build tree of the pin (its NWTC library)")
if(NOT EXISTS ${OPENFAST_PIN_BUILD}/modules/nwtc-library/libnwtclibs.a)
  message(FATAL_ERROR "OPENFAST_PIN_BUILD=${OPENFAST_PIN_BUILD} has no NWTC library")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(OpenMP REQUIRED COMPONENTS Fortran)

include(${OFK_ROOT}/src/cmake/ofk_sources.cmake)
ofk_add_kernels()

# the pin's aerodynlib Fortran flags (openfast-pin: flags.make), without -O3 (CMAKE_BUILD_TYPE=Release adds it)
set(PIN_FFLAGS -ffree-line-length-none -cpp -fstack-reuse=none)
if(NOT OFK_MHK_SP)
  list(APPEND PIN_FFLAGS -fdefault-real-8 -fdefault-double-8)
  set(PIN_FDEFS OPENFAST_DOUBLE_PRECISION)
endif()
if(EXISTS ${OPENFAST_PIN_BUILD}/ftnmods/nwtc_library.mod)
  set(PIN_MODS ${OPENFAST_PIN_BUILD}/ftnmods)
else()
  set(PIN_MODS ${OPENFAST_PIN_BUILD})
endif()
find_package(BLAS REQUIRED)
find_package(LAPACK REQUIRED)
set(PIN_LIBS ${OPENFAST_PIN_BUILD}/modules/nwtc-library/libnwtclibs.a)
if(EXISTS ${OPENFAST_PIN_BUILD}/modules/version/libversioninfolib.a)
  list(APPEND PIN_LIBS ${OPENFAST_PIN_BUILD}/modules/version/libversioninfolib.a)
endif()
list(APPEND PIN_LIBS ${LAPACK_LIBRARIES} ${BLAS_LIBRARIES})

function(ofk_fortran_target tgt moddir)
  set_target_properties(${tgt} PROPERTIES Fortran_MODULE_DIRECTORY ${CMAKE_BINARY_DIR}/mod/${moddir})
  target_include_directories(${tgt} PUBLIC ${CMAKE_BINARY_DIR}/mod/${moddir})
  target_include_directories(${tgt} PRIVATE ${PIN_MODS} ${OPENFAST_SOURCE}/modules/nwtc-library/include)
  target_compile_options(${tgt} PRIVATE ${PIN_FFLAGS})
  target_compile_definitions(${tgt} PRIVATE ${PIN_FDEFS})
endfunction()

# ---- 1. the reduced registry types (shared by oracle and port)
add_library(mhk_types STATIC ad_mhk_types.f90)
ofk_fortran_target(mhk_types types)

# ---- 2. oracle (the pin's routines, verbatim)
set(AD_PIN ${OPENFAST_SOURCE}/modules/aerodyn/src/AeroDyn.f90)
set(out ${CMAKE_BINARY_DIR}/oracle/AeroDyn_MHK_ref.f90)
add_custom_command(OUTPUT ${out}
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/extract_oracle.py ${AD_PIN} ${out} ref
  DEPENDS ${AD_PIN} ${CMAKE_CURRENT_SOURCE_DIR}/extract_oracle.py VERBATIM)
add_library(oracle_ref STATIC ${out})
ofk_fortran_target(oracle_ref oracle_ref)
target_link_libraries(oracle_ref PUBLIC mhk_types)

# ---- 3. port: the shim blocks over ofk_kernels
add_library(port_mhk STATIC mhk_shim_l0.f90)
ofk_fortran_target(port_mhk port)
target_link_libraries(port_mhk PUBLIC oracle_ref ofk_kernels)

# ---- 4. L0 (and the timing: OFK_L0_PERF=1)
add_executable(l0_mhk l0_mhk.f90)
ofk_fortran_target(l0_mhk l0)
target_link_libraries(l0_mhk PRIVATE port_mhk oracle_ref mhk_types ofk_kernels ${PIN_LIBS} OpenMP::OpenMP_Fortran)
set_target_properties(l0_mhk PROPERTIES LINKER_LANGUAGE CXX)

set(L0_BIND "OMP_PROC_BIND=false")
function(ofk_l0_test name env)
  add_test(NAME ${name} COMMAND l0_mhk)
  set_tests_properties(${name} PROPERTIES ENVIRONMENT "${L0_BIND};${env}")
endfunction()
ofk_l0_test(l0_mhk          "OFK_L0_SEED=1")
ofk_l0_test(l0_mhk_seed7    "OFK_L0_SEED=7;OFK_L0_CASES=500")
ofk_l0_test(l0_mhk_1thread  "OFK_L0_SEED=3;OMP_NUM_THREADS=1")
ofk_l0_test(l0_mhk_8threads "OFK_L0_SEED=3;OMP_NUM_THREADS=8")
add_test(NAME l0_mhk_r7 COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/r7.sh $<TARGET_FILE:l0_mhk> ${CMAKE_BINARY_DIR}/r7)

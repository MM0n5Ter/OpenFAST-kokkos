# Unit wake-convection (OLAF wake time-stepping, package F): L0 differential test.
#   oracle = the pin's FVW_BiotSavart / FVW_VortexTools / FVW_Subs renamed *_ref, plus FVW_CalcContStateDeriv,
#            FVW_ContStates_Interp, FVW_Euler1, FVW_RK4 extracted verbatim from the pin's FVW.f90 (extract_fvw.py)
#   port   = the overlay's FVW_Subs / FVW_BiotSavart (+ FVW_VortexTools) with OPENFAST_KOKKOS, plus the same four
#            routines extracted from the overlay's FVW.f90 (shims included), over ofk_kernels
#   shared = AirfoilInfo_Types, UnsteadyAero_Types, FVW_Types (pin) and the type views, compiled here, so one tree
#            per precision needs only the pin's NWTC library (openfast-pin or openfast-pin-sp).
# WakeInducedVelocities is replaced on both sides by l0_wc_stub (a deterministic function of x).
#
#   cmake -S tests/wake-convection -B <build> -DKokkos_ROOT=<kokkos-5.3.0-omp> -DBLA_VENDOR=OpenBLAS [-DOFK_WC_SP=ON]
#   cmake --build <build> -j 8 && ctest --test-dir <build>
cmake_minimum_required(VERSION 3.22)
project(ofk_test_wake_convection Fortran C CXX)
enable_testing()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

get_filename_component(_repo ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
set(OFK_ROOT ${_repo} CACHE PATH "Root whose src/ provides the port (a copy for mutation runs)")
set(OPENFAST_SOURCE ${_repo}/deps/openfast CACHE PATH "The frozen baseline (pin)")
option(OFK_WC_SP "Single-precision test tree (ReKi = 4 bytes)" OFF)
get_filename_component(_opt ${_repo}/../opt ABSOLUTE)
set(OFK_OPT ${_opt} CACHE PATH "The opt/ tree (pin builds); set it for a copy of the repo (mutation runs)")
if(OFK_WC_SP)
  set(_pin_default ${OFK_OPT}/build/openfast-pin-sp)
else()
  set(_pin_default ${OFK_OPT}/build/openfast-pin)
endif()
set(OPENFAST_PIN_BUILD ${_pin_default} CACHE PATH "Build tree of the pin (its NWTC library)")
if(NOT EXISTS ${OPENFAST_PIN_BUILD}/modules/nwtc-library/libnwtclibs.a)
  message(FATAL_ERROR "OPENFAST_PIN_BUILD=${OPENFAST_PIN_BUILD} has no NWTC library")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

if(NOT OFK_WC_SP)
  add_compile_definitions($<$<COMPILE_LANGUAGE:CXX>:OPENFAST_DOUBLE_PRECISION>)  # ofk_kernels' ReKi (types views)
endif()
option(OFK_WC_SERIAL "Run the wake-convection kernels on Kokkos::Serial (L0 backend check)" OFF)
if(OFK_WC_SERIAL)
  add_compile_definitions($<$<COMPILE_LANGUAGE:CXX>:OFK_WC_HOST_EXEC=Kokkos::Serial>)
endif()
include(${OFK_ROOT}/src/cmake/ofk_sources.cmake)
ofk_add_kernels()

# the pin's aerodynlib Fortran flags (no OpenMP directive in these routines: the oracle is class B either way)
set(PIN_FFLAGS -ffree-line-length-none -cpp -fstack-reuse=none)
set(PIN_FDEFS HAS_FORTRAN2008_FEATURES)
if(NOT OFK_WC_SP)
  list(APPEND PIN_FFLAGS -fdefault-real-8 -fdefault-double-8)
  list(APPEND PIN_FDEFS OPENFAST_DOUBLE_PRECISION)
endif()
set(BS_FFLAGS -fno-trapping-math)   # FVW_BiotSavart.f90 / FVW_VortexTools.f90 (pin aerodyn/CMakeLists.txt)

# only the NWTC library's modules from the pin tree (the FVW/AirfoilInfo/UA types are compiled here)
set(NWTCMODS ${CMAKE_BINARY_DIR}/mod/nwtc)
file(MAKE_DIRECTORY ${NWTCMODS})
file(GLOB _spmods ${OFK_OPT}/build/openfast-pin-sp/ftnmods/*.mod)
foreach(m IN LISTS _spmods)
  get_filename_component(n ${m} NAME)
  file(COPY ${OPENFAST_PIN_BUILD}/ftnmods/${n} DESTINATION ${NWTCMODS})
endforeach()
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
  target_include_directories(${tgt} PRIVATE ${NWTCMODS} ${OPENFAST_SOURCE}/modules/nwtc-library/include)
  target_compile_options(${tgt} PRIVATE ${PIN_FFLAGS})
  target_compile_definitions(${tgt} PRIVATE ${PIN_FDEFS})
endfunction()

# ---- 1. shared: registry types (pin) and type views (repo), and the WakeInducedVelocities stand-in
set(AD_PIN ${OPENFAST_SOURCE}/modules/aerodyn/src)
add_library(wc_types STATIC
  ${AD_PIN}/AirfoilInfo_Types.f90 ${AD_PIN}/UnsteadyAero_Types.f90 ${AD_PIN}/FVW_Types.f90
  ${OFK_ROOT}/src/modules/nwtc-library/views/ofk_views_base.f90
  ${OFK_ROOT}/src/modules/aerodyn/views/AirfoilInfo_Views.f90
  ${OFK_ROOT}/src/modules/aerodyn/views/UnsteadyAero_Views.f90
  ${OFK_ROOT}/src/modules/aerodyn/views/FVW_Views.f90
  ${CMAKE_CURRENT_SOURCE_DIR}/l0_wc_stub.f90)
ofk_fortran_target(wc_types types)

# ---- 2. oracle: the pin's files, modules renamed _ref, and the four FVW.f90 routines
set(FILES FVW_BiotSavart FVW_VortexTools FVW_Subs)
set(SRCS_ref)
foreach(f IN LISTS FILES)
  set(out ${CMAKE_BINARY_DIR}/oracle/${f}_ref.f90)
  add_custom_command(OUTPUT ${out}
    COMMAND Python3::Interpreter ${OFK_ROOT}/examples/fortran-kokkos/rename_modules.py ${AD_PIN}/${f}.f90 ${out} ${FILES}
    DEPENDS ${AD_PIN}/${f}.f90 VERBATIM)
  list(APPEND SRCS_ref ${out})
endforeach()
set(out ${CMAKE_BINARY_DIR}/oracle/FVW_wc_ref.f90)
add_custom_command(OUTPUT ${out}
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/extract_fvw.py ${AD_PIN}/FVW.f90 ${out} wc_fvw_ref FVW_Subs_ref
  DEPENDS ${AD_PIN}/FVW.f90 ${CMAKE_CURRENT_SOURCE_DIR}/extract_fvw.py VERBATIM)
list(APPEND SRCS_ref ${out})
list(GET SRCS_ref 0 _bs)
list(GET SRCS_ref 1 _vt)
set_source_files_properties(${_bs} ${_vt} PROPERTIES COMPILE_OPTIONS "${BS_FFLAGS}")
add_library(oracle_wc STATIC ${SRCS_ref})
ofk_fortran_target(oracle_wc oracle)
target_link_libraries(oracle_wc PUBLIC wc_types)

# ---- 3. port: the overlay's files with OPENFAST_KOKKOS, and the four routines from the overlay's FVW.f90
ofk_port_sources(PORT_SRCS modules/aerodyn/src/FVW_BiotSavart.f90 modules/aerodyn/src/FVW_VortexTools.f90
                           modules/aerodyn/src/FVW_Subs.f90)
ofk_port_sources(PORT_FVW modules/aerodyn/src/FVW.f90)
set(out ${CMAKE_BINARY_DIR}/port/FVW_wc_port.f90)
add_custom_command(OUTPUT ${out}
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/extract_fvw.py ${PORT_FVW} ${out} wc_fvw_port FVW_Subs
  DEPENDS ${PORT_FVW} ${CMAKE_CURRENT_SOURCE_DIR}/extract_fvw.py VERBATIM)
list(GET PORT_SRCS 0 _port_bs)
list(GET PORT_SRCS 1 _port_vt)
set_source_files_properties(${_port_bs} ${_port_vt} PROPERTIES COMPILE_OPTIONS "${BS_FFLAGS}")
add_library(port_wc STATIC ${PORT_SRCS} ${out})
ofk_fortran_target(port_wc port)
target_compile_definitions(port_wc PRIVATE OPENFAST_KOKKOS)
target_include_directories(port_wc PRIVATE ${OFK_ROOT}/src/modules/kokkos/src)
target_link_libraries(port_wc PUBLIC wc_types ofk_kernels)

# ---- 4. L0
add_executable(l0_wc l0_wc.f90)
ofk_fortran_target(l0_wc l0)
target_link_libraries(l0_wc PRIVATE port_wc oracle_wc wc_types ofk_kernels ${PIN_LIBS})
set_target_properties(l0_wc PROPERTIES LINKER_LANGUAGE CXX)

set(L0_BIND "OMP_PROC_BIND=false")
function(ofk_l0_test name env)
  add_test(NAME ${name} COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/run_l0.sh $<TARGET_FILE:l0_wc> ${CMAKE_BINARY_DIR}/${name}.log)
  set_tests_properties(${name} PROPERTIES ENVIRONMENT "${L0_BIND};${env}")
endfunction()
ofk_l0_test(l0_wc          "OFK_L0_SEED=1")
ofk_l0_test(l0_wc_seed7    "OFK_L0_SEED=7")
ofk_l0_test(l0_wc_1thread  "OFK_L0_SEED=3;OMP_NUM_THREADS=1")
ofk_l0_test(l0_wc_8threads "OFK_L0_SEED=3;OMP_NUM_THREADS=8")
add_test(NAME l0_wc_r7 COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/r7.sh $<TARGET_FILE:l0_wc> ${CMAKE_BINARY_DIR}/r7)

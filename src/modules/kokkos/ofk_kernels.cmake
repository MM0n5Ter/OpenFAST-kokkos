# ofk_kernels, the target (see CMakeLists.txt for the overview). Included by CMakeLists.txt (test
# trees, stand-alone) and by src/cmake/ofk_overlay.cmake (inside OpenFAST, at the end of its
# top-level directory). Every path is relative to this file, not to CMAKE_CURRENT_SOURCE_DIR.
include_guard(GLOBAL)
set(_ofk_dir ${CMAKE_CURRENT_LIST_DIR})

if(NOT TARGET Kokkos::kokkos)
  find_package(Kokkos 5.3...<6 REQUIRED)  # decision: Kokkos 5.3.0, C++20
endif()
kokkos_check(DEVICES CUDA RETURN_VALUE OFK_KOKKOS_CUDA)

# CUDA: OpenFAST has C++ of its own (e.g. modules/awae/src/vtk.cpp with fast_float.h) that nvcc
# does not compile, so CMAKE_CXX_COMPILER=nvcc_wrapper for the whole build fails. Keep g++ as the
# C++ compiler and let Kokkos's launcher swap in nvcc_wrapper only for compile and link commands
# that carry -DKOKKOS_DEPENDENCE, i.e. ofk_kernels and the links of anything that uses it.
# (Fortran commands start with gfortran and are never redirected.)
if(OFK_KOKKOS_CUDA AND NOT CMAKE_CXX_COMPILER MATCHES "nvcc_wrapper$")
  kokkos_compilation(GLOBAL)
  message(STATUS "ofk_kernels: CUDA via kokkos_compilation(GLOBAL) launcher, C++ compiler ${CMAKE_CXX_COMPILER}")
endif()

# OFK_FAST_HOST_FLAGS, OFK_FAST_FMA, OFK_FAST_VECTOR_LIBM: defined once, in src/cmake/ofk_options.cmake.
include(${_ofk_dir}/../../cmake/ofk_options.cmake)
separate_arguments(_ofk_fast_host_flags UNIX_COMMAND "${OFK_FAST_HOST_FLAGS}")
set(_ofk_ua_sources
  ${_ofk_dir}/src/unsteadyaero/continuous_rhs.cpp
  ${_ofk_dir}/src/unsteadyaero/attached_flow.cpp
  ${_ofk_dir}/src/unsteadyaero/boeing_vertol.cpp
  ${_ofk_dir}/src/unsteadyaero/continuous_loads.cpp)
add_library(ofk_ua_station OBJECT ${_ofk_ua_sources})
target_compile_definitions(ofk_ua_station PRIVATE OFK_UA_STATION_OBJECT)
target_link_libraries(ofk_ua_station PRIVATE Kokkos::kokkos)
add_library(ofk_kernels STATIC
  ${_ofk_dir}/src/common/ofk_runtime.cpp
  ${_ofk_ua_sources}
  $<TARGET_OBJECTS:ofk_ua_station>
  ${_ofk_dir}/src/biotsavart-direct/biotsavart_direct.cpp
  ${_ofk_dir}/src/biotsavart-direct/biotsavart_direct_strict.cpp
  ${_ofk_dir}/src/biotsavart-direct/biotsavart_direct_fast.cpp
  ${_ofk_dir}/src/induced-velocities/induced_velocities.cpp
  ${_ofk_dir}/src/induced-velocities/induced_velocities_pack.cpp
  ${_ofk_dir}/src/treecode/treecode_strict.cpp
  ${_ofk_dir}/src/treecode/treecode_fast.cpp
  ${_ofk_dir}/src/circulation-solve/circulation.cpp
  ${_ofk_dir}/src/circulation-solve/circulation_strict.cpp
  ${_ofk_dir}/src/circulation-solve/circulation_fast.cpp
  ${_ofk_dir}/src/circulation-solve/circulation_fastfma.cpp
  ${_ofk_dir}/src/tower-influence/tower_influence.cpp
  ${_ofk_dir}/src/tower-influence/tower_influence_strict.cpp
  ${_ofk_dir}/src/tower-influence/tower_influence_fast.cpp
  ${_ofk_dir}/src/dbemt/dbemt_step.cpp
  ${_ofk_dir}/src/bemt/bemt_projection.cpp
  ${_ofk_dir}/src/aerodyn-setoutparam/setoutparam.cpp
  ${_ofk_dir}/src/aerodyn-calc-write-output/calc_write_output.cpp
  ${_ofk_dir}/src/aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp
  ${_ofk_dir}/src/aerodyn-set-vtk-default-blade-params/vtk_blade.cpp
  ${_ofk_dir}/src/aerodyn-set-cant-angle/cant_angle.cpp
  ${_ofk_dir}/src/ad-glue/ad_glue.cpp
  ${_ofk_dir}/src/adi-driver/adi.cpp   # unit adi-driver S1 (AeroDyn_Inflow.f90 in C++)
  ${_ofk_dir}/src/adi-driver/dvr_step.cpp)   # unit adi-driver S4 (driver time step in C++)
target_include_directories(ofk_kernels PUBLIC $<BUILD_INTERFACE:${_ofk_dir}/src>)
target_link_libraries(ofk_kernels PUBLIC Kokkos::kokkos)
foreach(_ofk_target ofk_kernels ofk_ua_station)
  set_target_properties(${_ofk_target} PROPERTIES
    POSITION_INDEPENDENT_CODE ON   # also linked into shared libraries (C bindings)
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
  # -fno-math-errno (gfortran's default) lets sqrt inline; -fno-trapping-math matches the pin's
  # per-file flag for FVW_BiotSavart.f90 (aerodyn/CMakeLists.txt). Neither changes a value.
  # Contraction is OFF by default for every TU; only *_fast.cpp turns it on (below).
  target_compile_options(${_ofk_target} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-math-errno -fno-trapping-math -ffp-contract=off>)
endforeach()

# The FMA switch is per translation unit (architecture.md §3). The flags are appended after
# the target's, so -ffp-contract=fast overrides the default above for the fast TUs.
# Every TU with device arithmetic must be in one of these two lists: nvcc contracts by default
# (--fmad=true), so a TU in neither list would silently get FMA in device code. The pack TU of
# induced-velocities is class B in both modes, hence "strict".
set(OFK_STRICT_SOURCES ${_ofk_dir}/src/biotsavart-direct/biotsavart_direct_strict.cpp ${_ofk_dir}/src/induced-velocities/induced_velocities_pack.cpp ${_ofk_dir}/src/treecode/treecode_strict.cpp)
list(APPEND OFK_STRICT_SOURCES ${_ofk_dir}/src/unsteadyaero/continuous_rhs.cpp)
list(APPEND OFK_STRICT_SOURCES ${_ofk_dir}/src/unsteadyaero/attached_flow.cpp ${_ofk_dir}/src/unsteadyaero/boeing_vertol.cpp)
list(APPEND OFK_STRICT_SOURCES ${_ofk_dir}/src/unsteadyaero/continuous_loads.cpp)
set(OFK_FAST_SOURCES ${_ofk_dir}/src/biotsavart-direct/biotsavart_direct_fast.cpp ${_ofk_dir}/src/treecode/treecode_fast.cpp)
set(_ofk_strict_opts -ffp-contract=off)
if(OFK_FAST_FMA)
  set(_ofk_fast_opts -ffp-contract=fast ${_ofk_fast_host_flags})
else()
  set(_ofk_fast_opts -ffp-contract=off ${_ofk_fast_host_flags})
endif()
if(OFK_FAST_VECTOR_LIBM)
  list(APPEND _ofk_fast_opts -DOFK_VECTOR_LIBM=1)
endif()
if(OFK_KOKKOS_CUDA)
  list(APPEND _ofk_strict_opts --fmad=false)   # device code: no FMA contraction
  if(OFK_FAST_FMA)
    list(APPEND _ofk_fast_opts --fmad=true)    # nvcc's default, stated explicitly
  else()
    list(APPEND _ofk_fast_opts --fmad=false)
  endif()
endif()
set_source_files_properties(${OFK_STRICT_SOURCES} PROPERTIES COMPILE_OPTIONS "${_ofk_strict_opts}")
set_source_files_properties(${OFK_FAST_SOURCES} PROPERTIES COMPILE_OPTIONS "${_ofk_fast_opts}")
# Unit circulation-solve (host execution space only): one body, three TUs, for the FMA experiment
# of its fast mode (tests/circulation-solve/unit.md), independent of OFK_FAST_FMA:
#   circulation_strict.cpp   baseline ISA, no contraction             (strict)
#   circulation_fast.cpp     OFK_FAST_HOST_FLAGS, no contraction      (fast, OFK_CS_FMA=0: F0)
#   circulation_fastfma.cpp  OFK_FAST_HOST_FLAGS, contraction         (fast, OFK_CS_FMA=1: F1)
# (--fmad only matters for device code, which these TUs do not have; stated for the rule above.)
set(_ofk_cs_f0_opts -ffp-contract=off ${_ofk_fast_host_flags})
set(_ofk_cs_f1_opts -ffp-contract=fast ${_ofk_fast_host_flags})
if(OFK_KOKKOS_CUDA)
  list(APPEND _ofk_cs_f0_opts --fmad=false)
  list(APPEND _ofk_cs_f1_opts --fmad=true)
endif()
set_source_files_properties(${_ofk_dir}/src/circulation-solve/circulation_strict.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_strict_opts}")
set_source_files_properties(${_ofk_dir}/src/circulation-solve/circulation_fast.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_cs_f0_opts}")
set_source_files_properties(${_ofk_dir}/src/circulation-solve/circulation_fastfma.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_cs_f1_opts}")
# Unit tower-influence (aerodyn-step S2; host space by default, device path behind OFK_TWR_NMIN): both modes
# class B on host, so NO contraction in either TU, independent of OFK_FAST_FMA (decision #16):
#   tower_influence_strict.cpp  baseline ISA, -ffp-contract=off, --fmad=false
#   tower_influence_fast.cpp    OFK_FAST_HOST_FLAGS, -ffp-contract=off, --fmad=false
set_source_files_properties(${_ofk_dir}/src/tower-influence/tower_influence_strict.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_strict_opts}")
set_source_files_properties(${_ofk_dir}/src/tower-influence/tower_influence_fast.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_cs_f0_opts}")
message(STATUS "ofk_kernels: Kokkos ${Kokkos_VERSION} (CUDA=${OFK_KOKKOS_CUDA}); "
               "strict TUs: ${_ofk_strict_opts}; fast TUs: ${_ofk_fast_opts}")

# Inside OpenFAST (added by src/cmake/ofk_overlay.cmake): aerodynlib (and later other modules)
# link ofk_kernels, and OpenFAST exports its libraries (install(EXPORT OpenFASTLibraries)), so
# ofk_kernels must be in that export set, with a $<BUILD_INTERFACE:...> include directory.
# Consumers of the installed OpenFAST then need find_package(Kokkos) for Kokkos::kokkos.
if(CMAKE_PROJECT_NAME STREQUAL "OpenFAST")
  install(TARGETS ofk_kernels
    EXPORT "${CMAKE_PROJECT_NAME}Libraries"
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib)
endif()

# Unit bemt-inputs (aerodyn-step S4; host space, serial; tests/bemt-inputs/unit.md). Both TUs FMA-free,
# independent of OFK_FAST_FMA (decision #16): fast differs from strict only in the 3x3 LAPACK_gemm product
# (inline instead of dgemm_, OFK_BI_GEMM), which uses an explicit std::fma chain where selected.
#   bemt_inputs_strict.cpp  baseline ISA, -ffp-contract=off, --fmad=false
#   bemt_inputs_fast.cpp    OFK_FAST_HOST_FLAGS, -ffp-contract=off, --fmad=false
target_sources(ofk_kernels PRIVATE
  ${_ofk_dir}/src/bemt-inputs/bemt_inputs.cpp
  ${_ofk_dir}/src/bemt-inputs/bemt_inputs_strict.cpp
  ${_ofk_dir}/src/bemt-inputs/bemt_inputs_fast.cpp)
set_source_files_properties(${_ofk_dir}/src/bemt-inputs/bemt_inputs_strict.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_strict_opts}")
set_source_files_properties(${_ofk_dir}/src/bemt-inputs/bemt_inputs_fast.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_cs_f0_opts}")

# Unit gs-influence (aerodyn-step S3; host space, device path behind OFK_GS_NMIN): both modes class B on host,
# so NO contraction in either TU, independent of OFK_FAST_FMA (decision #16), as tower-influence:
#   gs_influence_strict.cpp  baseline ISA, -ffp-contract=off, --fmad=false
#   gs_influence_fast.cpp    OFK_FAST_HOST_FLAGS, -ffp-contract=off, --fmad=false
target_sources(ofk_kernels PRIVATE
  ${_ofk_dir}/src/gs-influence/gs_influence.cpp
  ${_ofk_dir}/src/gs-influence/gs_influence_strict.cpp
  ${_ofk_dir}/src/gs-influence/gs_influence_fast.cpp)
set_source_files_properties(${_ofk_dir}/src/gs-influence/gs_influence_strict.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_strict_opts}")
set_source_files_properties(${_ofk_dir}/src/gs-influence/gs_influence_fast.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_cs_f0_opts}")

# Unit mhk-loads (aerodyn-step S6; host space, serial; device path behind OFK_MHK_NMIN; tests/mhk-loads/unit.md):
# both modes class B on host, so NO contraction in either TU, independent of OFK_FAST_FMA (decision #16):
#   mhk_loads_strict.cpp  baseline ISA, -ffp-contract=off, --fmad=false
#   mhk_loads_fast.cpp    OFK_FAST_HOST_FLAGS, -ffp-contract=off, --fmad=false
target_sources(ofk_kernels PRIVATE
  ${_ofk_dir}/src/mhk-loads/mhk_loads.cpp
  ${_ofk_dir}/src/mhk-loads/mhk_loads_strict.cpp
  ${_ofk_dir}/src/mhk-loads/mhk_loads_fast.cpp)
set_source_files_properties(${_ofk_dir}/src/mhk-loads/mhk_loads_strict.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_strict_opts}")
set_source_files_properties(${_ofk_dir}/src/mhk-loads/mhk_loads_fast.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_cs_f0_opts}")

# Unit rotor-outputs (aerodyn-step S5; host space, serial; device path behind OFK_RO_NMIN; tests/rotor-outputs/unit.md):
# both modes class B on host, so NO contraction in either TU, independent of OFK_FAST_FMA (decision #16):
#   rotor_outputs_strict.cpp  baseline ISA, -ffp-contract=off, --fmad=false
#   rotor_outputs_fast.cpp    OFK_FAST_HOST_FLAGS, -ffp-contract=off, --fmad=false
target_sources(ofk_kernels PRIVATE
  ${_ofk_dir}/src/rotor-outputs/rotor_outputs.cpp
  ${_ofk_dir}/src/rotor-outputs/rotor_outputs_strict.cpp
  ${_ofk_dir}/src/rotor-outputs/rotor_outputs_fast.cpp)
set_source_files_properties(${_ofk_dir}/src/rotor-outputs/rotor_outputs_strict.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_strict_opts}")
set_source_files_properties(${_ofk_dir}/src/rotor-outputs/rotor_outputs_fast.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_cs_f0_opts}")

# ---- Unit wake-convection (OLAF wake time-stepping, package F; tests/wake-convection/unit.md). Host space only
# (decision D3). Class B in both modes (decision D2): the fast TU is compiled without FMA, like circulation F0.
target_sources(ofk_kernels PRIVATE
  ${_ofk_dir}/src/wake-convection/wake_convection.cpp
  ${_ofk_dir}/src/wake-convection/wake_convection_strict.cpp
  ${_ofk_dir}/src/wake-convection/wake_convection_fast.cpp)
set_source_files_properties(${_ofk_dir}/src/wake-convection/wake_convection_strict.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_strict_opts}")
set_source_files_properties(${_ofk_dir}/src/wake-convection/wake_convection_fast.cpp PROPERTIES COMPILE_OPTIONS "${_ofk_cs_f0_opts}")

# ---- Unit olaf-rest (the rest of OLAF; notes/olaf-rest-placement.md, tests/olaf-rest/unit.md). Sub-unit S1
# fvw-step-glue: the per-step glue of FVW.f90 in plain C++ on the type views (no Kokkos, no strict/fast split, class B;
# default flags of ofk_kernels: -ffp-contract=off). Its thunks are compiled inside module FVW (olaf-rest/*.inc).
target_sources(ofk_kernels PRIVATE
  ${_ofk_dir}/src/olaf-rest/fvw_glue.cpp)
# Sub-unit S3 fvw-wake-pack: the wake-sized packers (FVW_Subs.f90, FVW_VortexTools.f90) in the Kokkos host space
# (decision Q2), one TU for both modes (copies; class B under the default -ffp-contract=off).
target_sources(ofk_kernels PRIVATE
  ${_ofk_dir}/src/olaf-rest/fvw_pack.cpp)
# Sub-unit S2 fvw-step-host: O(nSpan) per-step host routines, plain C++, serial (class B, default flags).
target_sources(ofk_kernels PRIVATE
  ${_ofk_dir}/src/olaf-rest/fvw_host.cpp)

# Complete AeroAcoustics C++ backend, selected by AA_BACKEND=KOKKOS.
if(NOT DOUBLE_PRECISION)
  message(FATAL_ERROR "The validated AeroAcoustics Kokkos backend requires DOUBLE_PRECISION=ON")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(AA_KOKKOS_SOURCE_DIR "" CACHE PATH "Optional Kokkos source tree for the complete AeroAcoustics backend")
if(NOT TARGET Kokkos::kokkos)
  if(AA_KOKKOS_SOURCE_DIR)
    add_subdirectory("${AA_KOKKOS_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/kokkos" EXCLUDE_FROM_ALL)
  else()
    find_package(Kokkos 4.7 CONFIG REQUIRED)
  endif()
endif()
if(NOT TARGET openfast_registry)
  add_subdirectory("${CMAKE_SOURCE_DIR}/modules/openfast-registry" "${CMAKE_BINARY_DIR}/modules/openfast-registry" EXCLUDE_FROM_ALL)
endif()
set(AA_NATIVE_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")
add_custom_command(OUTPUT "${AA_NATIVE_GENERATED}/AeroAcousticsTypes.hpp"
 COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/aeroacoustics_migration/generate_cpp_types.py"
 --registry "${CMAKE_CURRENT_SOURCE_DIR}/../AeroAcoustics_Registry.txt" --output "${AA_NATIVE_GENERATED}/AeroAcousticsTypes.hpp"
 DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../AeroAcoustics_Registry.txt"
 "${CMAKE_SOURCE_DIR}/tools/aeroacoustics_migration/generate_cpp_types.py")
add_custom_command(OUTPUT "${AA_NATIVE_GENERATED}/AeroAcoustics_Types.f90"
 COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/aeroacoustics_migration/generate_native_fortran.py"
 --registry "${CMAKE_CURRENT_SOURCE_DIR}/../AeroAcoustics_Registry.txt" --compiler "$<TARGET_FILE:openfast_registry>"
 --output "${AA_NATIVE_GENERATED}" --repo "${CMAKE_SOURCE_DIR}"
 DEPENDS openfast_registry "${CMAKE_CURRENT_SOURCE_DIR}/../AeroAcoustics_Registry.txt"
 "${CMAKE_SOURCE_DIR}/tools/aeroacoustics_migration/generate_cpp_types.py"
 "${CMAKE_SOURCE_DIR}/tools/aeroacoustics_migration/generate_fortran_marshal.py"
 "${CMAKE_SOURCE_DIR}/tools/aeroacoustics_migration/generate_native_fortran.py")
add_custom_target(aa_native_fortran_schema DEPENDS "${AA_NATIVE_GENERATED}/AeroAcoustics_Types.f90")
add_library(aeroacoustics_native_backend STATIC TipNoiseC.cpp SmallKernelsC.cpp AeroAcousticsModule.cpp
 AeroAcousticsIO.cpp AeroAcousticsNativeC.cpp "${AA_NATIVE_GENERATED}/AeroAcousticsTypes.hpp")
target_compile_features(aeroacoustics_native_backend PUBLIC cxx_std_17)
target_compile_options(aeroacoustics_native_backend PRIVATE "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-ffp-contract=off>" "$<$<CXX_COMPILER_ID:NVIDIA>:--fmad=false>")
target_include_directories(aeroacoustics_native_backend BEFORE PUBLIC
 "$<BUILD_INTERFACE:${AA_NATIVE_GENERATED}>" "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
 "$<INSTALL_INTERFACE:include/openfast/aeroacoustics>")
target_link_libraries(aeroacoustics_native_backend PUBLIC Kokkos::kokkos)
add_library(aa_native_abi_backend STATIC AA_NativeABI.f90)
set_target_properties(aa_native_abi_backend PROPERTIES Fortran_MODULE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/abi-mod")
target_include_directories(aa_native_abi_backend PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/abi-mod>" "$<INSTALL_INTERFACE:include>")
add_library(aa_host_services_backend STATIC AA_HostServices.f90)
target_link_libraries(aa_host_services_backend PUBLIC aa_native_abi_backend aeroacoustics_native_backend basicaerolib nwtclibs)
set(AA_NATIVE_FORTRAN_TYPES "${AA_NATIVE_GENERATED}/AeroAcoustics_Types.f90" PARENT_SCOPE)
install(TARGETS aeroacoustics_native_backend aa_native_abi_backend aa_host_services_backend
 EXPORT "${CMAKE_PROJECT_NAME}Libraries" ARCHIVE DESTINATION lib LIBRARY DESTINATION lib)
install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/abi-mod/" DESTINATION include OPTIONAL FILES_MATCHING PATTERN "*.mod")
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/" DESTINATION include/openfast/aeroacoustics FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h")
install(FILES "${AA_NATIVE_GENERATED}/AeroAcousticsTypes.hpp" DESTINATION include/openfast/aeroacoustics)

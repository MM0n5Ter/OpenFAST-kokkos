# Apply patches/job1-AeroDyn.patch and patches/job4-AeroDyn_IO.patch first.
# After defining aerodynlib, call add_subdirectory(src/Aero_Dyn_Setup_Linear).
execute_process(
  COMMAND "${CMAKE_Fortran_COMPILER}" -print-file-name=include
  OUTPUT_VARIABLE job2_fortran_include
  OUTPUT_STRIP_TRAILING_WHITESPACE
)
# Use the descriptor ABI of the active Fortran compiler. Copy only its CFI
# header so the C++ compiler continues to use its own standard headers.
configure_file("${job2_fortran_include}/ISO_Fortran_binding.h"
               "${CMAKE_CURRENT_BINARY_DIR}/cfi/ISO_Fortran_binding.h" COPYONLY)

target_sources(aerodynlib PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/AeroDynSetup.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/HostFrame.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/Profile.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/Job2_HostBridge.f90"
)
target_include_directories(aerodynlib PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/cfi"
  PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>" "$<INSTALL_INTERFACE:include/openfast/aerodyn_setup>")
target_compile_features(aerodynlib PUBLIC cxx_std_17)
target_compile_definitions(aerodynlib PRIVATE
  "$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Release>>:J2_OPTIMIZED_REFERENCE>")
target_compile_options(aerodynlib PRIVATE
  "$<$<COMPILE_LANG_AND_ID:CXX,AppleClang,Clang,GNU>:-ffp-contract=off>"
  "$<$<COMPILE_LANG_AND_ID:Fortran,GNU>:-ffree-line-length-none;-ffp-contract=off>")

install(FILES AeroDynSetup.hpp HostFrame.hpp NumericBuffer.hpp DESTINATION include/openfast/aerodyn_setup)

# Unit ad-setup-linear: AeroDyn setup/linearization bodies in plain C++ (no Kokkos; user, 2026-12-13).
# include()d by src/cmake/ofk_overlay.cmake when OPENFAST_KOKKOS=ON and aerodynlib exists. The Fortran
# side is in the overlay copies src/modules/aerodyn/src/AeroDyn.f90 and AeroDyn_IO.f90 (#ifdef
# OPENFAST_KOKKOS blocks, merged from patches/ by tests/ad-setup-linear/merge_patches.py).
set(_ofk_adsl_dir "${CMAKE_CURRENT_LIST_DIR}")
set(_ofk_adsl_bin "${CMAKE_BINARY_DIR}/ofk_ad_setup_linear")
execute_process(
  COMMAND "${CMAKE_Fortran_COMPILER}" -print-file-name=include
  OUTPUT_VARIABLE _ofk_adsl_finc
  OUTPUT_STRIP_TRAILING_WHITESPACE)
# Use the descriptor ABI of the active Fortran compiler. Copy only its CFI header so the C++
# compiler keeps its own standard headers.
configure_file("${_ofk_adsl_finc}/ISO_Fortran_binding.h"
               "${_ofk_adsl_bin}/cfi/ISO_Fortran_binding.h" COPYONLY)
set(_ofk_adsl_cxx "${_ofk_adsl_dir}/AeroDynSetup.cpp" "${_ofk_adsl_dir}/HostFrame.cpp"
                  "${_ofk_adsl_dir}/Profile.cpp")
target_sources(aerodynlib PRIVATE ${_ofk_adsl_cxx} "${_ofk_adsl_dir}/Job2_HostBridge.f90")
# Per-source settings, so the rest of aerodynlib keeps its flags (A5/A6).
set_source_files_properties(${_ofk_adsl_cxx} TARGET_DIRECTORY aerodynlib PROPERTIES
  INCLUDE_DIRECTORIES "${_ofk_adsl_bin}/cfi;${_ofk_adsl_dir}"
  COMPILE_DEFINITIONS "$<$<CONFIG:Release>:J2_OPTIMIZED_REFERENCE>"
  COMPILE_OPTIONS "-ffp-contract=off")
set_source_files_properties("${_ofk_adsl_dir}/Job2_HostBridge.f90" TARGET_DIRECTORY aerodynlib PROPERTIES
  COMPILE_OPTIONS "-ffree-line-length-none;-ffp-contract=off")
message(STATUS "ofk overlay: aerodynlib: ad-setup-linear C++ setup (${_ofk_adsl_dir})")

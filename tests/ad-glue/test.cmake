# Unit ad-glue tests built inside the OpenFAST tree (included by src/cmake/ofk_views.cmake when BUILD_TESTING):
#   ofk_ad_glue_errstat   ofk::Err::set (common/ofk_errstat.hpp) against NWTC's SetErrStat, random sequences
# The system-level checks are scripts: tests/ad-glue/l0_adg.sh, errpath.sh, mutate.py (tests/ad-glue/unit.md).
set(_adg "${OFK_REPO}/tests/ad-glue")
add_executable(ofk_ad_glue_errstat_test "${_adg}/errstat_test.f90" "${_adg}/errstat_test.cpp")
target_include_directories(ofk_ad_glue_errstat_test PRIVATE "${OFK_SRC}/modules/kokkos/src")
set_target_properties(ofk_ad_glue_errstat_test PROPERTIES CXX_STANDARD 20 LINKER_LANGUAGE Fortran)
target_link_libraries(ofk_ad_glue_errstat_test nwtclibs stdc++)
add_test(NAME ofk_ad_glue_errstat COMMAND ofk_ad_glue_errstat_test)
set_tests_properties(ofk_ad_glue_errstat PROPERTIES LABELS "ofk;ad-glue")
# resid_test: AD_CalcConstrStateResidual in both glues (no ctest: it runs in a copy of an r-test case, tests/ad-glue/resid.sh)
add_executable(ofk_ad_glue_resid_test "${_adg}/resid_test.f90")
target_link_libraries(ofk_ad_glue_resid_test aerodyn_driver_subs)

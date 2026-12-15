# Round-trip test of the generated type views (notes/types-views.md), built inside the OpenFAST
# tree by src/cmake/ofk_views.cmake so that it links the same *_Types modules as the product.
#   ofk_types_views        Fortran fills every field of every type, C++ checks and writes through
#                          the view, Fortran checks what C++ wrote; plus the hand-written MeshType view
#   ofk_types_views_regen  the checked-in generated files match the generator
set(_tv "${OFK_REPO}/tests/types-views")
file(GLOB _tv_gen "${_tv}/gen/*_ViewsTest.f90" "${_tv}/gen/*_ViewsTest.cpp")
add_executable(ofk_types_views_test "${_tv}/main.f90" "${_tv}/mesh_test.cpp" ${_tv_gen})
target_compile_definitions(ofk_types_views_test PRIVATE OFK_VIEWS_BOUNDS_CHECK)
target_link_libraries(ofk_types_views_test aerodyn_driver_subs adilib aerodynlib aeroacousticslib basicaerolib nwtclibs ofk_kernels)
add_test(NAME ofk_types_views COMMAND ofk_types_views_test)
add_test(NAME ofk_types_views_regen COMMAND "${OFK_REPO}/tools/ofk-registry/regen.sh" --check)
set_tests_properties(ofk_types_views ofk_types_views_regen PROPERTIES LABELS "ofk;types")

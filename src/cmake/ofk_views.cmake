# Type views (notes/types-views.md): Fortran owns the registry types, C++ reads and writes them
# through generated views. Included by ofk_overlay.cmake when OPENFAST_KOKKOS=ON.
#
#   src/modules/nwtc-library/views/ofk_views_base.f90   -> nwtclibs (descriptor, kinds, MeshType view)
#   src/modules/<mod>/views/<X>_Views.f90 (generated)   -> the target that compiles <X>_Types.f90
#   src/modules/kokkos/src/types/*.hpp                  -> on ofk_kernels' include path already
#
# The generated files are checked in; tools/ofk-registry/regen.sh writes them and
# `regen.sh --check` (ctest ofk_types_views_regen) fails when they are stale.
function(_ofk_views_apply)
  target_sources(nwtclibs PRIVATE "${OFK_SRC}/modules/nwtc-library/views/ofk_views_base.f90")
  file(GLOB _views "${OFK_SRC}/modules/*/views/*_Views.f90")
  list(SORT _views)
  foreach(_v IN LISTS _views)
    file(RELATIVE_PATH _rel "${OFK_SRC}" "${_v}")                       # modules/<mod>/views/<X>_Views.f90
    string(REGEX REPLACE "/views/(.*)_Views\\.f90$" "/src/\\1_Types.f90" _types "${_rel}")
    set(_types "${CMAKE_SOURCE_DIR}/${_types}")
    set(_found FALSE)
    foreach(_tgt IN LISTS ARGN)
      get_target_property(_type ${_tgt} TYPE)
      if(_type STREQUAL "UTILITY" OR _type STREQUAL "GLOBAL_TARGET")
        continue()
      endif()
      get_target_property(_srcs ${_tgt} SOURCES)
      get_target_property(_tdir ${_tgt} SOURCE_DIR)
      foreach(_s IN LISTS _srcs)
        if(NOT _s MATCHES "^\\$<")
          get_filename_component(_abs "${_s}" ABSOLUTE BASE_DIR "${_tdir}")
          if(_abs STREQUAL _types)
            target_sources(${_tgt} PRIVATE "${_v}")
            message(STATUS "ofk views: ${_tgt}: + src/${_rel}")
            set(_found TRUE)
          endif()
        endif()
      endforeach()
    endforeach()
    if(NOT _found)
      message(FATAL_ERROR "ofk views: no target compiles ${_types}, needed by src/${_rel}")
    endif()
  endforeach()
  if(BUILD_TESTING)
    include("${OFK_REPO}/tests/types-views/test.cmake")
    include("${OFK_REPO}/tests/ad-glue/test.cmake")   # the first unit written on the views
  endif()
endfunction()

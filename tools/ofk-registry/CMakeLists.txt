# ofk_registry: the pin's registry parser (unmodified, compiled from deps/openfast) with our
# type-view back end. Stand-alone: cmake -S tools/ofk-registry -B <build>. See regen.sh.
cmake_minimum_required(VERSION 3.19)
project(ofk_registry CXX)
set(_pin ${CMAKE_CURRENT_LIST_DIR}/../../deps/openfast/modules/openfast-registry/src)
add_executable(ofk_registry
  main.cpp
  gen_views.cpp
  ${_pin}/registry_parse.cpp
  ${_pin}/registry.cpp
  ${_pin}/registry_gen_fortran.cpp
  ${_pin}/registry_gen_c.cpp)
target_include_directories(ofk_registry PRIVATE ${_pin})
target_compile_features(ofk_registry PRIVATE cxx_std_14)

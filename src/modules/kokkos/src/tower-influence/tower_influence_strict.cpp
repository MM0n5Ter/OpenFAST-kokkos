// Unit tower-influence, STRICT mode: baseline ISA, no FMA contraction (-ffp-contract=off, nvcc --fmad=false).
// Bitwise against the pin (OPENMP=OFF) on host. Same source as tower_influence_fast.cpp: only the namespace
// macro and the per-file flags (ofk_kernels.cmake) differ. Selection at run time: tower_influence.cpp.
#define OFK_TWR_NS strict
#include "tower_influence_body.hpp"

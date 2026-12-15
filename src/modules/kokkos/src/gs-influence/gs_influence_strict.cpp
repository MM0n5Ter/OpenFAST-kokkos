// Unit gs-influence, STRICT mode: baseline ISA, no FMA contraction (-ffp-contract=off, nvcc --fmad=false).
// Bitwise against the pin on host. Same source as gs_influence_fast.cpp: only the namespace macro and the
// per-file flags (ofk_kernels.cmake) differ. Selection at run time: gs_influence.cpp.
#define OFK_GS_NS strict
#include "gs_influence_body.hpp"

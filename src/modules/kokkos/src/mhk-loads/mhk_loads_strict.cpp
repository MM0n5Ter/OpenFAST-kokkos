// Unit mhk-loads, STRICT mode: baseline ISA, no FMA contraction (-ffp-contract=off, nvcc --fmad=false). Bitwise against the pin on host.
// Same source as the other mode TU: only the namespace macro and the per-file flags (ofk_kernels.cmake) differ.
// Selection at run time: mhk_loads.cpp.
#define OFK_MHK_NS strict
#include "mhk_loads_body.hpp"

// Unit mhk-loads, FAST mode: OFK_FAST_HOST_FLAGS (x86-64-v3), still no FMA contraction (-ffp-contract=off, --fmad=false): arithmetic-identical to strict by design (decision #16).
// Same source as the other mode TU: only the namespace macro and the per-file flags (ofk_kernels.cmake) differ.
// Selection at run time: mhk_loads.cpp.
#define OFK_MHK_NS fast
#include "mhk_loads_body.hpp"

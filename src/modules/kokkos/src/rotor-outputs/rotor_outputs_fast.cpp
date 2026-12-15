// Unit rotor-outputs, FAST mode: OFK_FAST_HOST_FLAGS (x86-64-v3), still no FMA contraction (-ffp-contract=off, --fmad=false): arithmetic-identical to strict by design (decision #16).
// Same source as the other mode TU: only the namespace macro and the per-file flags (ofk_kernels.cmake) differ.
// Selection at run time: rotor_outputs.cpp.
#define OFK_RO_NS fast
#include "rotor_outputs_body.hpp"

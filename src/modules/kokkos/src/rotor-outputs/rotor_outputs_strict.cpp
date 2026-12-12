// Unit rotor-outputs, STRICT mode: baseline ISA, no FMA contraction (-ffp-contract=off, nvcc --fmad=false). Bitwise against the pin on host.
// Same source as the other mode TU: only the namespace macro and the per-file flags (ofk_kernels.cmake) differ.
// Selection at run time: rotor_outputs.cpp.
#define OFK_RO_NS strict
#include "rotor_outputs_body.hpp"

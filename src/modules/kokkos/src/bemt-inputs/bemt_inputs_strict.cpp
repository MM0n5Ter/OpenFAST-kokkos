// Unit bemt-inputs, STRICT mode: baseline ISA, no FMA contraction (-ffp-contract=off). Bitwise against the
// pin (OPENMP=OFF) on host, the LAPACK_gemm products through the same BLAS. Same source as
// bemt_inputs_fast.cpp: only the namespace macro and the per-file flags (ofk_kernels.cmake) differ.
#define OFK_BI_NS strict
#include "bemt_inputs_body.hpp"

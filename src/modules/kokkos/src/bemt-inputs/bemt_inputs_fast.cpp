// Unit bemt-inputs, FAST mode: OFK_FAST_HOST_FLAGS, no FMA contraction (-ffp-contract=off); the only
// difference in arithmetic is the inline 3x3 product that replaces dgemm_ (OFK_BI_GEMM, card "Classes").
#define OFK_BI_NS fast
#include "bemt_inputs_body.hpp"

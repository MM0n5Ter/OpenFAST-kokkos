// Unit gs-influence, FAST mode: OFK_FAST_HOST_FLAGS (x86-64-v3), still no FMA contraction: the per-point work
// has no reduction whose order could change (the member sums are sequential and short), and FMA is the only
// thing fast could add. Decision #16: class B on host for both modes. Selection: gs_influence.cpp.
#define OFK_GS_NS fast
#include "gs_influence_body.hpp"

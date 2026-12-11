// Unit tower-influence, FAST mode: OFK_FAST_HOST_FLAGS (x86-64-v3), still no FMA contraction: the kernel is
// pointwise with no reduction, so there is no order to change, and FMA is the only thing fast could add.
// Decision #16: class B on host for both modes (like unit 4a's F0, decision #15). Selection: tower_influence.cpp.
#define OFK_TWR_NS fast
#include "tower_influence_body.hpp"

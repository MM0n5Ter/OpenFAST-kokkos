// Unit wake-convection, STRICT mode. Decision D2: both modes are class B (no FMA contraction, serial mean
// order), so this TU and its sibling compile the same body with -ffp-contract=off (ofk_kernels.cmake).
// Selection at run time (OFK_MODE / ofk_set_mode): wake_convection.cpp.
#define OFK_WC_NS strict
#include "wake_convection_body.hpp"


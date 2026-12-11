// SPDX-License-Identifier: Apache-2.0
#include "airfoilinfo.hpp"

using namespace ofk::afi;

extern "C" int ofk_afi_select(int mode, const double* axis, int count,
                              double re, double user, Bracket* br) {
    *br = select(mode, axis, count, re, user);
    return degenerate(*br);
}

extern "C" void ofk_afi_polar(const Table* low, const Table* high,
                              const Bracket* br, double angle, Polar* output) {
    *output = polar(*low, *high, *br, angle);
}

extern "C" void ofk_afi_parameters(const Parameters* low, const Parameters* high,
                                   const Bracket* br, int mode, Parameters* output) {
    *output = parameters(*low, *high, *br, mode);
}

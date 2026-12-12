// SPDX-License-Identifier: Apache-2.0
// Formula port from AeroAcoustics.f90: Log10AA, DIRECTH_TE, and TIPNOIS.
#ifndef OPENFAST_AEROACOUSTICS_TIP_NOISE_HPP
#define OPENFAST_AEROACOUSTICS_TIP_NOISE_HPP

#include "TipNoiseC.h"
#include <Kokkos_Core.hpp>
#include <Kokkos_MathematicalFunctions.hpp>

namespace openfast::aeroacoustics {

KOKKOS_INLINE_FUNCTION double log10_aa(double value) {
    constexpr double epsilon = 1.e-16;
    return Kokkos::log10(value > epsilon ? value : epsilon);
}

KOKKOS_INLINE_FUNCTION double directivity_high_te(double mach, double theta_deg, double phi_deg) {
    constexpr double degrad = .017453;
    const double mc = .8 * mach;
    const double theta = theta_deg * degrad;
    const double phi = phi_deg * degrad;
    const double half_sine = Kokkos::sin(theta / 2.);
    const double span_sine = Kokkos::sin(phi);
    const double convective = 1. + (mach - mc) * Kokkos::cos(theta);
    return 2. * (half_sine * half_sine) * (span_sine * span_sine)
        / ((1. + mach * Kokkos::cos(theta)) * (convective * convective));
}

struct TipNoisePrepared {
    double length;
    double maximum_velocity;
    double scale;
    bool zero_alpha;
};

KOKKOS_INLINE_FUNCTION TipNoisePrepared prepare_tip_noise(const AA_TipNoiseInputF64 &input) {
    if (input.alpha_deg == 0.) return {0., 0., 0., true};
    const double alpha = Kokkos::abs(input.alpha_deg) * input.alpha_ratio;
    const double mach = input.velocity / input.sound_speed;
    const double directivity = directivity_high_te(mach, input.theta_deg, input.phi_deg);
    double length;
    if (input.round_tip) length = .008 * alpha * input.chord;
    else if (Kokkos::abs(alpha) <= 2.) length = (.023 + .0169 * alpha) * input.chord;
    else length = (.0378 + .0095 * alpha) * input.chord;
    const double maximum_mach = (1. + .036 * alpha) * mach;
    const double maximum_velocity = maximum_mach * input.sound_speed;
    const double term = mach * mach * (maximum_mach * maximum_mach * maximum_mach)
        * (length * length) * directivity / (input.distance * input.distance);
    const double scale = term != 0. ? 10. * Kokkos::log10(term) : 0.;
    return {length, maximum_velocity, scale, false};
}

KOKKOS_INLINE_FUNCTION double tip_noise_band(const TipNoisePrepared &prepared, double frequency) {
    if (prepared.zero_alpha) return 0.;
    const double strouhal = frequency * prepared.length / prepared.maximum_velocity;
    const double shifted_log = log10_aa(strouhal) + .3;
    return 126. - 30.5 * (shifted_log * shifted_log) + prepared.scale;
}

} // namespace openfast::aeroacoustics
#endif

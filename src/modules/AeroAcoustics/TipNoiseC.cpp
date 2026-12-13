// SPDX-License-Identifier: Apache-2.0
#include "TipNoise.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>

namespace {
bool owns_runtime = false;

int result(int code, const char *text, char *message, size_t capacity) {
    if (message && capacity) std::snprintf(message, capacity, "%s", text);
    return code;
}

bool valid_input(const AA_TipNoiseInputF64 &v) {
    return std::isfinite(v.alpha_deg) && std::isfinite(v.alpha_ratio)
        && std::isfinite(v.chord) && std::isfinite(v.velocity)
        && std::isfinite(v.theta_deg) && std::isfinite(v.phi_deg)
        && std::isfinite(v.distance) && std::isfinite(v.sound_speed)
        && v.chord > 0. && v.velocity > 0. && v.distance > 0.
        && v.sound_speed > v.velocity && v.alpha_ratio >= 0.
        && (v.round_tip == 0 || v.round_tip == 1);
}
} // namespace

extern "C" size_t aa_tipnois_input_size_f64() { return sizeof(AA_TipNoiseInputF64); }

extern "C" int aa_tipnois_runtime_initialize(char *message, size_t capacity) {
    if (!message && capacity) return AA_TIPNOIS_INVALID_ARGUMENT;
    try {
        if (Kokkos::is_finalized())
            return result(AA_TIPNOIS_RUNTIME_ERROR, "Kokkos was already finalized", message, capacity);
        if (!Kokkos::is_initialized()) {
            Kokkos::initialize();
            owns_runtime = true;
        }
        return result(AA_TIPNOIS_SUCCESS, "", message, capacity);
    } catch (const std::exception &error) {
        return result(AA_TIPNOIS_RUNTIME_ERROR, error.what(), message, capacity);
    } catch (...) {
        return result(AA_TIPNOIS_RUNTIME_ERROR, "Unknown Kokkos initialization failure", message, capacity);
    }
}

extern "C" int aa_tipnois_runtime_finalize(char *message, size_t capacity) {
    if (!message && capacity) return AA_TIPNOIS_INVALID_ARGUMENT;
    try {
        if (owns_runtime && Kokkos::is_initialized() && !Kokkos::is_finalized()) {
            Kokkos::fence("TIPNOIS runtime shutdown");
            Kokkos::finalize();
        }
        owns_runtime = false;
        return result(AA_TIPNOIS_SUCCESS, "", message, capacity);
    } catch (const std::exception &error) {
        return result(AA_TIPNOIS_RUNTIME_ERROR, error.what(), message, capacity);
    } catch (...) {
        return result(AA_TIPNOIS_RUNTIME_ERROR, "Unknown Kokkos finalization failure", message, capacity);
    }
}

extern "C" int aa_tipnois_evaluate_f64(int32_t case_count, const AA_TipNoiseInputF64 *inputs,
                                      int32_t frequency_count, const double *frequencies,
                                      double *output, char *message, size_t capacity) {
    if (!message && capacity) return AA_TIPNOIS_INVALID_ARGUMENT;
    if (!Kokkos::is_initialized() || Kokkos::is_finalized())
        return result(AA_TIPNOIS_NOT_INITIALIZED, "Initialize Kokkos before evaluation", message, capacity);
    if (case_count < 0 || frequency_count <= 0 || !frequencies
        || (case_count > 0 && (!inputs || !output)))
        return result(AA_TIPNOIS_INVALID_ARGUMENT, "Invalid count or null array", message, capacity);
    const size_t cases = static_cast<size_t>(case_count);
    const size_t bands = static_cast<size_t>(frequency_count);
    if (cases > std::numeric_limits<size_t>::max() / bands / sizeof(double))
        return result(AA_TIPNOIS_INVALID_ARGUMENT, "Output extent overflows size_t", message, capacity);
    for (size_t band = 0; band < bands; ++band)
        if (!std::isfinite(frequencies[band]) || frequencies[band] <= 0.)
            return result(AA_TIPNOIS_INVALID_ARGUMENT, "Frequencies must be finite positive Hz", message, capacity);
    for (size_t i = 0; i < cases; ++i)
        if (!valid_input(inputs[i]))
            return result(AA_TIPNOIS_INVALID_ARGUMENT, "Input violates the subsonic FP64 TIPNOIS domain", message, capacity);
    if (!cases) return result(AA_TIPNOIS_SUCCESS, "", message, capacity);
    try {
        using Execution = Kokkos::DefaultExecutionSpace;
        using Memory = Execution::memory_space;
        using InputHost = Kokkos::View<const AA_TipNoiseInputF64 *, Kokkos::HostSpace,
                                       Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
        using FrequencyHost = Kokkos::View<const double *, Kokkos::HostSpace,
                                           Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
        Kokkos::View<AA_TipNoiseInputF64 *, Memory> device_inputs("tipnois inputs", cases);
        Kokkos::View<double *, Memory> device_frequencies("tipnois frequencies", bands);
        Kokkos::View<openfast::aeroacoustics::TipNoisePrepared *, Memory> prepared("tipnois local coefficients", cases);
        Kokkos::View<double **, Kokkos::LayoutLeft, Memory> spectra("tipnois spectra", bands, cases);
        Kokkos::deep_copy(device_inputs, InputHost(inputs, cases));
        Kokkos::deep_copy(device_frequencies, FrequencyHost(frequencies, bands));
        Kokkos::parallel_for("TIPNOIS prepare", Kokkos::RangePolicy<Execution>(0, case_count),
            KOKKOS_LAMBDA(int i) { prepared(i) = openfast::aeroacoustics::prepare_tip_noise(device_inputs(i)); });
        Kokkos::parallel_for("TIPNOIS bands",
            Kokkos::MDRangePolicy<Execution, Kokkos::Rank<2>>({0, 0}, {case_count, frequency_count}),
            KOKKOS_LAMBDA(int i, int band) {
                spectra(band, i) = openfast::aeroacoustics::tip_noise_band(prepared(i), device_frequencies(band));
            });
        Execution().fence("TIPNOIS synchronous result");
        const auto host = Kokkos::create_mirror_view_and_copy(Kokkos::HostSpace(), spectra);
        const size_t values = cases * bands;
        for (size_t i = 0; i < values; ++i)
            if (!std::isfinite(host.data()[i]))
                return result(AA_TIPNOIS_NONFINITE_RESULT, "TIPNOIS produced a non-finite spectrum", message, capacity);
        std::copy(host.data(), host.data() + values, output);
        return result(AA_TIPNOIS_SUCCESS, "", message, capacity);
    } catch (const std::exception &error) {
        return result(AA_TIPNOIS_RUNTIME_ERROR, error.what(), message, capacity);
    } catch (...) {
        return result(AA_TIPNOIS_RUNTIME_ERROR, "Unknown Kokkos evaluation failure", message, capacity);
    }
}

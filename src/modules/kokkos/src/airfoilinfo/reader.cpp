// SPDX-License-Identifier: Apache-2.0
// Host translation of NREL OpenFAST AirfoilInfo.f90 and NWTC_Num.f90 (12fa3fc).
#include "reader.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <limits>

namespace {
// EqualRealNos8 uses an absolute floor plus the magnitude of the sum.
bool equal_real(double a, double b) noexcept {
    constexpr double tolerance = 50.0 * std::numeric_limits<double>::epsilon();
    return std::abs(a - b) <= std::max(std::abs(a + b), 1.0) * tolerance;
}
} // namespace

extern "C" int ofk_afi_columns(int cm, int cpmin, int* lift, int* drag,
                                int* moment, int* pressure) noexcept {
    *lift = 1;
    *drag = 2;
    int count = 2;
    *moment = cm > 0 ? ++count : 0;
    *pressure = cpmin > 0 ? ++count : 0;
    return count;
}

extern "C" int ofk_afi_parse_polar(const char* records, int width, int rows, const int* columns,
                                    int fields, double radians_per_degree, double* scratch,
                                    double* alpha, double* coefs) noexcept {
    // ProcessComFile has already expanded includes and stripped comments. Read
    // only the requested columns, exactly like NWTC's list-directed array read.
    auto space = [](char c) { return c == ' ' || c == '\t'; };
    for (int i = 0; i < rows; ++i) {
        const char* pos = records + static_cast<std::size_t>(i) * width;
        const char* end = pos + width;
        for (int j = 0; j < fields; ++j) {
            while (pos < end && space(*pos)) ++pos;
            const auto number = std::from_chars(pos, end, scratch[j]);
            if (number.ec != std::errc{} || !std::isfinite(scratch[j])) return i;
            pos = number.ptr;
            // Never accept a partial token, e.g. a Fortran D exponent.
            if (pos < end && !space(*pos)) return i;
        }
        ofk_afi_read_row(columns, scratch, radians_per_degree, i + 1, rows, alpha, coefs);
    }
    return rows;
}

extern "C" void ofk_afi_read_row(const int* columns, const double* values, double radians_per_degree,
                                  int row, int rows, double* alpha, double* coefs) noexcept {
    const auto i = static_cast<std::size_t>(row - 1);
    alpha[i] = values[columns[0] - 1] * radians_per_degree;
    std::size_t offset = i;
    for (int field = 1; field < 5; ++field) {
        if (columns[field] > 0) {
            coefs[offset] = values[columns[field] - 1];
            offset += rows;
        }
    }
}

extern "C" void ofk_afi_check_polar(int rows, int data_columns, double pi, const double* alpha,
                                     const double* coefs, int* constant, int* bad_endpoints) noexcept {
    // The pin treats two rows as a constant table, then diagnoses any mismatch.
    bool is_constant = true;
    bool periodic = true;
    for (int column = 0; column < data_columns; ++column) {
        const double* values = coefs + static_cast<std::size_t>(column) * rows;
        if (rows > 1 && !equal_real(values[0], values[rows - 1])) periodic = false;
        if (rows >= 3 && is_constant) {
            for (int i = 1; i < rows; ++i) {
                if (!equal_real(values[i - 1], values[i])) {
                    is_constant = false;
                    break;
                }
            }
        }
    }
    if (!is_constant && (!equal_real(alpha[0], -pi) || !equal_real(alpha[rows - 1], pi))) {
        periodic = false;
    }
    *constant = is_constant;
    *bad_endpoints = !periodic;
}

extern "C" int ofk_afi_axis(int tables, int mode, int linear_re, double* reynolds,
                             const double* control, double* axis) noexcept {
    constexpr int reynolds_mode = 2;
    if (mode == reynolds_mode) {
        for (int i = 1; i < tables; ++i) {
            if (control[i] != control[0]) return i + 1;
        }
        for (int i = 0; i < tables; ++i) {
            if (reynolds[i] < 0.0) return -(i + 1);
            reynolds[i] = std::max(reynolds[i], 0.001);
            axis[i] = linear_re ? reynolds[i] : std::log(reynolds[i]);
        }
    } else {
        axis[0] = control[0];
        for (int i = 1; i < tables; ++i) {
            if (reynolds[i] != reynolds[0]) return i + 1;
            axis[i] = control[i];
        }
    }
    return 0;
}

extern "C" int ofk_afi_build_splines(int order, int rows, int columns, const double* alpha,
                                      const double* coefs, double* splines) noexcept {
    if ((order != 1 && order != 3) || rows < 3) return 1;
    const int intervals = rows - 1;
    const auto plane = static_cast<std::size_t>(intervals) * columns;
    for (int c = 0; c < columns; ++c) {
        const double* y = coefs + static_cast<std::size_t>(c) * rows;
        double* constant = splines + static_cast<std::size_t>(c) * intervals;
        double* slope = constant + plane;
        double* quadratic = slope + plane;
        double* cubic = quadratic + plane;
        for (int i = 0; i < intervals; ++i) {
            const double dx = alpha[i + 1] - alpha[i];
            if (equal_real(dx, 0.0)) return 1;
            constant[i] = y[i];
            slope[i] = (y[i + 1] - y[i]) / dx;
            quadratic[i] = 0.0;
            cubic[i] = 0.0;
        }
        if (order == 1) continue;

        // Match CubicSplineInitM's first equation and recurrence, including
        // the repeated first slope difference. Reuse the two unused planes
        // for the diagonal and RHS until back substitution consumes them.
        double* diagonal = quadratic;
        double* rhs = cubic;
        diagonal[0] = 2.0 * ((alpha[2] - alpha[1]) + (alpha[1] - alpha[0]));
        rhs[0] = 6.0 * (slope[1] - slope[0]);
        for (int i = 1; i < intervals; ++i) {
            if (equal_real(diagonal[i - 1], 0.0)) return 1;
            const double left = alpha[i] - alpha[i - 1];
            const double right = alpha[i + 1] - alpha[i];
            diagonal[i] = 2.0 * (left + right) - left * left / diagonal[i - 1];
            rhs[i] = 6.0 * (slope[i] - slope[i - 1]) - left * rhs[i - 1] / diagonal[i - 1];
        }
        double high = 0.0;
        for (int i = intervals - 1; i >= 0; --i) {
            const double dx = alpha[i + 1] - alpha[i];
            const double low = (rhs[i] - dx * high) / diagonal[i];
            slope[i] -= dx * (high / 6.0 + low / 3.0);
            quadratic[i] = 0.5 * low;
            cubic[i] = (high - low) / (6.0 * dx);
            high = low;
        }
    }
    return 0;
}

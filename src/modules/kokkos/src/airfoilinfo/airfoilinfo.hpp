// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <Kokkos_Macros.hpp>
#include <Kokkos_MathematicalFunctions.hpp>

namespace ofk::afi {

// Layouts mirrored by the ISO_C_BINDING shim. Column numbers remain one-based.
enum Mode : int { single = 1, log_re = 2, control = 3, linear_re = 4 };

struct Table {
    const double *alpha, *values, *spline;
    int rows, columns, cl, cd, cm, cp_min, separation, constant;
    double cd0, cm0;
};

struct Polar {
    double cl, cd, cm, cp_min, cd0, cm0, separation, separated, attached;
};

// Registry order, independent of the layout of a Fortran derived type.
struct Parameters {
    double values[44];
};

struct Bracket {
    int lower, upper;
    double distance, width;
};

inline constexpr double pi = 0x1.921fb54442d18p+1;
inline constexpr double turn = 2.0 * pi;

KOKKOS_INLINE_FUNCTION
bool near(double x, double y) {
    const double scale = Kokkos::abs(x + y);
    return Kokkos::abs(x - y) <= (scale > 1 ? scale : 1) * (50 * 0x1p-52);
}

KOKKOS_INLINE_FUNCTION
double wrap(double angle) {
    double positive = Kokkos::fmod(angle, turn);
    if (positive < 0) positive += turn;
    if (positive == 0) return 0;
    return positive > pi ? positive - turn : positive;
}

// Both LocateBin and FindBoundingTables select the right segment on a knot.
KOKKOS_INLINE_FUNCTION
int lower_index(const double* axis, int size, double value) {
    int lo = 0, hi = size - 1;
    while (hi - lo > 1) {
        const int mid = lo + (hi - lo) / 2;
        if (value >= axis[mid]) lo = mid;
        else hi = mid;
    }
    return lo;
}

KOKKOS_INLINE_FUNCTION
Bracket select(int mode, const double* axis, int count, double re, double user) {
    if (mode == single || count == 1) return {0, 0, 0, 0};
    const double x = mode == log_re ? Kokkos::log(re) : (mode == linear_re ? re : user);
    if (x <= axis[0]) return {0, 0, 0, 0};
    if (x >= axis[count-1]) return {count-1, count-1, 0, 0};
    const int lo = lower_index(axis, count, x);
    return {lo, lo + 1, x - axis[lo], axis[lo + 1] - axis[lo]};
}

KOKKOS_INLINE_FUNCTION
bool degenerate(Bracket b) {
    return b.lower != b.upper && near(0, b.width);
}

KOKKOS_INLINE_FUNCTION
Polar at_angle(const Table& table, double angle) {
    double y[7] = {};
    const int n = table.rows;
    const double x = table.constant ? 0 : wrap(angle);
    if (table.constant || x <= table.alpha[0] || x >= table.alpha[n-1]) {
        const int row = table.constant || x <= table.alpha[0] ? 0 : n-1;
        for (int j = 0; j < table.columns; ++j) y[j] = table.values[row + n*j];
    } else {
        const int lo = lower_index(table.alpha, n, x);
        const double dx = x - table.alpha[lo];
        const double dx2 = dx*dx;
        const double dx3 = dx2*dx;
        const int stride = (n-1)*table.columns;
        for (int j = 0; j < table.columns; ++j) {
            const double* s = table.spline + lo + (n-1)*j;
            y[j] = s[0] + s[stride]*dx + s[2*stride]*dx2 + s[3*stride]*dx3;
        }
    }
    const int f = table.separation;
    return {y[table.cl-1], y[table.cd-1], table.cm ? y[table.cm-1] : 0,
            table.cp_min ? y[table.cp_min-1] : 0, table.cd0, table.cm0,
            f ? y[f-1] : 0, f ? y[f] : 0, f ? y[f+1] : 0};
}

struct Weights {
    double a, b;

    KOKKOS_INLINE_FUNCTION
    explicit Weights(Bracket br) : a(-(br.distance-br.width)/br.width), b(br.distance/br.width) {}

    KOKKOS_INLINE_FUNCTION
    double mix(double x, double y) const { return a*x + b*y; }
};

// Callers check degenerate() before evaluation so the host can emit the
// original registry error. Each table may have a different angular grid.
KOKKOS_INLINE_FUNCTION
Polar polar(const Table& low, const Table& high, Bracket br, double angle) {
    Polar p = at_angle(low, angle);
    if (br.lower != br.upper) {
        const auto q = at_angle(high, angle);
        const Weights w(br);
        p = {w.mix(p.cl,q.cl), w.mix(p.cd,q.cd), w.mix(p.cm,q.cm),
             w.mix(p.cp_min,q.cp_min), w.mix(p.cd0,q.cd0), w.mix(p.cm0,q.cm0),
             w.mix(p.separation,q.separation), w.mix(p.separated,q.separated),
             w.mix(p.attached,q.attached)};
    }
    if (p.separation < 0) p.separation = 0;
    if (p.separation > 1) p.separation = 1;
    return p;
}

KOKKOS_INLINE_FUNCTION
double angle_mix(double x, double y, Bracket br) {
    if (x == y) return x;
    y += Kokkos::trunc((x-y)/turn)*turn;
    for (int i = 0; i < 10 && Kokkos::abs(x-y) > pi && !near(x,y); ++i)
        y += Kokkos::copysign(turn,x-y);
    return x + (y-x)*br.distance/br.width;
}

KOKKOS_INLINE_FUNCTION
Parameters parameters(const Parameters& low, const Parameters& high, Bracket br, int mode) {
    Parameters result = low;
    if (br.lower != br.upper) {
        const Weights w(br);
        for (int i = 0; i < 44; ++i) {
            // alpha0/1/2, upper/lower, reverse flow, upper/lower breaks.
            const bool angle = i < 3 || i == 35 || i == 36 || i == 39 || i == 40 || i == 42;
            result.values[i] = angle ? angle_mix(low.values[i], high.values[i], br)
                                     : w.mix(low.values[i], high.values[i]);
        }
    }
    if (mode != single)
        for (int i = 0; i < 3; ++i) result.values[i] = wrap(result.values[i]);
    return result;
}
} // namespace ofk::afi

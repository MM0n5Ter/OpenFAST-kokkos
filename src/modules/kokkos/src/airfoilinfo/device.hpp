// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "airfoilinfo.hpp"
#include <Kokkos_Core.hpp>
#include <algorithm>
#include <stdexcept>

namespace ofk::afi {

// Borrow this handle only while its owner is alive. It can be captured by
// value in a caller's kernel, with one search for both sets of coefficients.
struct Lookup {
    const Table* tables;
    const Parameters* ua;
    const double* axis;
    int count, mode;

    KOKKOS_INLINE_FUNCTION
    Bracket find(double re, double user) const { return select(mode, axis, count, re, user); }

    KOKKOS_INLINE_FUNCTION
    Polar coefficients(Bracket b, double angle) const {
        return polar(tables[b.lower], tables[b.upper], b, angle);
    }

    KOKKOS_INLINE_FUNCTION
    Parameters ua_coefficients(Bracket b) const {
        return parameters(ua[b.lower], ua[b.upper], b, mode);
    }
};

// One immutable snapshot per initialized airfoil. Copying the owner shares
// the Kokkos allocations. No global cache, host pointers or per-query copies.
template<class Space = Kokkos::DefaultExecutionSpace::memory_space>
class DeviceAirfoil {
    Kokkos::View<Table*, Space> tables_;
    Kokkos::View<Parameters*, Space> ua_;
    Kokkos::View<double*, Space> data_;
    int mode_;

public:
    DeviceAirfoil(const Table* tables, const Parameters* ua, const double* axis, int count, int mode)
        : mode_(mode) {
        if (!tables || !ua || count < 1 || mode < single || mode > linear_re ||
            (count > 1 && mode != single && !axis))
            throw std::invalid_argument("Invalid AFI snapshot");
        const int coordinates = mode == single || count == 1 ? 0 : count;
        std::size_t size = coordinates;
        for (int i = 0; i < count; ++i) {
            const Table& t = tables[i];
            if (t.rows < 1 || !t.values || t.columns < 2 || t.columns > 7 ||
                t.cl < 1 || t.cl > t.columns || t.cd < 1 || t.cd > t.columns ||
                t.cm < 0 || t.cm > t.columns || t.cp_min < 0 || t.cp_min > t.columns ||
                t.separation < 0 || (t.separation && t.separation+2 > t.columns) ||
                (!t.constant && (!t.alpha || !t.spline || t.rows < 2)))
                throw std::invalid_argument("Invalid AFI table");
            const std::size_t n = t.rows;
            size += n*t.columns;
            if (!t.constant) size += n + 4*(n-1)*t.columns;
        }
        tables_ = decltype(tables_)("AFI tables", count);
        ua_ = decltype(ua_)("AFI UA parameters", count);
        data_ = decltype(data_)("AFI axis and polars", size);
        auto ht = Kokkos::create_mirror_view(tables_);
        auto hu = Kokkos::create_mirror_view(ua_);
        auto hd = Kokkos::create_mirror_view(data_);
        std::size_t offset = 0;
        auto store = [&](const double* source, std::size_t n) {
            auto* device_address = data_.data() + offset;
            std::copy_n(source, n, hd.data()+offset);
            offset += n;
            return device_address;
        };
        if (coordinates) store(axis, coordinates);
        for (int i = 0; i < count; ++i) {
            Table t = tables[i];
            const std::size_t n = t.rows;
            t.values = store(t.values, n*t.columns);
            t.alpha = t.constant ? nullptr : store(t.alpha, n);
            t.spline = t.constant ? nullptr : store(t.spline, 4*(n-1)*t.columns);
            ht(i) = t;
            hu(i) = ua[i];
        }
        Kokkos::deep_copy(data_, hd);
        Kokkos::deep_copy(ua_, hu);
        Kokkos::deep_copy(tables_, ht);
    }

    Lookup lookup() const {
        return {tables_.data(), ua_.data(), data_.data(), tables_.extent_int(0), mode_};
    }
};
} // namespace ofk::afi

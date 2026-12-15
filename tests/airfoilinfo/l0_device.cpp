// SPDX-License-Identifier: Apache-2.0
#include "airfoilinfo/device.hpp"
#include <algorithm>
#include <cmath>
#include <bit>
#include <cstdint>
#include <vector>
#include <cstdio>
#include <type_traits>

using namespace ofk::afi;
using Exec = Kokkos::DefaultExecutionSpace;
#ifdef AFI_REQUIRE_CUDA
static_assert(std::is_same_v<Exec, Kokkos::Cuda>, "AFI GPU tests must execute on CUDA");
#endif

namespace {
struct Query { double alpha, re, user; };
struct Result { Polar p; Parameters u; int status; };

int run(const Table* tables, const Parameters* ua, const double* axis, int count, int mode,
        const double* angle, const double* re, const double* user,
        const double* expected_polar, const double* expected_ua, int n) {
    DeviceAirfoil owner(tables, ua, axis, count, mode);
    const Lookup af = owner.lookup();
    Kokkos::View<Query*> inputs("AFI queries", n);
    Kokkos::View<Result*> results("AFI results", n);
    auto host_inputs = Kokkos::create_mirror_view(inputs);
    for (int i = 0; i < n; ++i) host_inputs(i) = {angle[i], re[i], user[i]};
    Kokkos::deep_copy(inputs, host_inputs);
    // Repeat the launch on the same allocation, then validate both snapshots.
    double worst = 0;
    std::vector<std::uint64_t> first(53*n);
    for (int pass = 0; pass < 2; ++pass) {
        Kokkos::parallel_for("AFI lookup", Kokkos::RangePolicy<Exec>(0,n), KOKKOS_LAMBDA(int i) {
            const Query q = inputs(i);
            const Bracket b = af.find(q.re, q.user);
            results(i).status = degenerate(b);
            if (!results(i).status) {
                results(i).p = af.coefficients(b, q.alpha);
                results(i).u = af.ua_coefficients(b);
            }
        });
        Kokkos::fence();
        auto host = Kokkos::create_mirror_view_and_copy(Kokkos::HostSpace{}, results);
        for (int i = 0; i < n; ++i) {
            if (host(i).status) return 1;
            const auto& p = host(i).p;
            const double values[] = {p.cl,p.cd,p.cm,p.cp_min,p.cd0,p.cm0,p.separation,p.separated,p.attached};
            for (int j = 0; j < 53; ++j) {
                const double x = j < 9 ? values[j] : host(i).u.values[j-9];
                const double ref = j < 9 ? expected_polar[9*i+j] : expected_ua[44*i+j-9];
                const auto bits = std::bit_cast<std::uint64_t>(x);
                if (!pass) first[53*i+j] = bits;
                else if (bits != first[53*i+j]) {
                    std::fprintf(stderr, "AFI non-repeatable result at query %d field %d\n", i, j);
                    return 4;
                }
                const double error = std::abs(x-ref)/std::max(1.0,std::abs(ref));
                if (!std::isfinite(error) || error > 1.e-12) {
                    std::fprintf(stderr, "AFI query %d field %d: %.17g vs %.17g (scaled %.3g)\n",i,j,x,ref,error);
                    return 2;
                }
                worst = std::max(worst,error);
            }
        }
    }
    std::printf("AFI backend=%s queries=%d fields=53 passes=2 max_scaled_error=%.17g\n", Exec::name(), n, worst);
    return 0;
}
} // namespace

extern "C" int ofk_afi_test_device(const Table* tables, const Parameters* ua, const double* axis,
                                   int count, int mode, const double* angle, const double* re,
                                   const double* user, const double* polar_ref, const double* ua_ref, int n) {
    try {
        Kokkos::ScopeGuard guard;
        return run(tables, ua, axis, count, mode, angle, re, user, polar_ref, ua_ref, n);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "AFI device test: %s\n",e.what());
        return 3;
    }
}

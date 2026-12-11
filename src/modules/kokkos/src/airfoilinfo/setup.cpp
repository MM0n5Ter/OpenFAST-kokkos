// SPDX-License-Identifier: Apache-2.0
// Host-only port of AirfoilInfo's CalculateUACoeffs. All angles are radians.
// The two NWTC numerical primitives are shared with the Fortran reference.
#include "setup.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

// GNU Fortran uses glibc's vector sin/cos for this array operation at -O3.
// Tell GCC about the same vector functions without enabling fast-math or
// relaxing reassociation, NaN handling, or contraction elsewhere.
#if defined(__GLIBC__) && defined(__x86_64__) && defined(__GNUC__) && !defined(__clang__)
#if __GLIBC_PREREQ(2, 22)
extern "C" double sin(double) noexcept __attribute__((simd("notinbranch")));
extern "C" double cos(double) noexcept __attribute__((simd("notinbranch")));
#endif
#endif

extern "C" void ofk_afi_gels(int n, double* a, double* b);
extern "C" void ofk_afi_smooth(int n, const double* alpha, const double* slope, double* smoothed);

namespace {

// Match NWTC_Num's EqualRealNos8, including its near-zero tolerance.
bool equal(double a, double b) {
  constexpr double tol = 50 * std::numeric_limits<double>::epsilon();
  return std::abs(a - b) <= std::max(std::abs(a + b), 1.0) * tol;
}

double linear(double v, const double* x, const double* y, int i) {
  return (y[i + 1] - y[i]) * (v - x[i]) / (x[i + 1] - x[i]) + y[i];
}

double interpolate(double v, const double* x, const double* y, int n) {
  if (v <= x[0]) return y[0];
  if (v >= x[n - 1]) return y[n - 1];
  // Setup precedes spline validation, so bound the walk even on a bad grid.
  int i = 0;
  while (i < n - 2 && v >= x[i + 1]) ++i;
  return linear(v, x, y, i);
}

// The attached-flow construction uses three points and extrapolates at both ends.
double extrapolate(double v, const double (&x)[3], const double (&y)[3]) {
  const int i = v <= x[0] ? 0 : (v >= x[2] || v >= x[1] ? 1 : 0);
  return linear(v, x, y, i);
}

// NWTC fZeros treats zero as nonnegative. Preserve encounter order for ties.
template <class Visit>
void roots(const double* x, const double* f, int n, double period, Visit visit) {
  for (int i = 1; i < n; ++i) {
    if ((f[i] < 0) != (f[i - 1] < 0))
      visit(x[i] - f[i] * (x[i] - x[i - 1]) / (f[i] - f[i - 1]));
  }
  if (period > 0 && (f[0] < 0) != (f[n - 1] < 0))
    visit(x[0] - f[0] * (x[0] - x[n - 1] + period) / (f[0] - f[n - 1]));
}

double fraction(double ratio) {
  const double t = 2.0 * std::sqrt(ratio) - 1.0;
  return t * t;
}

struct Polar {
  int n;
  const double *alpha, *cl, *cd, *cm;
  double *f, *separated, *attached;
  double *cn, *mid, *raw, *smooth;
  double d2r, r2d, half_pi, two_pi;
  AfiSetupParameters& p;
  const AfiSetupDefaults& derive;

  void defaults(bool full_circle) {
    if (derive.eta_e) p.eta_e = 1.0;
    if (derive.k0) p.k0 = 0.0;
    if (derive.k1) p.k1 = 0.0;
    if (derive.k2) p.k2 = 0.0;
    if (derive.k3) p.k3 = 0.0;
    if (derive.k1_hat) p.k1_hat = 0.0;
    if (derive.S1) p.S1 = 0.0;
    if (derive.S2) p.S2 = 0.0;
    if (derive.S3) p.S3 = 0.0;
    if (derive.S4) p.S4 = 0.0;
    if (derive.T_f0) p.T_f0 = 3.0;
    if (derive.T_V0) p.T_V0 = 6.0;
    if (derive.T_p) p.T_p = 1.7;
    if (derive.T_VL) p.T_VL = 11.0;
    if (derive.b1) p.b1 = 0.14;
    if (derive.b2) p.b2 = 0.53;
    if (derive.b5) p.b5 = 5.0;
    if (derive.A1) p.A1 = 0.3;
    if (derive.A2) p.A2 = 0.7;
    if (derive.A5) p.A5 = 1.0;
    if (derive.x_cp_bar) p.x_cp_bar = 0.2;
    if (derive.filtCutOff) p.filtCutOff = 0.5;
    if (derive.St_sh) p.St_sh = full_circle ? 0.14 : 0.19;
    if (derive.UACutout) p.UACutout = full_circle ? 2 * two_pi : 45 * d2r;
    if (derive.UACutout_delta) p.UACutout_delta = full_circle ? d2r : 5 * d2r;
    p.UACutout_blend = std::max(0.0, std::abs(p.UACutout) - std::abs(p.UACutout_delta));
  }

  void cylinder_defaults() {
    if (derive.alpha0) p.alpha0 = 0;
    if (derive.C_nalpha) p.C_nalpha = 0;
    if (derive.C_lalpha) p.C_lalpha = 0;
    if (derive.Cm0) p.Cm0 = 0;
    if (derive.alpha1) p.alpha1 = 10 * d2r;
    if (derive.alpha2) p.alpha2 = -10 * d2r;
    if (derive.Cn1) p.Cn1 = 0;
    if (derive.Cn2) p.Cn2 = 0;
    if (derive.alphaLower) p.alphaLower = -5 * d2r;
    if (derive.alphaUpper) p.alphaUpper = 5 * d2r;
  }

  // Start at minimum drag and walk outwards until the smoothed Cn slope
  // falls below 90 percent of its running maximum.
  int slope_limit(int start, int end, int step, double maximum) const {
    int i = start;
    for (;;) {
      if (smooth[i] > maximum) maximum = smooth[i];
      else if (smooth[i] < 0.9 * maximum) break;
      if (i == end) break;
      i += step;
    }
    return i;
  }

  void fit_slopes(int min_drag, double limit) {
    const int last = n - 2;  // Last midpoint index.
    int high = 0, low = 0;
    for (int i = 0; i <= last; ++i) {
      raw[i] = (cn[i + 1] - cn[i]) / (alpha[i + 1] - alpha[i]);
      mid[i] = 0.5 * (alpha[i + 1] + alpha[i]);
      if (mid[i] < limit) high = std::min(i + 1, last);
    }
    for (int i = 0; i <= last; ++i) {
      if (mid[i] > -limit) {
        low = std::max(i - 1, 0);
        break;
      }
    }
    if (high - low < 3) high = std::min(low + 2, last);
    if (high - low < 3) low = std::max(high - 2, 0);
    // Upstream also smooths a Cl slope array that is never read.
    ofk_afi_smooth(n - 1, mid, raw, smooth);
    const double initial = interpolate(alpha[min_drag], mid, smooth, n - 1);
    int upper = high;
    if (derive.alphaUpper) {
      upper = slope_limit(std::min(min_drag, last), high < min_drag ? last : high, 1, initial);
      if (upper == min_drag) p.alphaUpper = alpha[min_drag];
      else {
        upper = std::max(0, upper - 1);
        p.alphaUpper = mid[upper];
      }
    }
    if (derive.alphaLower) {
      const int start = std::min(upper, min_drag);
      const int lower = slope_limit(start, start < low ? 0 : low, -1, initial);
      p.alphaLower = lower == min_drag ? alpha[min_drag] : mid[std::min(lower + 1, last)];
    }
    if (derive.C_nalpha || derive.C_lalpha || derive.alpha0) {
      const double margin = 0.2 * (p.alphaUpper - p.alphaLower);
      while (low < high - 1 && alpha[low] < p.alphaLower + margin) ++low;
      while (high > low + 1 && alpha[high] > p.alphaUpper - margin) --high;
      fit_linear_region(low, high - low + 1);
    }
    if (derive.Cm0) p.Cm0 = cm ? interpolate(p.alpha0, alpha, cm, n) : 0;
  }

  // Fit Cn and Cl against [alpha, 1] in one call to LAPACK gels.
  void fit_linear_region(int low, int count) {
    if (count < 2) {
      if (derive.C_nalpha) p.C_nalpha = std::numeric_limits<double>::epsilon();
      if (derive.C_lalpha) p.C_lalpha = std::numeric_limits<double>::epsilon();
      if (derive.alpha0) p.alpha0 = 0;
      return;
    }
    // The slope workspace and the not-yet-filled UA columns are contiguous.
    // Reuse two columns of each to hold A and B with leading dimension count.
    double* a = raw;
    double* b = f;
    std::copy_n(alpha + low, count, a);
    std::fill_n(a + count, count, 1.0);
    std::copy_n(cn + low, count, b);
    std::copy_n(cl + low, count, b + count);
    ofk_afi_gels(count, a, b);
    if (derive.C_nalpha) p.C_nalpha = b[0];
    if (derive.C_lalpha) p.C_lalpha = b[count];
    if (derive.alpha0) p.alpha0 = equal(b[0], 0) ? 0 : -b[1] / b[0];
  }

  // Cl-based separation for the HGM and Oye models.
  void lift_separation() {
    const bool zero = equal(p.C_lalpha, 0);
    int lo = -1, hi = -1;
    for (int i = 0; i < n; ++i) {
      attached[i] = zero ? 0 : p.C_lalpha * (alpha[i] - p.alpha0);
      if (zero) {
        f[i] = 0;
        separated[i] = cl[i];
      } else {
        f[i] = equal(alpha[i], p.alpha0) ? 1 : fraction(std::max(0.0, cl[i] / attached[i]));
        if (f[i] < 1) separated[i] = (cl[i] - attached[i] * f[i]) / (1 - f[i]);
        else {
          f[i] = 1;
          separated[i] = cl[i] / 2;
        }
      }
      // Minima nearest the linear region win ties on each side.
      if (alpha[i] < p.alphaLower && (lo < 0 || f[i] <= f[lo])) lo = i;
      if (alpha[i] > p.alphaUpper && (hi < 0 || f[i] < f[hi])) hi = i;
    }
    if (lo < 0) lo = 0;
    if (hi < 0) hi = n - 1;
    p.alphaBreakLower = alpha[lo];
    p.alphaBreakUpper = alpha[hi];
    p.CnBreakLower = attached[lo];
    p.CnBreakUpper = attached[hi];
    const double slope = (p.CnBreakUpper - p.CnBreakLower) /
                         ((p.alphaBreakUpper - two_pi) - p.alphaBreakLower);
    for (int i = 0; i < n; ++i) {
      const double inviscid = attached[i];
      if (i <= lo || i >= hi) {
        attached[i] = i >= hi ? (alpha[i] - p.alphaBreakUpper) * slope + p.CnBreakUpper
                              : (alpha[i] - p.alphaBreakLower) * slope + p.CnBreakLower;
        separated[i] = cl[i];
        f[i] = 0;
      }
      if (!zero) {
        f[i] = equal(inviscid, separated[i]) ? 1 :
               std::min(1.0, std::max(0.0, (cl[i] - separated[i]) / (inviscid - separated[i])));
      }
    }
  }

  void attached_flow(int lo, int hi) {
    p.alphaLower = alpha[lo];
    p.alphaUpper = alpha[hi];
    const double upper = (cn[hi - 1] - cn[hi]) / (alpha[hi - 1] - alpha[hi]);
    const double lower = (cn[lo] - cn[lo + 1]) / (alpha[lo] - alpha[lo + 1]);
    const double zero_hi = equal(upper, 0) ? alpha[hi] : alpha[hi] - cn[hi] / upper;
    const double zero_lo = equal(lower, 0) ? alpha[lo] : alpha[lo] - cn[lo] / lower;

    p.alpha0ReverseFlow = alpha[0];
    double max_abs = 0;
    roots(alpha, cn, n, two_pi, [&](double root) {
      if (std::abs(root) >= 45 * d2r && std::abs(root) > max_abs) {
        max_abs = std::abs(root);
        p.alpha0ReverseFlow = root < -half_pi ? root + two_pi : root;
      }
    });
    const double reverse = -two_pi;
    const double rev_hi = p.alpha0ReverseFlow, rev_lo = rev_hi - two_pi;
    p.alphaBreakUpper = (reverse * rev_hi - upper * zero_hi) / (reverse - upper);
    p.CnBreakUpper = upper * (p.alphaBreakUpper - zero_hi);
    p.alphaBreakLower = (reverse * rev_lo - lower * zero_lo) / (reverse - lower);
    p.CnBreakLower = lower * (p.alphaBreakLower - zero_lo);
    const double xlo[] = {rev_lo, p.alphaBreakLower, alpha[lo]};
    const double ylo[] = {0, p.CnBreakLower, cn[lo]};
    const double xhi[] = {alpha[hi], p.alphaBreakUpper, rev_hi};
    const double yhi[] = {cn[hi], p.CnBreakUpper, 0};
    for (int i = 0; i < lo; ++i) attached[i] = extrapolate(alpha[i], xlo, ylo);
    for (int i = lo; i <= hi; ++i) attached[i] = cn[i];
    for (int i = hi + 1; i < n; ++i) attached[i] = extrapolate(alpha[i], xhi, yhi);
  }

  void normal_separation(int lo, int hi) {
    attached_flow(lo, hi);
    // Reuse the slope workspace for the periodic rotation and Cn offsets.
    double *angle = mid, *rotated = raw, *offset = smooth;
    const double base = cn[lo] > -0.05 ? cn[lo] + 0.05 : 0;
    const double scale = 0.1 * r2d;
    int shift = 0;
    for (int i = 0; i < n; ++i) {
      offset[i] = base * (std::tanh(scale * (alpha[i] + half_pi)) -
                          std::tanh(scale * (alpha[i] - half_pi))) / 2;
      const double ratio = equal(attached[i], offset[i]) ? 1 :
                           (cn[i] - offset[i]) / (attached[i] - offset[i]);
      f[i] = (i >= lo && i <= hi) ? 1 : std::min(fraction(std::max(0.25, ratio)), 1.0);
      if (alpha[i] <= p.alphaBreakLower) shift = i + 1;
    }
    // Move the lower break to the seam. Smooth both sides of the reverse-flow
    // peak in traversal order, then undo the rotation.
    int peak = -1, upper_break = -1;
    for (int i = 0; i < n; ++i) {
      const int j = (i + shift) % n;
      angle[i] = alpha[j];
      rotated[i] = f[j];
      if (i > 0 && angle[i] < angle[i - 1]) angle[i] += two_pi;
      if (angle[i] > p.alphaBreakUpper && (peak < 0 || rotated[i] > rotated[peak])) peak = i;
      if (angle[i] >= p.alphaBreakUpper && (upper_break < 0 || angle[i] < angle[upper_break]))
        upper_break = i;
    }
    for (int i = peak - 1; i > upper_break && i > 0; --i) {
      if (equal(rotated[i], 0)) rotated[i - 1] = 0;
      if (rotated[i - 1] > rotated[i]) rotated[i] = 0.5 * (rotated[i + 1] + rotated[i - 1]);
    }
    // MAXLOC returns zero (C index -1) if the upper break is outside
    // the table. Start at the first sample with zero separation to its left.
    // This avoids the original out-of-bounds f_st(0) in the averaging step.
    for (int i = peak + 1; i < n - 1; ++i) {
      if (equal(rotated[i], 0)) rotated[i + 1] = 0;
      if (rotated[i + 1] > rotated[i]) {
        const double left = i > 0 ? rotated[i - 1] : 0.0;
        rotated[i] = 0.5 * (rotated[i + 1] + left);
      }
    }
    for (int i = 0; i < n; ++i) {
      f[i] = rotated[(i + n - shift) % n];
      separated[i] = equal(f[i], 1) ? 0.5 * (cn[i] + offset[i]) :
                     (cn[i] - attached[i] * f[i]) / (1 - f[i]);
    }
  }

  double critical_angle(int edge, bool upper) {
    constexpr double critical = 0.7;
    int guess = 0;
    if (upper) {
      for (int i = 0; i < n; ++i) {
        if (alpha[i] >= p.alphaUpper && f[i] <= critical) {
          guess = i;
          break;
        }
      }
    } else {
      for (int i = 0; i < n; ++i)
        if (alpha[i] <= p.alphaLower && f[i] <= critical) guess = i;
    }
    const int begin = upper ? edge : 0, end = upper ? n : edge + 1;
    for (int i = begin; i < end; ++i) raw[i] = critical - f[i];
    double result = alpha[guess], distance = std::numeric_limits<double>::max();
    roots(alpha + begin, raw + begin, end - begin, 0, [&](double root) {
      const double delta = std::abs(root - alpha[guess]);
      if (delta < distance) {
        result = root;
        distance = delta;
      }
    });
    return result;
  }

  void setup(bool lift_model, bool full_circle) {
    defaults(full_circle);
    const double limit = full_circle ? two_pi : 20 * d2r;
    int min_drag = -1;
    double max_drag = std::numeric_limits<double>::lowest(), max_lift = max_drag;
    for (int i = 0; i < n; ++i) {
      if (std::abs(alpha[i]) > limit) continue;
      if (min_drag < 0 || cd[i] < cd[min_drag]) min_drag = i;
      max_drag = std::max(max_drag, cd[i]);
      max_lift = std::max(max_lift, cl[i]);
    }
    if (min_drag < 0) min_drag = 0;
    const bool cylinder = max_drag == cd[min_drag] || max_lift < 0.01;
    if (derive.Cd0) p.Cd0 = cd[min_drag];
    if (full_circle) p.Cd0 = 0;
    // Separate passes avoid Apple's fused sincos, whose last bit can differ
    // from the scalar functions used by the Fortran reference.
    for (int i = 0; i < n; ++i) cn[i] = cl[i] * std::cos(alpha[i]);
    for (int i = 0; i < n; ++i) cn[i] += (cd[i] - p.Cd0) * std::sin(alpha[i]);
    if (cylinder) cylinder_defaults();
    else fit_slopes(min_drag, limit);

    int lo = 0, hi = 1;
    for (int i = 0; i < n; ++i) {
      if (alpha[i] >= p.alphaLower) {
        lo = std::min(i, n - 2);
        break;
      }
    }
    for (int i = 1; i < n; ++i)
      if (alpha[i] <= p.alphaUpper) hi = i;
    if (lift_model) lift_separation();
    else normal_separation(lo, hi);
    if (!cylinder) {
      if (derive.alpha1) p.alpha1 = critical_angle(hi, true);
      if (derive.alpha2) p.alpha2 = critical_angle(lo, false);
      if (derive.Cn1) p.Cn1 = interpolate(p.alpha1, alpha, cn, n);
      if (derive.Cn2) p.Cn2 = interpolate(p.alpha2, alpha, cn, n);
    }
    const double* curve = lift_model ? cl : cn;
    p.c_alphaLower = interpolate(p.alphaLower, alpha, curve, n);
    p.c_alphaUpper = interpolate(p.alphaUpper, alpha, curve, n);
  }
};
}  // namespace

extern "C" void ofk_afi_setup(int n, const double* alpha, double* coefs, int cl, int cd, int cm,
                             int first_ua, int lift_model, int full_circle, double d2r, double r2d,
                             double half_pi, double two_pi, AfiSetupParameters* parameters,
                             const AfiSetupDefaults* defaults, double* scratch) noexcept {
  // AFI_Init bypasses UA setup for constant polars and validates column numbers.
  const auto column = [=](int col) { return coefs + (col - 1) * n; };
  Polar table{n, alpha, column(cl), column(cd), cm > 0 ? column(cm) : nullptr,
              column(first_ua), column(first_ua + 1), column(first_ua + 2),
              scratch, scratch + n, scratch + 2 * n, scratch + 3 * n,
              d2r, r2d, half_pi, two_pi, *parameters, *defaults};
  table.setup(lift_model != 0, full_circle != 0);
}

// Unit mhk-loads: THE body (architecture.md §2). Pin 12fa3fc AeroDyn.f90:
//   blade buoyancy element (:2773-2847) and node sums (:2850-2853, :2858-2861); tower (:2894-2948, :2953-2956);
//   hub (:2988-3018); nacelle (:3042-3066); added mass and inertia (:3128-3164 blades, :3168-3196 tower).
// The pin's operation order, every expression literally:
//   - left-to-right * and /; unary minus applied to the whole product (exact either way: negation commutes with
//     round-to-nearest); x**2 = x*x, x**3 = (x*x)*x, x**4 = (x*x)*(x*x) (gfortran's power chains);
//   - mixed kinds (audit #7): Position (ReKi) + TranslationDisp (R8Ki) - [0,0,MSL2SWL] in double, rounded to
//     ReKi; every MATMUL of a ReKi vector with the R8Ki DCM in double as gfortran's inline MATMUL expands it
//     (s = +0, then s = s + a(k)*b(k) in k order), rounded to ReKi; alphaBBTemp(3) = O(3,1)*RA(1) + O(3,2)*RA(2)
//     + O(3,3)*RA(3) in double (no +0 start), rounded to ReKi;
//   - zero components (BlFItmp(3), BlFAtmp(3), BlMAtmp(1:2), BlmomentB(3), [.., .., 0.0] offsets) still enter
//     the products and sums (0*Inf = NaN; -0 + 0 = +0);
//   - node sums start from +0: node j = (0 + plus(j-1)) + minus(j), the pin's BlFBtmp/TwrFBtmp order.
// No FMA in any TU of this unit (class B on host; ofk_kernels.cmake).
//
// Included once per mode TU, inside a mode namespace (ODR, architecture.md §3).
#pragma once

#include "mhk_loads_common.hpp"

#include <Kokkos_Core.hpp>

#if !defined(OFK_MHK_NS)
#error "mhk_loads_body.hpp is included only from a mode TU that defines OFK_MHK_NS"
#endif

namespace ofk_mhk {
namespace OFK_MHK_NS {
namespace {

// Position(:,j) + TranslationDisp(:,j) - (/ 0, 0, MSL2SWL /): R8 sum, stored to ReKi (:2774, :2895, :2989, :3043)
template <class R>
KOKKOS_INLINE_FUNCTION void node_pos(const R* pos, const double* disp, int j, R msl, R* out) {
  out[0] = static_cast<R>((static_cast<double>(pos[3 * j + 0]) + disp[3 * j + 0]) - static_cast<double>(R(0)));
  out[1] = static_cast<R>((static_cast<double>(pos[3 * j + 1]) + disp[3 * j + 1]) - static_cast<double>(R(0)));
  out[2] = static_cast<R>((static_cast<double>(pos[3 * j + 2]) + disp[3 * j + 2]) - static_cast<double>(msl));
}

// matmul(v, O) for a ReKi 3-vector v (blade CB offsets, hub, nacelle; plain order, measured): out(i) = sum_k v(k)*O(k,i), double, from +0
template <class R>
KOKKOS_INLINE_FUNCTION void vec_mat(const R* v, const double* O, R* out) {
  for (int i = 0; i < 3; ++i) {
    double s = 0.0;
    s = s + static_cast<double>(v[0]) * O[0 + 3 * i];
    s = s + static_cast<double>(v[1]) * O[1 + 3 * i];
    s = s + static_cast<double>(v[2]) * O[2 + 3 * i];
    out[i] = static_cast<R>(s);
  }
}

// matmul(transpose(O), v) (:3138, :3152-3153, :3178, :3188): gfortran does not inline a transposed matrix times a
// vector; it calls libgfortran's _gfortran_matmul_r8 (nm -u of the oracle: 9 calls, 5 of them these), which is built
// with -ffast-math and dispatches on the CPU: on every x86-64 CPU with FMA (Intel AVX2+FMA or AVX-512F, AMD FMA3/4)
// its loop s = 0; s += a(n)*b(n) is summed in a CPU-specific way. The shim probes the process's libgfortran each call
// (ofk_matmul_t_fma, src/modules/kokkos/src/common/, shared with rotor-outputs) and passes the mode:
// fma = 1: fused chain from +0 (Intel Sapphire Rapids); fma = 2: fma(O(3,i), v(3), O(1,i)*v(1) + O(2,i)*v(2)) with
// both lanes started at +0 (AMD EPYC 7443, tests/rotor-outputs/matmul_diag.f90); fma = 0: plain chain from +0.
// Every vector of this unit has a literal 0 in k = 3 (BlFItmp, BlFAtmp, TwrFItmp, TwrFAtmp) or in k = 1, 2 (BlMAtmp),
// so mode 2 gives the bits of mode 0 here; it is kept so that the code follows the probe. Audit M1 (unit.md).
template <class R>
KOKKOS_INLINE_FUNCTION void tvec_mat(const R* v, const double* O, R* out, int fma) {
  for (int i = 0; i < 3; ++i) {
    double s = 0.0;
    if (fma == 1) {
      s = Kokkos::fma(O[0 + 3 * i], static_cast<double>(v[0]), s);
      s = Kokkos::fma(O[1 + 3 * i], static_cast<double>(v[1]), s);
      s = Kokkos::fma(O[2 + 3 * i], static_cast<double>(v[2]), s);
    } else if (fma == 2) {
      s = (0.0 + O[0 + 3 * i] * static_cast<double>(v[0])) + (0.0 + O[1 + 3 * i] * static_cast<double>(v[1]));
      s = Kokkos::fma(O[2 + 3 * i], static_cast<double>(v[2]), s);
    } else {
      s = s + O[0 + 3 * i] * static_cast<double>(v[0]);
      s = s + O[1 + 3 * i] * static_cast<double>(v[1]);
      s = s + O[2 + 3 * i] * static_cast<double>(v[2]);
    }
    out[i] = static_cast<R>(s);
  }
}

// matmul(O, a): out(i) = sum_k O(i,k)*a(k), double, from +0
template <class R>
KOKKOS_INLINE_FUNCTION void mat_vec(const double* O, const R* a, R* out) {
  for (int i = 0; i < 3; ++i) {
    double s = 0.0;
    s = s + O[i + 0] * static_cast<double>(a[0]);
    s = s + O[i + 3] * static_cast<double>(a[1]);
    s = s + O[i + 6] * static_cast<double>(a[2]);
    out[i] = static_cast<R>(s);
  }
}

template <class R>
struct Elem {
  R fB[3], fP[3], mB[3], mP[3];  // BlforceB, BlforceBplus, BlmomentB, BlmomentBplus (final values, :2850-2853)
  R rootF[3], rootM[3], rootP[3]; // element 1 only: BlforceBroot, BlmomentBroot, Blposroot (:2821-2824)
};

// The axial/radial force and nominal moment of one element (:2790-2798 = :2909-2917), and their split (:2801-2812)
template <class R>
KOKKOS_INLINE_FUNCTION void element_core(const Consts<R>& c, R T, R Rr, R DL, R Ax, R z, R ci, R si, R ch, R sh,
                                         R* fB, R* fP, R* mB, R* mP) {
  const R pi = c.pi, rho = c.rho, g = c.g;
  const R DL2 = DL * DL, DL3 = DL2 * DL, T2 = T * T, T3 = T2 * T, T4 = T2 * T2, R2 = Rr * Rr, R3 = R2 * Rr;
  const R fAx = -(((((R(2) * pi) * T) * rho) * g) * DL *
                  ((z * Rr + (R(0.5) * (z * T + Rr * ci)) * DL) + ((T * ci) * DL2) / R(3)));
  const R fRad = -((((pi * rho) * g) * DL * ((R2 + (T * Rr) * DL) + (T2 * DL2) / R(3))) * si);
  const R S = ((((((DL3 * T4) / R(4) + (DL3 * T2) / R(4)) + (DL2 * T3) * Rr) + (((R(2) * DL2) * T) * Rr) / R(3)) +
                (((R(3) * DL) * T2) * R2) / R(2)) +
               (DL * R2) / R(2)) +
              T * R3;
  const R M0 = -((((pi * rho) * g) * DL * S) * si);
  const R M = M0 - (fRad * Ax) * DL;
  R f[3], m[3];
  f[0] = ch * (fAx * si + fRad * ci);
  f[1] = sh * (fAx * si + fRad * ci);
  f[2] = fAx * ci - fRad * si;
  m[0] = -(M * sh);
  m[1] = M * ch;
  m[2] = R(0);
  const R oneMinus = R(1) - Ax;
  for (int i = 0; i < 3; ++i) {
    fP[i] = f[i] * Ax;
    fB[i] = f[i] * oneMinus;
    mP[i] = m[i] * Ax;
    mB[i] = m[i] * oneMinus;
  }
}

// End-cap force and moment of radius r at depth z (:2815-2820 root with sign -1, :2831-2836 tip / :2935-2940 top
// with sign +1). sgn multiplies nothing: it selects the negation of the whole product, as the pin writes it.
template <class R>
KOKKOS_INLINE_FUNCTION void end_cap(const Consts<R>& c, bool root, R r, R z, R ci, R si, R ch, R sh, R* F, R* M) {
  const R rgp = (c.rho * c.g) * c.pi;
  const R r2 = r * r, r4 = r2 * r2;
  const R f0 = (((rgp * r2) * z) * si) * ch, f1 = (((rgp * r2) * z) * si) * sh, f2 = ((rgp * r2) * z) * ci;
  const R m0 = ((rgp * r4) / R(4) * si) * sh, m1 = ((rgp * r4) / R(4) * si) * ch;
  if (root) {
    F[0] = -f0; F[1] = -f1; F[2] = -f2;
    M[0] = m0; M[1] = -m1; M[2] = R(0);
  } else {
    F[0] = f0; F[1] = f1; F[2] = f2;
    M[0] = -m0; M[1] = m1; M[2] = R(0);
  }
}

// Heading and inclination of the segment a -> b (:2786-2787, :2905-2906)
template <class R>
KOKKOS_INLINE_FUNCTION void angles(const R* a, const R* b, R& ci, R& si, R& ch, R& sh) {
  const R head = Kokkos::atan2(b[1] - a[1], b[0] - a[0]);
  const R dx = b[0] - a[0], dy = b[1] - a[1];
  const R incl = Kokkos::atan2(Kokkos::sqrt(dx * dx + dy * dy), b[2] - a[2]);
  ci = Kokkos::cos(incl);
  si = Kokkos::sin(incl);
  ch = Kokkos::cos(head);
  sh = Kokkos::sin(head);
}

// Blade element j (0-based, nodes j and j+1): :2773-2847
template <class R>
KOKKOS_INLINE_FUNCTION void blade_elem(const Body<R>& b, int j, Elem<R>& e) {
  R tp[3], tq[3], v[3], gA[3], gB[3], pA[3], pB[3];
  node_pos(b.pos, b.disp, j, b.c.msl, tp);
  node_pos(b.pos, b.disp, j + 1, b.c.msl, tq);
  v[0] = b.cenBn[j]; v[1] = b.cenBt[j]; v[2] = R(0);
  vec_mat(v, b.O + 9 * j, gA);
  v[0] = b.cenBn[j + 1]; v[1] = b.cenBt[j + 1]; v[2] = R(0);
  vec_mat(v, b.O + 9 * (j + 1), gB);
  for (int i = 0; i < 3; ++i) {
    pA[i] = tp[i] + gA[i];
    pB[i] = tq[i] + gB[i];
  }
  R ci, si, ch, sh;
  angles(pA, pB, ci, si, ch, sh);
  element_core(b.c, b.taper[j], b.rad[j], b.dl[j], b.ax[j], pA[2], ci, si, ch, sh, e.fB, e.fP, e.mB, e.mP);
  R F[3], M[3];
  end_cap(b.c, true, b.rad[j], pA[2], ci, si, ch, sh, F, M);
  if (j == 0) {
    for (int i = 0; i < 3; ++i) {
      e.rootF[i] = F[i];
      e.rootM[i] = M[i];
      e.rootP[i] = pA[i];
    }
  } else {
    for (int i = 0; i < 3; ++i) {
      e.fB[i] = e.fB[i] + F[i];
      e.mB[i] = e.mB[i] + M[i];
    }
  }
  end_cap(b.c, false, b.rad[j + 1], pB[2], ci, si, ch, sh, F, M);
  for (int i = 0; i < 3; ++i) {
    e.fP[i] = e.fP[i] + F[i];
    e.mP[i] = e.mP[i] + M[i];
  }
  e.mB[0] = (e.mB[0] + gA[1] * e.fB[2]) - gA[2] * e.fB[1];
  e.mB[1] = (e.mB[1] + gA[2] * e.fB[0]) - gA[0] * e.fB[2];
  e.mB[2] = (e.mB[2] + gA[0] * e.fB[1]) - gA[1] * e.fB[0];
  e.mP[0] = (e.mP[0] + gB[1] * e.fP[2]) - gB[2] * e.fP[1];
  e.mP[1] = (e.mP[1] + gB[2] * e.fP[0]) - gB[0] * e.fP[2];
  e.mP[2] = (e.mP[2] + gB[0] * e.fP[1]) - gB[1] * e.fP[0];
}

// Tower element j (0-based): :2894-2942. top (9) written for the last element.
template <class R>
KOKKOS_INLINE_FUNCTION void tower_elem(const Body<R>& b, int j, R* fB, R* fP, R* mB, R* mP, R* top) {
  R tp[3], tq[3];
  node_pos(b.pos, b.disp, j, b.c.msl, tp);
  node_pos(b.pos, b.disp, j + 1, b.c.msl, tq);
  if (j == 0 && b.mhk == 1 && tp[2] < -b.c.wd) tp[2] = -b.c.wd;  // clamp of the fixed-bottom base (:2900-2902)
  R ci, si, ch, sh;
  angles(tp, tq, ci, si, ch, sh);
  element_core(b.c, b.taper[j], b.rad[j], b.dl[j], b.ax[j], tp[2], ci, si, ch, sh, fB, fP, mB, mP);
  if (j == b.n - 2 && top) {
    end_cap(b.c, false, b.rad[j + 1], tq[2], ci, si, ch, sh, top, top + 3);
    for (int i = 0; i < 3; ++i) top[6 + i] = tq[i];
  }
}

// one blade node for the parallel path: (0 + plus(j-1)) + minus(j), as the serial sums
template <class R>
KOKKOS_INLINE_FUNCTION void blade_node(const Body<R>& b, int j, R* ptF, R* ptM, R* root) {
  R f[3] = {R(0), R(0), R(0)}, m[3] = {R(0), R(0), R(0)};
  Elem<R> e;
  if (j >= 1) {
    blade_elem(b, j - 1, e);
    for (int i = 0; i < 3; ++i) {
      f[i] = f[i] + e.fP[i];
      m[i] = m[i] + e.mP[i];
    }
  }
  if (j <= b.n - 2) {
    blade_elem(b, j, e);
    for (int i = 0; i < 3; ++i) {
      f[i] = f[i] + e.fB[i];
      m[i] = m[i] + e.mB[i];
    }
    if (j == 0)
      for (int i = 0; i < 3; ++i) {
        root[i] = e.rootF[i];
        root[3 + i] = e.rootM[i];
        root[6 + i] = e.rootP[i];
      }
  }
  for (int i = 0; i < 3; ++i) {
    ptF[3 * j + i] = f[i];
    ptM[3 * j + i] = m[i];
  }
}

template <class R>
KOKKOS_INLINE_FUNCTION void tower_node(const Body<R>& b, int j, R* ptF, R* ptM, R* top) {
  R f[3] = {R(0), R(0), R(0)}, m[3] = {R(0), R(0), R(0)};
  R fB[3], fP[3], mB[3], mP[3];
  if (j >= 1) {
    tower_elem(b, j - 1, fB, fP, mB, mP, j == b.n - 1 ? top : static_cast<R*>(nullptr));
    for (int i = 0; i < 3; ++i) {
      f[i] = f[i] + fP[i];
      m[i] = m[i] + mP[i];
    }
  }
  if (j <= b.n - 2) {
    tower_elem(b, j, fB, fP, mB, mP, static_cast<R*>(nullptr));
    for (int i = 0; i < 3; ++i) {
      f[i] = f[i] + fB[i];
      m[i] = m[i] + mB[i];
    }
  }
  for (int i = 0; i < 3; ++i) {
    ptF[3 * j + i] = f[i];
    ptM[3 * j + i] = m[i];
  }
}

// added mass and inertia, one blade node (:3131-3153, then :3161-3162)
template <class R>
KOKKOS_INLINE_FUNCTION void am_blade_node(const AmBody<R>& a, int j, R* FI, R* FA, R* MA, R* yF, R* yM) {
  const double* O = a.O + 9 * j;
  R t[3], loc[3], gI[3], gA[3], gM[3];
  mat_vec(O, a.aF + 3 * j, t);                               // aFBTemp
  loc[0] = a.cIN[j] * t[0]; loc[1] = a.cIT[j] * t[1]; loc[2] = R(0);  // BlFItmp (component 3 stays 0)
  tvec_mat(loc, O, gI, a.tfma);                                       // matmul(transpose(O), BlFItmp)
  mat_vec(O, a.aB + 3 * j, t);                               // aBBTemp
  const R al3 = static_cast<R>((O[2 + 0] * static_cast<double>(a.alpha[3 * j + 0]) +
                                O[2 + 3] * static_cast<double>(a.alpha[3 * j + 1])) +
                               O[2 + 6] * static_cast<double>(a.alpha[3 * j + 2]));  // alphaBBTemp(3) (:3142)
  loc[0] = a.cAN[j] * t[0]; loc[1] = a.cAT[j] * t[1]; loc[2] = R(0);  // BlFAtmp
  tvec_mat(loc, O, gA, a.tfma);
  loc[0] = R(0); loc[1] = R(0); loc[2] = a.cAM[j] * al3;     // BlMAtmp
  tvec_mat(loc, O, gM, a.tfma);
  for (int i = 0; i < 3; ++i) {
    FI[3 * j + i] = gI[i];
    FA[3 * j + i] = gA[i];
    MA[3 * j + i] = gM[i];
    yF[3 * j + i] = (yF[3 * j + i] + gI[i]) + gA[i];
    yM[3 * j + i] = yM[3 * j + i] + gM[i];
  }
}

// added mass and inertia, one tower node (:3171-3188, then :3195)
template <class R>
KOKKOS_INLINE_FUNCTION void am_tower_node(const AmBody<R>& a, int j, R* FI, R* FA, R* yF) {
  const double* O = a.O + 9 * j;
  R t[3], loc[3], gI[3], gA[3];
  mat_vec(O, a.aF + 3 * j, t);
  loc[0] = a.cIT[j] * t[0]; loc[1] = a.cIT[j] * t[1]; loc[2] = R(0);
  tvec_mat(loc, O, gI, a.tfma);
  mat_vec(O, a.aB + 3 * j, t);
  loc[0] = a.cAT[j] * t[0]; loc[1] = a.cAT[j] * t[1]; loc[2] = R(0);
  tvec_mat(loc, O, gA, a.tfma);
  for (int i = 0; i < 3; ++i) {
    FI[3 * j + i] = gI[i];
    FA[3 * j + i] = gA[i];
    yF[3 * j + i] = (yF[3 * j + i] + gI[i]) + gA[i];
  }
}

using Dev = Kokkos::DefaultExecutionSpace;

template <class R>
void blade_host_t(const Body<R>& b, R* ptF, R* ptM, R* root) {
  const int n = b.n;
  for (int i = 0; i < 3 * n; ++i) {
    ptF[i] = R(0);
    ptM[i] = R(0);
  }
  Elem<R> e;
  for (int j = 0; j < n - 1; ++j) {
    blade_elem(b, j, e);
    if (j == 0)
      for (int i = 0; i < 3; ++i) {
        root[i] = e.rootF[i];
        root[3 + i] = e.rootM[i];
        root[6 + i] = e.rootP[i];
      }
    for (int i = 0; i < 3; ++i) {
      ptF[3 * j + i] = ptF[3 * j + i] + e.fB[i];
      ptF[3 * (j + 1) + i] = ptF[3 * (j + 1) + i] + e.fP[i];
      ptM[3 * j + i] = ptM[3 * j + i] + e.mB[i];
      ptM[3 * (j + 1) + i] = ptM[3 * (j + 1) + i] + e.mP[i];
    }
  }
}

template <class R>
void tower_host_t(const Body<R>& b, R* ptF, R* ptM, R* top) {
  const int n = b.n;
  for (int i = 0; i < 3 * n; ++i) {
    ptF[i] = R(0);
    ptM[i] = R(0);
  }
  R fB[3], fP[3], mB[3], mP[3];
  for (int j = 0; j < n - 1; ++j) {
    tower_elem(b, j, fB, fP, mB, mP, top);
    for (int i = 0; i < 3; ++i) {
      ptF[3 * j + i] = ptF[3 * j + i] + fB[i];
      ptF[3 * (j + 1) + i] = ptF[3 * (j + 1) + i] + fP[i];
      ptM[3 * j + i] = ptM[3 * j + i] + mB[i];
      ptM[3 * (j + 1) + i] = ptM[3 * (j + 1) + i] + mP[i];
    }
  }
}

// Hub (:2988-3018): HubFBtmp, HubMBtmp
template <class R>
void hub_t(int nBl, R vol, R cenBx, const R* pos, const double* disp, const double* O, const R* root,
           const Consts<R>& c, R* fm) {
  R hp[3], v[3], cb[3], F[3], M[3];
  node_pos(pos, disp, 0, c.msl, hp);
  v[0] = cenBx; v[1] = R(0); v[2] = R(0);
  vec_mat(v, O, cb);
  F[0] = R(0); F[1] = R(0); F[2] = (c.rho * c.g) * vol;
  M[0] = cb[1] * F[2]; M[1] = -(cb[0] * F[2]); M[2] = R(0);
  for (int k = 0; k < nBl; ++k) {
    const R* rF = root + 9 * k;
    const R* rM = rF + 3;
    const R* rP = rF + 6;
    R mv[3], mm[3];
    for (int i = 0; i < 3; ++i) mv[i] = rP[i] - hp[i];
    mm[0] = mv[1] * rF[2] - mv[2] * rF[1];
    mm[1] = mv[2] * rF[0] - mv[0] * rF[2];
    mm[2] = mv[0] * rF[1] - mv[1] * rF[0];
    for (int i = 0; i < 3; ++i) {
      F[i] = F[i] + rF[i];
      M[i] = (M[i] + rM[i]) + mm[i];
    }
  }
  for (int i = 0; i < 3; ++i) {
    fm[i] = F[i];
    fm[3 + i] = M[i];
  }
}

// Nacelle (:3042-3066): NacFBtmp, NacMBtmp
template <class R>
void nacelle_t(R vol, const R* cenB, const R* pos, const double* disp, const double* O, const R* top,
               const Consts<R>& c, R* fm) {
  R np[3], cb[3], F[3], M[3], mv[3], mm[3];
  node_pos(pos, disp, 0, c.msl, np);
  vec_mat(cenB, O, cb);
  F[0] = R(0); F[1] = R(0); F[2] = (c.rho * c.g) * vol;
  M[0] = cb[1] * F[2]; M[1] = -(cb[0] * F[2]); M[2] = R(0);
  const R* tF = top;
  const R* tM = top + 3;
  const R* tP = top + 6;
  for (int i = 0; i < 3; ++i) mv[i] = tP[i] - np[i];
  mm[0] = mv[1] * tF[2] - mv[2] * tF[1];
  mm[1] = mv[2] * tF[0] - mv[0] * tF[2];
  mm[2] = mv[0] * tF[1] - mv[1] * tF[0];
  for (int i = 0; i < 3; ++i) {
    fm[i] = F[i] + tF[i];
    fm[3 + i] = (M[i] + tM[i]) + mm[i];
  }
}

}  // namespace

#define OFK_MHK_DEFINE_R(R)                                                                                    \
  void blade_host(const Body<R>& b, R* ptF, R* ptM, R* root) { blade_host_t(b, ptF, ptM, root); }               \
  void blade_device(const Body<R>& b, R* ptF, R* ptM, R* root) {                                               \
    Kokkos::parallel_for("ofk_mhk_blade", Kokkos::RangePolicy<Dev>(0, b.n),                                    \
                         KOKKOS_LAMBDA(int j) { blade_node(b, j, ptF, ptM, root); });                          \
    Kokkos::fence();                                                                                           \
  }                                                                                                            \
  void tower_host(const Body<R>& b, R* ptF, R* ptM, R* top) { tower_host_t(b, ptF, ptM, top); }                 \
  void tower_device(const Body<R>& b, R* ptF, R* ptM, R* top) {                                                \
    Kokkos::parallel_for("ofk_mhk_tower", Kokkos::RangePolicy<Dev>(0, b.n),                                    \
                         KOKKOS_LAMBDA(int j) { tower_node(b, j, ptF, ptM, top); });                           \
    Kokkos::fence();                                                                                           \
  }                                                                                                            \
  void hub(int nBl, R vol, R cenBx, const R* pos, const double* disp, const double* O, const R* root,          \
           const Consts<R>& c, R* fm) {                                                                        \
    hub_t(nBl, vol, cenBx, pos, disp, O, root, c, fm);                                                         \
  }                                                                                                            \
  void nacelle(R vol, const R* cenB, const R* pos, const double* disp, const double* O, const R* top,          \
               const Consts<R>& c, R* fm) {                                                                    \
    nacelle_t(vol, cenB, pos, disp, O, top, c, fm);                                                            \
  }                                                                                                            \
  void am_blade_host(const AmBody<R>& a, R* FI, R* FA, R* MA, R* yF, R* yM) {                                  \
    for (int j = 0; j < a.n; ++j) am_blade_node(a, j, FI, FA, MA, yF, yM);                                     \
  }                                                                                                            \
  void am_blade_device(const AmBody<R>& a, R* FI, R* FA, R* MA, R* yF, R* yM) {                                \
    Kokkos::parallel_for("ofk_mhk_am_blade", Kokkos::RangePolicy<Dev>(0, a.n),                                 \
                         KOKKOS_LAMBDA(int j) { am_blade_node(a, j, FI, FA, MA, yF, yM); });                   \
    Kokkos::fence();                                                                                           \
  }                                                                                                            \
  void am_tower_host(const AmBody<R>& a, R* FI, R* FA, R* yF) {                                                \
    for (int j = 0; j < a.n; ++j) am_tower_node(a, j, FI, FA, yF);                                             \
  }                                                                                                            \
  void am_tower_device(const AmBody<R>& a, R* FI, R* FA, R* yF) {                                              \
    Kokkos::parallel_for("ofk_mhk_am_tower", Kokkos::RangePolicy<Dev>(0, a.n),                                 \
                         KOKKOS_LAMBDA(int j) { am_tower_node(a, j, FI, FA, yF); });                           \
    Kokkos::fence();                                                                                           \
  }

OFK_MHK_DEFINE_R(double)
OFK_MHK_DEFINE_R(float)
#undef OFK_MHK_DEFINE_R

}  // namespace OFK_MHK_NS
}  // namespace ofk_mhk

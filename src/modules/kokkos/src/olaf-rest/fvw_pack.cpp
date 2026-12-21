// Unit olaf-rest, sub-unit S3 fvw-wake-pack (notes/olaf-rest-placement.md; card tests/olaf-rest/unit.md). The wake-sized
// packers that run every wake step (x4 with RK4) and at every lifting-line induction: Kokkos host space
// (DefaultHostExecutionSpace) on unmanaged pointers into the Fortran arrays, reached through the generated type views
// (types/FVW_Views.hpp, decision #17). Every iHead counter of the pin becomes a closed-form offset, so each launch
// writes disjoint elements: the result does not depend on the order of the iterations (class B, both modes).
// Arithmetic of its own (LatticeToSegments, SegmentsToPart) is written in the pin's order; ofk_kernels compiles this
// TU with -ffp-contract=off (no FMA), so strict and fast give the same bits.
// Every file:line is on the pin 12fa3fc, modules/aerodyn/src/.
#include "fvw_pack.hpp"

#include <Kokkos_Core.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <vector>

#include "common/ofk_runtime.hpp"
#include "types/FVW_Views.hpp"

namespace {
namespace V = ofk::types::FVW;
using ReKi = ofk::types::ReKi;
using Exec = Kokkos::DefaultHostExecutionSpace;
constexpr int FWnSpan = 1;  // FVW_Subs.f90:59

// A rank-3 Fortran array: data, extents, lower bounds; operator() takes the array's own (absolute) indices.
struct A3 {
  ReKi* d = nullptr;
  long long n0 = 0, n1 = 0, n2 = 0;
  int l0 = 1, l1 = 1, l2 = 1;
  bool alloc = false;
  ReKi& operator()(int i, int j, int k) const { return d[(i - l0) + n0 * ((j - l1) + n1 * (long long)(k - l2))]; }
  int ub(int dim) const { return dim == 0 ? l0 + (int)n0 - 1 : dim == 1 ? l1 + (int)n1 - 1 : l2 + (int)n2 - 1; }
  long long size() const { return n0 * n1 * n2; }
};
struct A2 {
  ReKi* d = nullptr;
  long long n0 = 0, n1 = 0;
  int l0 = 1, l1 = 1;
  bool alloc = false;
  ReKi& operator()(int i, int j) const { return d[(i - l0) + n0 * (long long)(j - l1)]; }
  int ub(int dim) const { return dim == 0 ? l0 + (int)n0 - 1 : l1 + (int)n1 - 1; }
};
A3 a3(const ofk::types::Arr<ReKi, 3>& a) {
  A3 r;
  r.d = a.data();
  r.n0 = a.extent(0); r.n1 = a.extent(1); r.n2 = a.extent(2);
  r.l0 = a.lbound(0); r.l1 = a.lbound(1); r.l2 = a.lbound(2);
  r.alloc = a.allocated();
  return r;
}
A2 a2(const ofk::types::Arr<ReKi, 2>& a) {
  A2 r;
  r.d = a.data();
  r.n0 = a.extent(0); r.n1 = a.extent(1);
  r.l0 = a.lbound(0); r.l1 = a.lbound(1);
  r.alloc = a.allocated();
  return r;
}
void need(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
}

template <class F>
void range(const char* name, long long n, const F& f) {
  if (n <= 0) return;
  Kokkos::parallel_for(name, Kokkos::RangePolicy<Exec, Kokkos::IndexType<long long>>(0, n), f);
}
// [i0,i1]x[j0,j1] inclusive, i fastest
template <class F>
void box2(const char* name, int i0, int i1, int j0, int j1, const F& f) {
  if (i1 < i0 || j1 < j0) return;
  using Pol = Kokkos::MDRangePolicy<Exec, Kokkos::Rank<2, Kokkos::Iterate::Left, Kokkos::Iterate::Left>,
                                    Kokkos::IndexType<int>>;
  Kokkos::parallel_for(name, Pol({i0, j0}, {i1 + 1, j1 + 1}), [=](const int i, const int j) { f(i, j); });
}
void fill(const char* name, ReKi* d, long long n, ReKi v) {
  range(name, n, [=](long long i) { d[i] = v; });
}

template <class F>
int guarded(const char* what, F&& f) {
  try {
    ofk::ensure_initialized();
    f();
    Exec().fence();
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "ofk_fvwp_%s: %s (running the Fortran body)\n", what, e.what());
  } catch (...) {
    std::fprintf(stderr, "ofk_fvwp_%s: unknown exception (running the Fortran body)\n", what);
  }
  return 1;
}

struct Par {
  int nWings = 0, nNWMax = 0, nNWFree = 0;
  bool FWShed = false;
  std::vector<int> nSpan;  // p%W(iW)%nSpan, index iW-1
};
Par par(void* ph) {
  V::FVW_ParameterType p(ph);
  Par r;
  r.nWings = p.nWings();
  r.nNWMax = p.nNWMax();
  r.nNWFree = p.nNWFree();
  r.FWShed = p.FWShedVorticity();
  auto W = p.W();
  need(W.allocated() && W.extent(0) >= r.nWings, "size(p%W) < p%nWings");
  for (int iW = 1; iW <= r.nWings; ++iW) r.nSpan.push_back(W(W.lbound(0) + iW - 1).nSpan());
  return r;
}
struct WingX {
  A3 rNW, rFW, eNW, eFW;
  A2 gNW, gFW;
};
std::vector<WingX> states(void* xh, int nWings) {
  V::FVW_ContinuousStateType x(xh);
  auto W = x.W();
  need(W.allocated() && W.extent(0) >= nWings, "size(x%W) < p%nWings");
  std::vector<WingX> s;
  for (int iW = 1; iW <= nWings; ++iW) {
    V::Wng_ContinuousStateType w = W(W.lbound(0) + iW - 1);
    s.push_back({a3(w.r_NW()), a3(w.r_FW()), a3(w.Eps_NW()), a3(w.Eps_FW()), a2(w.Gamma_NW()), a2(w.Gamma_FW())});
  }
  return s;
}

// The section L(1:3, :, 1:nDep) of a lattice array must exist.
void need_sec(const A3& L, int nDep, const char* what) {
  need(L.alloc && L.l0 <= 1 && L.ub(0) >= 3 && L.l2 <= 1 && L.ub(2) >= nDep, what);
}

// LatticeToPoints (FVW_VortexTools.f90:246-268) of the section L(1:3, :, 1:nDep), depth from dStart (section
// index): Points(1:3, head + (iSpan-1) + nSpan*(iDepth-dStart)) = L(1:3, iSpan, iDepth), head 0-based column.
long long lat2pts(const char* name, const A3& L, int nDep, int dStart, ReKi* P, long long ldP, long long head) {
  const long long nS = L.n1, nd = nDep - dStart + 1;
  if (nd <= 0 || nS <= 0) return head;
  const int l1 = L.l1;
  box2(name, 1, (int)nS, dStart, nDep, [=](int s, int d) {
    ReKi* q = P + ldP * (head + (s - 1) + nS * (long long)(d - dStart));
    q[0] = L(1, l1 + s - 1, d);
    q[1] = L(2, l1 + s - 1, d);
    q[2] = L(3, l1 + s - 1, d);
  });
  return head + nS * nd;
}

// CountSegments (FVW_Subs.f90:860-897)
void count_segments(const Par& p, int nNW, int nFW, int iDepthStart, int& nSeg, int& nSegP, int& nSegNW) {
  const bool LastNWShed = p.FWShed || (!p.FWShed && nNW < p.nNWMax);
  nSegP = 0; nSeg = 0; nSegNW = 0;
  if (nNW - iDepthStart >= 0) {
    for (int iW = 0; iW < p.nWings; ++iW) {
      const int s1 = p.nSpan[iW] + 1;
      nSegP += s1 * (nNW - iDepthStart + 2);
      nSegNW += 2 * s1 * (nNW - iDepthStart + 2) - s1 - (nNW - iDepthStart + 1 + 1);
      if (!LastNWShed) nSegNW -= p.nSpan[iW];
    }
  }
  nSeg = nSegNW;
  if (nFW > 0) {
    for (int iW = 0; iW < p.nWings; ++iW) {
      nSegP += (FWnSpan + 1) * (nFW + 1);
      if (p.FWShed) nSeg += 2 * (FWnSpan + 1) * (nFW + 1) - (FWnSpan + 1) - (nFW + 1);
      else nSeg += (FWnSpan + 1) * nFW;
    }
  }
}

// Segments one call of LatticeToSegments creates: nSpan points across, nDepth points along (section sizes).
// Per panel row iDepth < nDepth-1: (nSpan-1)*(bShed+1) + 1 (segment 2-3 of the last span panel); the last row
// also has segment 4-3 per panel when bShed and bShedLast.
long long lat2seg_count(long long nSpan, long long nDepth, int dStart, bool bShed, bool bShedLast) {
  if (nSpan < 2 || nDepth - 1 < dStart) return 0;
  const long long a0 = (bShed ? 2 : 1), aL = a0 + ((bShed && bShedLast) ? 1 : 0);
  return (nDepth - 1 - dStart) * ((nSpan - 1) * a0 + 1) + (nSpan - 1) * aL + 1;
}

struct SegOut {
  int* C;
  long long ldC;
  ReKi* P;
  long long ldP;
  ReKi* G;
  ReKi* E;
};

// LatticeToSegments (FVW_VortexTools.f90:283-394) of the sections Lp(1:3,:,1:nDep), Lg(:,1:nDep-1),
// Le(1:3,:,1:nDep-1). headP, headC: 0-based columns, advanced as the pin's iHeadP, iHeadC.
void lat2seg(const A3& Lp, const A2& Lg, const A3& Le, int nDep, int dStart, const SegOut& o, long long& headP,
             long long& headC, bool bShed, bool bShedLast, bool bHackEps) {
  const long long nSpan = Lp.n1, nDepth = nDep;
  const long long headP0 = headP + 1;  // 1-based point index of the first point (iHeadP0)
  headP = lat2pts("ofk_fvwp_seg_points", Lp, nDep, dStart, o.P, o.ldP, headP);
  const long long nC = lat2seg_count(nSpan, nDepth, dStart, bShed, bShedLast);
  if (nC == 0) return;
  const long long a0 = (bShed ? 2 : 1);
  const long long rowLen = (nSpan - 1) * a0 + 1;
  const long long c0 = headC;
  const int gl0 = Lg.l0, el1 = Le.l1;
  const int nS = (int)nSpan, nD = (int)nDepth;
  box2("ofk_fvwp_seg_connct", 1, nS - 1, dStart, nD - 1, [=](int iSpan, int iDepth) {
    const bool last = (iDepth == nD - 1);
    const long long a = a0 + ((last && bShed && bShedLast) ? 1 : 0);
    long long h = c0 + (long long)(iDepth - dStart) * rowLen + (long long)(iSpan - 1) * a;  // 0-based column
    const int is = gl0 + iSpan - 1, es = el1 + iSpan - 1;  // absolute span index of Lg, Le
    const int iseg1 = (int)(headP0 + (iSpan - 1) + (long long)(iDepth - 1 - dStart + 1) * nSpan);
    const int iseg2 = (int)(headP0 + (iSpan) + (long long)(iDepth - 1 - dStart + 1) * nSpan);
    const int iseg3 = (int)(headP0 + (iSpan) + (long long)(iDepth - dStart + 1) * nSpan);
    const int iseg4 = (int)(headP0 + (iSpan - 1) + (long long)(iDepth - dStart + 1) * nSpan);
    ReKi Gamma12, Eps12, Gamma41, Eps41;
    if (iDepth == dStart) {
      Gamma12 = Lg(is, iDepth);
      Eps12 = Le(1, es, iDepth);
    } else {
      Gamma12 = Lg(is, iDepth) - Lg(is, iDepth - 1);
      Eps12 = (Le(1, es, iDepth) + Le(1, es, iDepth - 1)) / ReKi(2);
    }
    if (iSpan == 1) {
      Gamma41 = Lg(is, iDepth);
      Eps41 = bHackEps ? Le(2, es, iDepth) : Le(3, es, iDepth);
    } else {
      Gamma41 = Lg(is, iDepth) - Lg(is - 1, iDepth);
      Eps41 = (Le(3, es, iDepth) + Le(3, es - 1, iDepth)) / ReKi(2);
    }
    auto put = [&](int pa, int pb, ReKi g, ReKi e) {
      int* c = o.C + o.ldC * h;
      c[0] = pa; c[1] = pb; c[2] = iDepth; c[3] = iSpan;
      o.G[h] = g;
      o.E[h] = e;
      ++h;
    };
    if (bShed) put(iseg1, iseg2, Gamma12, Eps12);                     // segment 1-2
    put(iseg1, iseg4, -Gamma41, Eps41);                               // segment 1-4
    if (last && bShed && bShedLast) put(iseg4, iseg3, -Lg(is, iDepth), Le(1, es, iDepth));  // segment 4-3
    if (iSpan == nS - 1) put(iseg2, iseg3, Lg(is, iDepth), Le(3, es, iDepth));             // segment 2-3
  });
  headC += nC;
}

}  // namespace

extern "C" {

int ofk_fvwp_enabled() {
  const char* v = std::getenv("OFK_FVWP");
  return (v && std::strcmp(v, "fortran") == 0) ? 0 : 1;
}

int ofk_fvwp_pack_cps(void* ph, void* xh, void* mh, int nNWEff, int nFWEff, const ReKi* sentinel, int* nCPs) {
  return guarded("pack_cps", [&] {
    const Par p = par(ph);
    const auto x = states(xh, p.nWings);
    V::FVW_MiscVarType m(mh);
    auto CPs = m.CPs();
    need(CPs.allocated() && CPs.extent(0) >= 3, "m%CPs not allocated or first extent < 3");
    // CountCPs (FVW_Subs.f90:900-910)
    long long n = 0, packed = 0;
    for (int iW = 0; iW < p.nWings; ++iW) {
      n += (long long)(p.nSpan[iW] + 1) * (nNWEff + 1);
      if (nFWEff > 0) n += (long long)(FWnSpan + 1) * (nFWEff + 1);
      need_sec(x[iW].rNW, nNWEff + 1, "x%W%r_NW smaller than (1:3,:,1:nNWEff+1)");
      packed += x[iW].rNW.n1 * (nNWEff + 1);
      if (nFWEff > 0) {
        need_sec(x[iW].rFW, nFWEff + 1, "x%W%r_FW smaller than (1:3,:,1:nFWEff+1)");
        packed += x[iW].rFW.n1 * (nFWEff + 1);
      }
    }
    need(packed <= CPs.extent(1), "m%CPs too small for the convecting points");
    ReKi* P = CPs.data();
    const long long ld = CPs.extent(0);
    fill("ofk_fvwp_cps_fill", P, (long long)CPs.size(), *sentinel);  // m%CPs = -999.9 (:1419)
    long long head = 0;
    for (int iW = 0; iW < p.nWings; ++iW) head = lat2pts("ofk_fvwp_cps_nw", x[iW].rNW, nNWEff + 1, 1, P, ld, head);
    if (nFWEff > 0)
      for (int iW = 0; iW < p.nWings; ++iW) head = lat2pts("ofk_fvwp_cps_fw", x[iW].rFW, nFWEff + 1, 1, P, ld, head);
    *nCPs = (int)n;
  });
}

int ofk_fvwp_unpack_uind(void* ph, void* mh, int nNWEff, int nFWEff, const ReKi* s9999, const ReKi* s2222) {
  return guarded("unpack_uind", [&] {
    const Par p = par(ph);
    V::FVW_MiscVarType m(mh);
    auto U = m.Uind();
    auto W = m.W();
    need(W.allocated() && W.extent(0) >= p.nWings, "size(m%W) < p%nWings");
    need(U.allocated(), "m%Uind not allocated");
    std::vector<A3> vNW, vFW;
    long long used = 0;
    for (int iW = 1; iW <= p.nWings; ++iW) {
      V::Wng_MiscVarType w = W(W.lbound(0) + iW - 1);
      A3 a = a3(w.Vind_NW()), b = a3(w.Vind_FW());
      need(a.alloc && b.alloc, "m%W%Vind_NW/Vind_FW not allocated");
      need(a.n0 == U.extent(0), "size(Vind_NW,1) /= size(m%Uind,1)");
      need(a.l2 <= 1 && a.ub(2) >= nNWEff + 1, "m%W%Vind_NW smaller than (:,:,1:nNWEff+1)");
      used += a.n1 * (nNWEff + 1);
      if (nFWEff > 0) {
        need(U.extent(0) == 3 && b.l0 <= 1 && b.ub(0) >= 3 && b.l1 <= 1 && b.ub(1) >= FWnSpan + 1 && b.l2 <= 1 &&
                 b.ub(2) >= nFWEff + 1,
             "m%W%Vind_FW smaller than (1:3,1:FWnSpan+1,1:nFWEff+1)");
        used += (long long)(FWnSpan + 1) * (nFWEff + 1);
      }
      vNW.push_back(a);
      vFW.push_back(b);
    }
    need(used <= U.extent(1), "m%Uind too small for the convecting points");
    // Sentinels (:1449-1453), wing by wing; every fill before the copies, as on the pin.
    for (int iW = 0; iW < p.nWings; ++iW) {
      const A3 a = vNW[iW];
      fill("ofk_fvwp_vind_nw_fill", a.d, a.size(), *s9999);
      fill("ofk_fvwp_vind_fw_fill", vFW[iW].d, vFW[iW].size(), *s9999);
      const int k0 = std::max(p.nNWFree + 1, a.l2), k1 = a.ub(2);
      if (k1 >= k0) {
        const long long off = a.n0 * a.n1 * (long long)(k0 - a.l2);
        fill("ofk_fvwp_vind_nw_tail", a.d + off, a.n0 * a.n1 * (long long)(k1 - k0 + 1), *s2222);
      }
    }
    // VecToLattice (FVW_VortexTools.f90:220-232): Lattice(:, iSpan, iDepth) = Uind(:, head)
    const ReKi* Ud = U.data();
    const long long ldU = U.extent(0);
    long long head = 0;
    for (int iW = 0; iW < p.nWings; ++iW) {
      const A3 a = vNW[iW];
      const long long nS = a.n1, n0 = a.n0, h0 = head;
      box2("ofk_fvwp_uind_nw", 1, (int)nS, 1, nNWEff + 1, [=](int s, int d) {
        const ReKi* q = Ud + ldU * (h0 + (s - 1) + nS * (long long)(d - 1));
        for (long long c = 0; c < n0; ++c) a((int)(a.l0 + c), a.l1 + s - 1, d) = q[c];
      });
      head += nS * (nNWEff + 1);
    }
    if (nFWEff > 0) {
      for (int iW = 0; iW < p.nWings; ++iW) {
        const A3 b = vFW[iW];
        const long long nS = FWnSpan + 1, h0 = head;
        box2("ofk_fvwp_uind_fw", 1, (int)nS, 1, nFWEff + 1, [=](int s, int d) {
          const ReKi* q = Ud + ldU * (h0 + (s - 1) + nS * (long long)(d - 1));
          b(1, s, d) = q[0];
          b(2, s, d) = q[1];
          b(3, s, d) = q[2];
        });
        head += nS * (nFWEff + 1);
      }
    }
  });
}

int ofk_fvwp_pack_segments(void* ph, void* xh, int iDepthStart, int bMirror, int nNW, int nFW, int* SegConnct,
                           int ldC, int nColC, ReKi* SegPoints, int ldP, int nColP, ReKi* SegGamma, int nGam,
                           ReKi* SegEpsilon, int nEps, int* nSegOut, int* nSegPOut) {
  return guarded("pack_segments", [&] {
    const Par p = par(ph);
    const bool LastNWShed = p.FWShed || (!p.FWShed && nNW < p.nNWMax);
    int nC, nP, nCNW;
    count_segments(p, nNW, nFW, iDepthStart, nC, nP, nCNW);
    if (nP <= 0) {
      *nSegOut = 0;
      *nSegPOut = 0;
      return;
    }
    const auto x = states(xh, p.nWings);
    // Sizes the pin writes, checked before any write
    long long sP = 0, sC = 0;
    if (nCNW > 0)
      for (int iW = 0; iW < p.nWings; ++iW) {
        const WingX& w = x[iW];
        need_sec(w.rNW, nNW + 1, "x%W%r_NW smaller than (1:3,:,1:nNW+1)");
        need_sec(w.eNW, nNW, "x%W%Eps_NW smaller than (1:3,:,1:nNW)");
        need(w.gNW.alloc && w.gNW.l1 <= 1 && w.gNW.ub(1) >= nNW && w.gNW.n0 >= w.rNW.n1 - 1 && w.eNW.n1 >= w.rNW.n1 - 1,
             "x%W%Gamma_NW smaller than the lattice");
        sP += w.rNW.n1 * std::max(0, nNW + 1 - iDepthStart + 1);
        sC += lat2seg_count(w.rNW.n1, nNW + 1, iDepthStart, true, LastNWShed);
      }
    if (nFW > 0)
      for (int iW = 0; iW < p.nWings; ++iW) {
        const WingX& w = x[iW];
        need_sec(w.rFW, nFW + 1, "x%W%r_FW smaller than (1:3,:,1:nFW+1)");
        need_sec(w.eFW, nFW, "x%W%Eps_FW smaller than (1:3,:,1:nFW)");
        need(w.gFW.alloc && w.gFW.l1 <= 1 && w.gFW.ub(1) >= nFW && w.gFW.n0 >= w.rFW.n1 - 1 && w.eFW.n1 >= w.rFW.n1 - 1,
             "x%W%Gamma_FW smaller than the lattice");
        sP += w.rFW.n1 * (nFW + 1);
        sC += lat2seg_count(w.rFW.n1, nFW + 1, 1, p.FWShed, p.FWShed);
      }
    const long long f = bMirror ? 2 : 1;
    need(ldC >= 4 && ldP >= 3, "SegConnct/SegPoints leading dimension");
    need(sP * f <= nColP && sC * f <= nColC && sC * f <= nGam && sC * f <= nEps, "segment storage too small");
    // Nullifying for safety (:937-939): Connct, Points, Gamma (not Epsilon)
    {
      int* C = SegConnct;
      range("ofk_fvwp_connct_fill", (long long)ldC * nColC, [=](long long i) { C[i] = -1; });
      fill("ofk_fvwp_points_fill", SegPoints, (long long)ldP * nColP, ReKi(-1));
      fill("ofk_fvwp_gamma_fill", SegGamma, nGam, ReKi(-1));
    }
    const SegOut o{SegConnct, ldC, SegPoints, ldP, SegGamma, SegEpsilon};
    long long hP = 0, hC = 0;
    if (nCNW > 0)
      for (int iW = 0; iW < p.nWings; ++iW)
        lat2seg(x[iW].rNW, x[iW].gNW, x[iW].eNW, nNW + 1, iDepthStart, o, hP, hC, true, LastNWShed, false);
    if (nFW > 0) {
      const long long bkp = hC;
      for (int iW = 0; iW < p.nWings; ++iW)
        lat2seg(x[iW].rFW, x[iW].gFW, x[iW].eFW, nFW + 1, 1, o, hP, hC, p.FWShed, p.FWShed, true);
      // SegConnct(3, iHeadC_bkp:) += nNW, to the end of the array (:953)
      int* C = SegConnct;
      const long long ld = ldC;
      const int add = nNW;
      range("ofk_fvwp_fw_age", (long long)nColC - bkp, [=](long long i) { C[2 + ld * (bkp + i)] += add; });
    }
    long long nSeg = hC, nSegP = hP;
    if (bMirror) {
      // Mirroring (:974-989)
      int* C = SegConnct;
      ReKi* G = SegGamma;
      ReKi* E = SegEpsilon;
      ReKi* P = SegPoints;
      const long long ld = ldC, lp = ldP, ns = nSeg, np = nSegP;
      range("ofk_fvwp_mirror_seg", ns, [=](long long i) {
        const long long j = i + ns;
        C[0 + ld * j] = C[0 + ld * i] + (int)np;
        C[1 + ld * j] = C[1 + ld * i] + (int)np;
        C[2 + ld * j] = C[2 + ld * i];
        C[3 + ld * j] = C[3 + ld * i];
        G[j] = -G[i];
        E[j] = E[i];
      });
      range("ofk_fvwp_mirror_pts", np, [=](long long i) {
        const long long j = i + np;
        P[0 + lp * j] = P[0 + lp * i];
        P[1 + lp * j] = P[1 + lp * i];
        P[2 + lp * j] = -P[2 + lp * i];
      });
      nSeg *= 2;
      nSegP *= 2;
    }
    *nSegOut = (int)nSeg;
    *nSegPOut = (int)nSegP;
  });
}

int ofk_fvwp_seg2part(void* sh, int nSeg, int ppS, int regFunctionPart, void* parth, const ReKi* sentinel) {
  return guarded("seg2part", [&] {
    V::T_Sgmt S(sh);
    V::T_Part Pt(parth);
    auto PP = Pt.P();
    auto PA = Pt.Alpha();
    auto PR = Pt.RegParam();
    const long long nPart = (long long)ppS * nSeg;
    // The pin STOPs when Part%P is not allocated or too small (:1176-1185): the Fortran body handles that.
    need(PP.allocated() && PP.extent(1) >= nPart, "Part%P not allocated or too small");
    need(PA.allocated() && PR.allocated() && PA.extent(0) >= 3 && PP.extent(0) >= 3 && PA.extent(1) >= nPart &&
             PR.extent(0) >= nPart,
         "Part%Alpha/RegParam smaller than Part%P");
    auto SP = S.Points();
    auto SC = S.Connct();
    auto SG = S.Gamma();
    auto SE = S.Epsilon();
    if (nSeg > 0)
      need(SP.allocated() && SC.allocated() && SG.allocated() && SE.allocated() && SC.extent(0) >= 2 &&
               SP.extent(0) >= 3 && SC.extent(1) >= nSeg && SG.extent(0) >= nSeg && SE.extent(0) >= nSeg,
           "Sgmt arrays smaller than nSeg");
    ReKi *P = PP.data(), *A = PA.data(), *R = PR.data();
    const long long ldP = PP.extent(0), ldA = PA.extent(0);
    fill("ofk_fvwp_part_p_fill", P, (long long)PP.size(), *sentinel);
    fill("ofk_fvwp_part_a_fill", A, (long long)PA.size(), *sentinel);
    fill("ofk_fvwp_part_r_fill", R, (long long)PR.size(), *sentinel);
    Pt.nAct() = (int)nPart;
    if (nSeg > 0) {
      // SegmentsToPart (FVW_VortexTools.f90:396-451), iSeg = 1..nSeg, particles from 1
      const ReKi* sp = SP.data();
      const int* sc = SC.data();
      const ReKi *sg = SG.data(), *se = SE.data();
      const long long ldSP = SP.extent(0), ldSC = SC.extent(0), nPts = SP.extent(1);
      // point indices are checked before any particle is written
      int bad = 0;
      Kokkos::parallel_reduce(
          "ofk_fvwp_seg2part_check", Kokkos::RangePolicy<Exec, Kokkos::IndexType<long long>>(0, nSeg),
          [=](long long i, int& b) {
            const int a = sc[0 + ldSC * i], c = sc[1 + ldSC * i];
            if (a < 1 || a > nPts || c < 1 || c > nPts) b += 1;
          },
          bad);  // sum
      need(bad == 0, "SegConnct point index out of range");
      const ReKi rn = ReKi(ppS);
      range("ofk_fvwp_seg2part", nSeg, [=](long long i) {
        const ReKi* p1 = sp + ldSP * (sc[0 + ldSC * i] - 1);
        const ReKi* p2 = sp + ldSP * (sc[1 + ldSC * i] - 1);
        const ReKi P1[3] = {p1[0], p1[1], p1[2]};
        const ReKi DP[3] = {p2[0] - p1[0], p2[1] - p1[1], p2[2] - p1[2]};
        const ReKi SegLen = std::sqrt(DP[0] * DP[0] + DP[1] * DP[1] + DP[2] * DP[2]);
        ReKi SegDir[3];
        if (SegLen > 0) {
          SegDir[0] = DP[0] / SegLen; SegDir[1] = DP[1] / SegLen; SegDir[2] = DP[2] / SegLen;
        } else {
          SegDir[0] = 0; SegDir[1] = 0; SegDir[2] = 0;
        }
        const ReKi G = sg[i];
        const ReKi PartInt[3] = {DP[0] * G / rn, DP[1] * G / rn, DP[2] * G / rn};
        const ReKi PartEps = se[i];
        const ReKi PartLen = SegLen / rn;
        for (int k = 0; k < ppS; ++k) {
          const long long iPart = i * ppS + k;
          const ReKi t = (ReKi(0.5) + ReKi(k)) * PartLen;
          for (int c = 0; c < 3; ++c) {
            P[c + ldP * iPart] = P1[c] + t * SegDir[c];
            A[c + ldA * iPart] = PartInt[c];
          }
          R[iPart] = PartEps;
        }
      });
    }
    Pt.RegFunction() = regFunctionPart;
  });
}

// DistributeRequestedWind_Grid (FVW_Subs.f90:699-737): after the LL, NW and FW blocks of V_wind, grid by grid,
// uGrid(1:3,i,j,k) = V_wind(1:3, iP), i fastest. V_wind: the routine's assumed-shape dummy (contiguous).
int ofk_fvwp_wind_grid(const ReKi* V_wind, int ld, int ncol, void* ph, void* mh) {
  return guarded("wind_grid", [&] {
    V::FVW_ParameterType p(ph);
    V::FVW_MiscVarType m(mh);
    const Par q = par(ph);
    long long iP = 0;  // iP_end, 0-based next column = iP
    for (int iW = 0; iW < q.nWings; ++iW) iP += q.nSpan[iW];
    for (int iW = 0; iW < q.nWings; ++iW) iP += (long long)(q.nSpan[iW] + 1) * (q.nNWMax + 1);
    if (p.nFWMax() > 0)
      for (int iW = 0; iW < q.nWings; ++iW) iP += (long long)(FWnSpan + 1) * (p.nFWMax() + 1);
    const int nG = p.nGridOut();
    if (nG <= 0) return;
    auto G = m.GridOutputs();
    need(G.allocated() && G.lbound(0) <= 1 && G.ubound(0) >= nG, "m%GridOutputs smaller than nGridOut");
    long long need_cols = iP;
    for (int iG = 1; iG <= nG; ++iG) {
      V::GridOutType g = G(iG);
      auto u = g.uGrid();
      const int nx = g.nx(), ny = g.ny(), nz = g.nz();
      need(u.allocated() && u.lbound(0) <= 1 && u.ubound(0) >= 3 && u.lbound(1) <= 1 && u.ubound(1) >= nx &&
               u.lbound(2) <= 1 && u.ubound(2) >= ny && u.lbound(3) <= 1 && u.ubound(3) >= nz,
           "uGrid smaller than (3,nx,ny,nz)");
      need_cols += (long long)std::max(nx, 0) * std::max(ny, 0) * std::max(nz, 0);
    }
    need(ld >= 3 && need_cols <= ncol, "V_wind smaller than the grid points");
    for (int iG = 1; iG <= nG; ++iG) {
      V::GridOutType g = G(iG);
      auto u = g.uGrid();
      const int nx = g.nx(), ny = g.ny(), nz = g.nz();
      if (nx <= 0 || ny <= 0 || nz <= 0) continue;
      ReKi* ud = u.data();
      const long long e0 = u.extent(0), e1 = u.extent(1), e2 = u.extent(2);
      const int l0 = u.lbound(0), l1 = u.lbound(1), l2 = u.lbound(2), l3 = u.lbound(3);
      const long long base = iP;
      const long long ldv = ld;
      range("ofk_fvwp_wind_grid", (long long)nx * ny * nz, [=](long long q2) {
        const int i = (int)(q2 % nx) + 1, j = (int)((q2 / nx) % ny) + 1, k = (int)(q2 / ((long long)nx * ny)) + 1;
        const ReKi* v = V_wind + ldv * (base + q2);
        ReKi* t = ud + (1 - l0) + e0 * ((i - l1) + e1 * ((j - l2) + e2 * (long long)(k - l3)));
        t[0] = v[0];
        t[1] = v[1];
        t[2] = v[2];
      });
      iP += (long long)nx * ny * nz;
    }
  });
}

// InducedVelocitiesAll_OnGrid_Calc (FVW_Subs.f90:1133-1185), before the velocity call: CPs(1:3, col) = (xPts(i),
// yPts(j), zPts(k)), col = i + nx*(j-1 + ny*(k-1)); Uind = 0; FlattenValues(uGrid, Uind) (FVW_VortexTools.f90:189-202).
int ofk_fvwp_grid_pack(void* gh, ReKi* CPs, int ldC, int nColC, ReKi* Uind, int ldU, int nColU) {
  return guarded("grid_pack", [&] {
    V::GridOutType g(gh);
    const int nx = g.nx(), ny = g.ny(), nz = g.nz();
    auto X = g.xPts();
    auto Y = g.yPts();
    auto Z = g.zPts();
    auto u = g.uGrid();
    const long long n = (long long)nx * ny * nz;
    need(nx >= 0 && ny >= 0 && nz >= 0 && ldC >= 3 && n <= nColC, "CPs smaller than the grid");
    need(X.extent(0) >= nx && Y.extent(0) >= ny && Z.extent(0) >= nz && X.lbound(0) <= 1 && Y.lbound(0) <= 1 &&
             Z.lbound(0) <= 1,
         "xPts/yPts/zPts smaller than the grid");
    const long long ox = 1 - X.lbound(0), oy = 1 - Y.lbound(0), oz = 1 - Z.lbound(0);
    need(u.allocated() && u.extent(0) == ldU && (long long)u.extent(1) * u.extent(2) * u.extent(3) <= nColU,
         "Uind smaller than uGrid");
    const ReKi *x = X.data(), *y = Y.data(), *z = Z.data();
    const long long ld = ldC;
    if (n > 0)
      range("ofk_fvwp_grid_cps", n, [=](long long q) {
        const long long i = q % nx, j = (q / nx) % ny, k = q / ((long long)nx * ny);
        ReKi* c = CPs + ld * q;
        c[0] = x[i + ox];
        c[1] = y[j + oy];
        c[2] = z[k + oz];
      });
    fill("ofk_fvwp_grid_uind0", Uind, (long long)ldU * nColU, ReKi(0));
    const ReKi* ud = u.data();
    const long long nu = (long long)u.extent(1) * u.extent(2) * u.extent(3), e0 = u.extent(0);
    range("ofk_fvwp_grid_flatten", nu, [=](long long q) {
      for (long long c = 0; c < e0; ++c) Uind[c + e0 * q] = ud[c + e0 * q];
    });
  });
}

// InducedVelocitiesAll_OnGrid_Calc, after the velocity call: DeflateValues(Uind, uGrid) (FVW_VortexTools.f90:205-217)
int ofk_fvwp_grid_deflate(const ReKi* Uind, int ldU, int nColU, void* gh) {
  return guarded("grid_deflate", [&] {
    V::GridOutType g(gh);
    auto u = g.uGrid();
    need(u.allocated() && u.extent(0) == ldU && (long long)u.extent(1) * u.extent(2) * u.extent(3) <= nColU,
         "Uind smaller than uGrid");
    ReKi* ud = u.data();
    const long long nu = (long long)u.extent(1) * u.extent(2) * u.extent(3), e0 = u.extent(0);
    range("ofk_fvwp_grid_deflate", nu, [=](long long q) {
      for (long long c = 0; c < e0; ++c) ud[c + e0 * q] = Uind[c + e0 * q];
    });
  });
}

}  // extern "C"

// Unit bemt-inputs: the C API, mode and gemm-variant selection, the BLAS binding. No physics here
// (bemt_inputs_body.hpp). C API and environment: bemt_inputs.hpp. Card: tests/bemt-inputs/unit.md.
#include "bemt_inputs.hpp"

#include "bemt_inputs_common.hpp"
#include "common/ofk_runtime.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <mutex>
#include <vector>

// The process's BLAS (OpenFAST links it for NWTC_LAPACK). Weak: a test tree or a binary without BLAS still
// links; strict mode then reports -3 and the shim keeps the Fortran body.
extern "C" void dgemm_(const char* ta, const char* tb, const int* m, const int* n, const int* k, const double* alpha,
                       const double* a, const int* lda, const double* b, const int* ldb, const double* beta,
                       double* c, const int* ldc, std::size_t lta, std::size_t ltb) __attribute__((weak));

namespace ofk_bi {

void blas_gemm_nt(const double* A, const double* B, double* C) {
  static const int three = 3;
  static const double one = 1.0, zero = 0.0;
  dgemm_("n", "t", &three, &three, &three, &one, A, &three, B, &three, &zero, C, &three, 1, 1);
}
bool blas_available() { return dgemm_ != nullptr; }

namespace {

struct Config {
  bool enabled = true;
  int mode = -1;  // -1: follow OFK_MODE
  int gemm = gemm_fma;
};

const Config& config() {
  static const Config c = [] {
    Config r;
    if (const char* s = std::getenv("OFK_BI")) r.enabled = std::strcmp(s, "fortran") != 0;
    if (const char* s = std::getenv("OFK_BI_MODE")) {
      if (!std::strcmp(s, "strict")) r.mode = static_cast<int>(ofk::Mode::strict);
      else if (!std::strcmp(s, "fast")) r.mode = static_cast<int>(ofk::Mode::fast);
    }
    if (const char* s = std::getenv("OFK_BI_GEMM")) {
      if (!std::strcmp(s, "blas")) r.gemm = gemm_blas;
      else if (!std::strcmp(s, "fma")) r.gemm = gemm_fma;
      else if (!std::strcmp(s, "plain")) r.gemm = gemm_plain;
    }
    return r;
  }();
  return c;
}

int g_mode_override = -1, g_gemm_override = -1;

bool strict_mode() {
  if (g_mode_override >= 0) return g_mode_override == static_cast<int>(ofk::Mode::strict);
  const Config& c = config();
  const int m = c.mode >= 0 ? c.mode : static_cast<int>(ofk::mode());
  return m == static_cast<int>(ofk::Mode::strict);
}
int fast_gemm() { return g_gemm_override >= 0 ? g_gemm_override : config().gemm; }

void announce(bool strict, int gm) {
  static std::once_flag once;
  std::call_once(once, [&] {
    static const char* gn[] = {"blas", "fma", "plain"};
    std::printf("[ofk_bi] bemt-inputs: mode=%s gemm=%s (host, serial)\n", strict ? "strict" : "fast", gn[gm]);
    std::fflush(stdout);
  });
}

// Run f(strict?, gm) with the mode namespace chosen at run time; exceptions never cross into Fortran.
template <class F>
int dispatch(bool needsGemm, F&& f) {
  try {
    const bool strict = strict_mode();
    const int gm = strict ? static_cast<int>(gemm_blas) : fast_gemm();
    announce(strict, gm);
    if (needsGemm && gm == gemm_blas && !blas_available()) return -3;
    f(strict, gm);
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "[ofk_bi] internal error: %s\n", e.what());
  } catch (...) {
    std::fprintf(stderr, "[ofk_bi] internal error\n");
  }
  return -1;
}

// SetSectAvgInflow's batch buffers: per-thread scratch, grow-only (P6). No handle, no map, no lock: every call of this
// unit is serial host code (S2/S3 rule: serial calls take neither Kokkos nor a handle). A rotor's buffers are used
// only inside one SetSectAvgInflow call on one thread, so rotors (and AeroDyn instances) can share a thread's scratch.
template <class R>
struct Buffers {
  std::vector<R> sp, sv, ra, av;
  long long nAlloc = 0;
};
template <class R>
Buffers<R>& scratch() {
  thread_local Buffers<R> b;
  return b;
}

template <class R>
int sect_buffers(int nPts, int nNodes, R** sp, R** sv, R** ra, R** av) {
  try {
    Buffers<R>& b = scratch<R>();
    const std::size_t np = 3 * static_cast<std::size_t>(nPts > 0 ? nPts : 1);
    const std::size_t nn = 3 * static_cast<std::size_t>(nNodes > 0 ? nNodes : 1);
    if (b.sp.size() < np || b.ra.size() < nn) {
      if (b.sp.size() < np) { b.sp.assign(np, R(0)); b.sv.assign(np, R(0)); }
      if (b.ra.size() < nn) { b.ra.assign(nn, R(0)); b.av.assign(nn, R(0)); }
      ++b.nAlloc;
    }
    *sp = b.sp.data(); *sv = b.sv.data(); *ra = b.ra.data(); *av = b.av.data();
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "[ofk_bi] internal error: %s\n", e.what());
  } catch (...) {
    std::fprintf(stderr, "[ofk_bi] internal error\n");
  }
  return -1;
}

// K3/K4: the registered blades (ofk_bi_blade_*) and K4's scratch, per thread, grow-only (P6). A shim registers its
// rotor's blades and calls its kernel in the same routine, on the same thread, so rotors share the table.
template <class R>
struct RotorTable {
  std::vector<BladePtrs<R>> bl;
  std::vector<double> work;
};
template <class R>
RotorTable<R>& rotor_table() {
  thread_local RotorTable<R> t;
  return t;
}

template <class R>
int blade(int k, int nB, const R* inflowVel, const R* tvel, const double* rootOri, const R* pos, const double* disp,
          const double* ori, const R* rvel, const R* rootPos, const double* rootDisp) {
  try {
    if (k < 0 || k >= nB) return -1;
    RotorTable<R>& t = rotor_table<R>();
    if (t.bl.size() < static_cast<std::size_t>(nB)) t.bl.resize(nB);
    if (k == 0)  // a new rotor: forget the previous registration (no stale pointer reaches a kernel)
      for (BladePtrs<R>& b : t.bl) b = BladePtrs<R>{};
    t.bl[k] = BladePtrs<R>{inflowVel, tvel, rootOri, pos, disp, ori, rvel, rootPos, rootDisp};
    return 0;
  } catch (...) {
    std::fprintf(stderr, "[ofk_bi] internal error\n");
  }
  return -1;
}
// the first nB entries are registered and carry the fields the kernel reads
template <class R>
bool blades_ok(int nB, bool geom) {
  const RotorTable<R>& t = rotor_table<R>();
  if (nB < 1 || t.bl.size() < static_cast<std::size_t>(nB)) return false;
  for (int k = 0; k < nB; ++k) {
    const BladePtrs<R>& b = t.bl[k];
    if (!b.inflowVel || !b.tvel || !b.rootOri) return false;
    if (geom && (!b.pos || !b.disp || !b.ori || !b.rvel || !b.rootPos || !b.rootDisp)) return false;
  }
  return true;
}

}  // namespace
}  // namespace ofk_bi

using namespace ofk_bi;

#define OFK_BI_CALL(FN, ...)              \
  do {                                    \
    if (strict) strict::FN(__VA_ARGS__);  \
    else fast::FN(__VA_ARGS__);           \
  } while (0)

extern "C" {

int ofk_bi_enabled(void) { return config().enabled ? 1 : 0; }

int ofk_bi_pitch_azimuth(int nB, const double* hub, const double* root, double* theta) {
  return dispatch(true, [&](bool strict, int gm) { OFK_BI_CALL(pitch_azimuth, gm, nB, hub, root, theta); });
}

#define OFK_BI_ENTRIES(SFX, R)                                                                                      \
  int ofk_bi_nspt_##SFX(int nN, const double* hub, const double* root, const double* bo, double* oa, double* tw,  \
                        R* toe, R* cant) {                                                                         \
    return dispatch(true, [&](bool strict, int gm) { OFK_BI_CALL(nspt<R>, gm, nN, hub, root, bo, oa, tw, toe, cant); }); \
  }                                                                                                                \
  int ofk_bi_ll_##SFX(int nN, const double* bo, double* oa, double* tw, R* toe, R* cant) {                         \
    return dispatch(false, [&](bool strict, int) { OFK_BI_CALL(ll<R>, nN, bo, oa, tw, toe, cant); });              \
  }                                                                                                                \
  int ofk_bi_rel2hub_##SFX(int nN, const R* pos, const double* disp, const R* hubPos, const double* hubDisp,       \
                           const double* xhat, double* oa, double* rel, double* proj) {                            \
    return dispatch(false, [&](bool strict, int) {                                                                 \
      OFK_BI_CALL(rel2hub<R>, nN, pos, disp, hubPos, hubDisp, xhat, oa, rel, proj);                                \
    });                                                                                                            \
  }                                                                                                                \
  int ofk_bi_ttc_##SFX(int nN, const double* so, const double* rli, double* tw, R* toe, R* cant) {                 \
    return dispatch(false, [&](bool strict, int) { OFK_BI_CALL(ttc<R>, nN, so, rli, tw, toe, cant); });            \
  }                                                                                                                \
  int ofk_bi_sect_points_##SFX(int nN, int nPer, const R* pos, const double* disp, const R* rH, const R* xhat,     \
                               R psiBwd, R dpsi, R* sp, R* rA) {                                                   \
    return dispatch(false, [&](bool strict, int) {                                                                 \
      OFK_BI_CALL(sect_points<R>, nN, nPer, pos, disp, rH, xhat, psiBwd, dpsi, sp, rA);                            \
    });                                                                                                            \
  }                                                                                                                \
  int ofk_bi_sect_avg_##SFX(int nNodes, int nPer, const R* v, R w, R* avg) {                                       \
    return dispatch(false, [&](bool strict, int) { OFK_BI_CALL(sect_avg<R>, nNodes, nPer, v, w, avg); });          \
  }
OFK_BI_ENTRIES(r8, double)
OFK_BI_ENTRIES(r4, float)

#define OFK_BI_K34_ENTRIES(SFX, R)                                                                                  \
  int ofk_bi_blade_##SFX(int k, int nB, const R* inflowVel, const R* tvel, const double* rootOri, const R* pos,     \
                         const double* disp, const double* ori, const R* rvel, const R* rootPos,                   \
                         const double* rootDisp) {                                                                 \
    return blade<R>(k, nB, inflowVel, tvel, rootOri, pos, disp, ori, rvel, rootPos, rootDisp);                     \
  }                                                                                                                \
  int ofk_bi_disk_avg_##SFX(int nB, int nN, const double* hubOri, const R* dist, R* avgDiskVel, R* avgDiskVelDist,  \
                            R* vDiskAvg, R* vDotX, double* xhat, double* yhat, double* zhat, double* az) {         \
    if (nB < 1 || nN < 1 || !blades_ok<R>(nB, false) || (yhat && (!zhat || !az))) return -1;                    \
    const BladePtrs<R>* bl = rotor_table<R>().bl.data();                                                           \
    return dispatch(false, [&](bool strict, int) {                                                                 \
      OFK_BI_CALL(disk_avg<R>, nB, nN, hubOri, dist, bl, avgDiskVel, avgDiskVelDist, vDiskAvg, vDotX, xhat, yhat,  \
                  zhat, az);                                                                                       \
    });                                                                                                            \
  }                                                                                                                \
  int ofk_bi_bemt_##SFX(int nB, int nN, int apm, int bemMod, R piBy2, const double* hubOri, const R* hubPos,        \
                        const double* hubDisp, const R* hubRotVel, const R* dist, const R* vin, R* avgDiskVel,     \
                        R* avgDiskVelDist, R* vDiskAvg, R* vDotX, R* yaw, R* tilt, double* oa, R* toe, R* cant,    \
                        R* V0, double* xhat, R* unDisk, R* omega, R* chi0, R* psiSkewOffset, R* psi_s, R* rLocal,  \
                        R* drdz, R* theta, R* toeAngle, R* cantAngle, R* Vx, R* Vy, R* Vz, R* xVelCorr,            \
                        R* omega_z, R* TSR) {                                                                      \
    if (nB < 1 || nN < 1 || apm < 1 || apm > 3 || (apm == 2 && nN < 2) || !blades_ok<R>(nB, true)) return -1;   \
    RotorTable<R>& t = rotor_table<R>();                                                                           \
    const std::size_t nw = static_cast<std::size_t>(nN) * nB + nB + 6 * static_cast<std::size_t>(nN);             \
    try {                                                                                                          \
      if (t.work.size() < nw) t.work.resize(nw);                                                                   \
    } catch (...) {                                                                                                \
      return -1;                                                                                                   \
    }                                                                                                              \
    const BemtArgs<R> a{nB, nN, apm, bemMod, piBy2, hubOri, hubPos, hubDisp, hubRotVel, dist, vin, t.bl.data(),     \
                        avgDiskVel, avgDiskVelDist, vDiskAvg, vDotX, yaw, tilt, oa, toe, cant, V0, xhat, unDisk,   \
                        omega, chi0, psiSkewOffset, psi_s, rLocal, drdz, theta, toeAngle, cantAngle, Vx, Vy, Vz,   \
                        xVelCorr, omega_z, TSR, t.work.data()};                                                    \
    return dispatch(apm == 1, [&](bool strict, int gm) { OFK_BI_CALL(bemt<R>, gm, a); });                          \
  }
OFK_BI_K34_ENTRIES(r8, double)
OFK_BI_K34_ENTRIES(r4, float)

int ofk_bi_sect_buffers_r8(const void*, int nPts, int nNodes, double** sp, double** sv, double** ra, double** av) {
  return sect_buffers(nPts, nNodes, sp, sv, ra, av);
}
int ofk_bi_sect_buffers_r4(const void*, int nPts, int nNodes, float** sp, float** sv, float** ra, float** av) {
  return sect_buffers(nPts, nNodes, sp, sv, ra, av);
}
void ofk_bi_free(const void*) {
  scratch<double>() = Buffers<double>();
  scratch<float>() = Buffers<float>();
  rotor_table<double>() = RotorTable<double>();
  rotor_table<float>() = RotorTable<float>();
}
long long ofk_bi_stats(const void*, int rk) { return rk == 4 ? scratch<float>().nAlloc : scratch<double>().nAlloc; }

void ofk_bi_set_variant(int mode, int gemm) {
  g_mode_override = mode >= 0 ? mode : -1;
  g_gemm_override = (gemm >= 0 && gemm <= 2) ? gemm : -1;
}

}  // extern "C"

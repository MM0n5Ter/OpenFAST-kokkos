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
#include <memory>
#include <mutex>
#include <unordered_map>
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

template <class R>
struct Buffers {
  std::vector<R> sp, sv, ra, av;
  long long nAlloc = 0;
};
struct Handle {
  Buffers<double> d;
  Buffers<float> f;
};
std::mutex g_mu;
std::unordered_map<const void*, std::unique_ptr<Handle>>& handles() {
  static std::unordered_map<const void*, std::unique_ptr<Handle>> h;
  return h;
}
Buffers<double>& pick(Handle& h, double*) { return h.d; }
Buffers<float>& pick(Handle& h, float*) { return h.f; }

template <class R>
int sect_buffers(const void* key, int nPts, int nNodes, R** sp, R** sv, R** ra, R** av) {
  try {
    std::lock_guard<std::mutex> lk(g_mu);
    auto& p = handles()[key];
    if (!p) p = std::make_unique<Handle>();
    Buffers<R>& b = pick(*p, static_cast<R*>(nullptr));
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

int ofk_bi_sect_buffers_r8(const void* key, int nPts, int nNodes, double** sp, double** sv, double** ra, double** av) {
  return sect_buffers(key, nPts, nNodes, sp, sv, ra, av);
}
int ofk_bi_sect_buffers_r4(const void* key, int nPts, int nNodes, float** sp, float** sv, float** ra, float** av) {
  return sect_buffers(key, nPts, nNodes, sp, sv, ra, av);
}
void ofk_bi_free(const void* key) {
  std::lock_guard<std::mutex> lk(g_mu);
  handles().erase(key);
}
long long ofk_bi_stats(const void* key, int rk) {
  std::lock_guard<std::mutex> lk(g_mu);
  auto it = handles().find(key);
  if (it == handles().end()) return -1;
  return rk == 4 ? it->second->f.nAlloc : it->second->d.nAlloc;
}

void ofk_bi_set_variant(int mode, int gemm) {
  g_mode_override = mode >= 0 ? mode : -1;
  g_gemm_override = (gemm >= 0 && gemm <= 2) ? gemm : -1;
}

}  // extern "C"

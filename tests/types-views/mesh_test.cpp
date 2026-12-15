// Hand-written half of the type-view test: the kinds and the MeshType view (tests/types-views/main.f90).
#include <cstdio>

#include "types/ofk_views.hpp"

#define CHK(cond)                                                              \
  do {                                                                         \
    if (!(cond)) {                                                             \
      ++*nfail;                                                                \
      std::fprintf(stderr, "FAIL (C++ reads the view): MeshType: %s\n", #cond); \
    }                                                                          \
  } while (0)

using namespace ofk::types;

extern "C" int ofk_vt_kinds() { return check_kinds() ? 1 : 0; }

extern "C" void ofk_vt_mesh(void* h, int* nfail) {
  MeshType m(h);
  CHK(m.handle() == h);
  CHK(m.Nnodes() == 3);
  CHK(m.initialized() && m.committed());
  auto pos = m.Position();
  auto f = m.Force();
  auto mo = m.Moment();
  auto td = m.TranslationDisp();
  auto o = m.Orientation();
  CHK(pos.allocated() && pos.extent(0) == 3 && pos.extent(1) == 3 && pos.lbound(0) == 1);
  CHK(f.allocated() && f.extent(0) == 3 && f.extent(1) == 3);
  CHK(mo.allocated() && td.allocated());
  CHK(o.allocated() && o.extent(0) == 3 && o.extent(1) == 3 && o.extent(2) == 3);
  CHK(m.RefOrientation().allocated());
  // Not requested from MeshCreate. (TranslationVel is: MeshCreate adds it to a mesh with Orientation.)
  CHK(!m.RotationVel().allocated() && !m.Scalars().allocated());
  if (!(pos.allocated() && f.allocated() && mo.allocated() && td.allocated())) return;
  for (int i = 1; i <= 3; ++i)
    for (int j = 1; j <= 3; ++j) {
      CHK(pos(j, i) == static_cast<ReKi>(j * i));
      CHK(f(j, i) == static_cast<ReKi>(10 * i + j));
      CHK(td(j, i) == static_cast<R8Ki>(20 * i + j));
      mo(j, i) = static_cast<ReKi>(100 * i + j);
    }
}

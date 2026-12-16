// Hand-written half of the type-view test: the kinds and the MeshType view (tests/types-views/main.f90).
#include <cstdio>

#include <cstring>

#include "types/BEMT_Views.hpp"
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

#undef CHK
#define CHK(cond)                                                    \
  do {                                                               \
    if (!(cond)) {                                                   \
      ++*nfail;                                                      \
      std::fprintf(stderr, "FAIL (C++ reads the view): %s\n", #cond); \
    }                                                                \
  } while (0)

extern "C" void ofk_vt_outparm(void* h, int* nfail) {
  OutParmType op(h);
  CHK(op.handle() == h);
  CHK(op.Indx() == 7 && op.SignM() == -1);
  CHK(op.Name().str() == "RtAeroFxh" && op.Units().str() == "(N)");
  CHK(op.Name().len == op.Units().len && op.Name().len >= 10);
  op.Indx() = 8;
  op.SignM() = 1;
  op.Name().assign("B1N1Fx");
  op.Units().assign("(kN)");
}

// state 0: phi not allocated; 1: allocated(0,3); 2: allocated(2,3)
extern "C" void ofk_vt_alloc(void* h, int state, int* nfail) {
  const auto phi = BEMT::BEMT_ConstraintStateType(h).phi();
  CHK(phi.allocated() == (state != 0));
  CHK(phi.has_data() == (state == 2));
  CHK(phi.extent(0) == (state == 2 ? 2 : 0) && phi.extent(1) == (state == 0 ? 0 : 3));
}

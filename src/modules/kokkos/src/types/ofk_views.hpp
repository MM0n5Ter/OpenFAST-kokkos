// Base of the generated type views (notes/types-views.md). Hand-written. No Kokkos here: plain
// C++ glue uses it too. The Fortran side is src/modules/nwtc-library/views/ofk_views_base.f90;
// the two layouts must match.
//
// Fortran owns every registry type. A view class (generated, <Module>_Views.hpp) is built from
// the address of a Fortran object and gives typed access to the same memory:
//
//   ofk::types::AeroDyn::RotParameterType p(handle);   // one call into Fortran fills the view
//   int nb = p.NumBlades();                             // scalar: a reference into Fortran memory
//   auto r = p.BlRad();  double x = r(j, k);            // array: Fortran indices and bounds
//   auto b = p.BEMT();                                  // nested type: its own view, built on use
//
// A view is a snapshot of addresses. Build it again after Fortran allocates, deallocates or
// moves a field. Views do not own anything.
#ifndef OFK_TYPES_VIEWS_HPP
#define OFK_TYPES_VIEWS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace ofk {
namespace types {

constexpr int MAXRANK = 5;

// Layout of ofk_arr in ofk_views_base.f90.
struct ofk_arr {
  void* data;
  std::int64_t elem_bytes;
  std::int32_t rank;
  std::int32_t lb[MAXRANK];
  std::int32_t n[MAXRANK];
  std::int32_t alloc;  // 1: allocated or associated in Fortran (data is still null when it is empty)
};
static_assert(sizeof(ofk_arr) == 64, "ofk_arr layout");

// Fortran kinds. OPENFAST_DOUBLE_PRECISION is OpenFAST's global definition; check_kinds() below
// compares these against the Fortran build at run time.
#ifdef OPENFAST_DOUBLE_PRECISION
using ReKi = double;
#else
using ReKi = float;
#endif
using DbKi = double;
using R8Ki = double;
using SiKi = float;
using IntKi = std::int32_t;

// A default-kind Fortran LOGICAL: four bytes, .true. is 1 (gfortran) or -1 (Intel); any non-zero
// value reads as true. Writes store 1.
struct Logical {
  std::int32_t v;
  operator bool() const { return v != 0; }
  Logical& operator=(bool b) {
    v = b ? 1 : 0;
    return *this;
  }
};

[[noreturn]] inline void view_error(const char* what, const char* where) {
  std::fprintf(stderr, "ofk::types: %s (%s)\n", what, where ? where : "?");
  std::abort();
}

// Shape of an array field: lower bounds and extents, column-major linear index.
template <int R>
struct Shape {
  std::array<std::int32_t, R> lb{}, n{};
  bool alloc_ = false;
  // Fortran's allocated() / associated(): true for an empty array too. data() is null when the
  // array is empty or (pointer fields) not contiguous.
  bool allocated() const { return alloc_; }
  Shape() = default;
  Shape(const ofk_arr& a, const char* where) : alloc_(a.alloc != 0) {
    if (a.rank != R) view_error("rank mismatch between the view and the Fortran field", where);
    for (int d = 0; d < R; ++d) {
      lb[d] = a.lb[d];
      n[d] = a.n[d];
    }
  }
  int extent(int d) const { return n[d]; }
  int lbound(int d) const { return lb[d]; }
  int ubound(int d) const { return lb[d] + n[d] - 1; }
  std::size_t size() const {
    std::size_t s = 1;
    for (int d = 0; d < R; ++d) s *= static_cast<std::size_t>(n[d]);
    return s;
  }
  template <class... I>
  std::size_t linear(I... i) const {
    static_assert(sizeof...(I) == R, "number of indices must equal the rank");
    const std::ptrdiff_t idx[R] = {static_cast<std::ptrdiff_t>(i)...};
    std::size_t k = 0, stride = 1;
    for (int d = 0; d < R; ++d) {
#ifdef OFK_VIEWS_BOUNDS_CHECK
      if (idx[d] < lb[d] || idx[d] >= lb[d] + n[d]) view_error("index out of bounds", "Shape::linear");
#endif
      k += static_cast<std::size_t>(idx[d] - lb[d]) * stride;
      stride *= static_cast<std::size_t>(n[d]);
    }
    return k;
  }
};

// An array of a basic type. operator() takes Fortran indices (the field's own lower bounds).
template <class T, int R>
class Arr : public Shape<R> {
  T* d_ = nullptr;

 public:
  Arr() = default;
  Arr(const ofk_arr& a, const char* where = nullptr) : Shape<R>(a, where), d_(static_cast<T*>(a.data)) {
    if (a.elem_bytes != static_cast<std::int64_t>(sizeof(T)))
      view_error("element size mismatch between the view and the Fortran field (precision?)", where);
  }
  bool has_data() const { return d_ != nullptr; }
  T* data() const { return d_; }
  template <class... I>
  T& operator()(I... i) const {
    return d_[this->linear(i...)];
  }
};

// A character scalar: len bytes, blank padded, not null terminated.
struct Str {
  char* p = nullptr;
  std::size_t len = 0;
  Str() = default;
  Str(char* p_, std::size_t len_) : p(p_), len(len_) {}
  explicit Str(const ofk_arr& a) : p(static_cast<char*>(a.data)), len(static_cast<std::size_t>(a.elem_bytes)) {}
  // Value without the trailing blanks.
  std::string str() const {
    std::size_t m = p ? len : 0;
    while (m > 0 && p[m - 1] == ' ') --m;
    return std::string(p ? p : "", m);
  }
  // Fortran assignment: truncate or pad with blanks.
  void assign(const std::string& s) const {
    if (!p) return;
    const std::size_t m = s.size() < len ? s.size() : len;
    std::memcpy(p, s.data(), m);
    std::memset(p + m, ' ', len - m);
  }
};

// An array of character strings.
template <int R>
class StrArr : public Shape<R> {
  char* d_ = nullptr;
  std::size_t len_ = 0;

 public:
  StrArr() = default;
  StrArr(const ofk_arr& a, const char* where = nullptr)
      : Shape<R>(a, where), d_(static_cast<char*>(a.data)), len_(static_cast<std::size_t>(a.elem_bytes)) {}
  bool has_data() const { return d_ != nullptr; }
  std::size_t len() const { return len_; }
  Str at_linear(std::size_t k) const { return Str(d_ + k * len_, len_); }
  template <class... I>
  Str operator()(I... i) const {
    return at_linear(this->linear(i...));
  }
};

// A derived type that has no generated view (framework types: mesh mapping, flow field, ...).
class Opaque {
  void* h_ = nullptr;

 public:
  Opaque() = default;
  explicit Opaque(void* h) : h_(h) {}
  void* handle() const { return h_; }
  explicit operator bool() const { return h_ != nullptr; }
};

// An array of a derived type. operator() builds the element's view.
template <class U, int R>
class ArrOf : public Shape<R> {
  char* d_ = nullptr;
  std::int64_t stride_ = 0;

 public:
  ArrOf() = default;
  ArrOf(const ofk_arr& a, const char* where = nullptr)
      : Shape<R>(a, where), d_(static_cast<char*>(a.data)), stride_(a.elem_bytes) {}
  bool has_data() const { return d_ != nullptr; }
  void* handle_linear(std::size_t k) const { return d_ + static_cast<std::int64_t>(k) * stride_; }
  U at_linear(std::size_t k) const { return U(handle_linear(k)); }
  // Address of one element, to pass back to Fortran without building its view.
  template <class... I>
  void* handle(I... i) const {
    return d_ ? handle_linear(this->linear(i...)) : nullptr;
  }
  template <class... I>
  U operator()(I... i) const {
    return at_linear(this->linear(i...));
  }
};

extern "C" void ofk_views_kinds(int* reki, int* dbki, int* r8ki, int* siki, int* intki, int* logical_bytes, int* maxrank);

// True when the C++ typedefs above match the Fortran build. Call once at start-up.
inline bool check_kinds() {
  int reki, dbki, r8ki, siki, intki, lg, mr;
  ofk_views_kinds(&reki, &dbki, &r8ki, &siki, &intki, &lg, &mr);
  return reki == static_cast<int>(sizeof(ReKi)) && dbki == static_cast<int>(sizeof(DbKi)) &&
         r8ki == static_cast<int>(sizeof(R8Ki)) && siki == static_cast<int>(sizeof(SiKi)) &&
         intki == static_cast<int>(sizeof(IntKi)) && lg == static_cast<int>(sizeof(Logical)) && mr == MAXRANK;
}

// ---- MeshType (ModMesh_Types.f90). Hand-written: the type is not registry-generated. ----
struct MeshType_cview {
  void* initialized;
  void* committed;
  void* Nnodes;
  ofk_arr fieldmask, Position, RefOrientation, Force, Moment, Orientation, TranslationDisp, RotationVel,
      TranslationVel, RotationAcc, TranslationAcc, Scalars;
};
extern "C" void ofk_view_MeshType(void* obj, MeshType_cview* v);

// Node data of a mesh. Fields that the mesh does not carry are not allocated(). Element tables,
// siblings and the mapping machinery stay in Fortran.
class MeshType {
  void* h_ = nullptr;
  MeshType_cview v_{};

 public:
  MeshType() = default;
  explicit MeshType(void* h) : h_(h) {
    if (h_) ofk_view_MeshType(h_, &v_);
  }
  void* handle() const { return h_; }
  explicit operator bool() const { return h_ != nullptr; }
  Logical& initialized() const { return *static_cast<Logical*>(v_.initialized); }
  Logical& committed() const { return *static_cast<Logical*>(v_.committed); }
  std::int32_t& Nnodes() const { return *static_cast<std::int32_t*>(v_.Nnodes); }
  Arr<Logical, 1> fieldmask() const { return Arr<Logical, 1>(v_.fieldmask, "MeshType%fieldmask"); }
  Arr<ReKi, 2> Position() const { return Arr<ReKi, 2>(v_.Position, "MeshType%Position"); }
  Arr<R8Ki, 3> RefOrientation() const { return Arr<R8Ki, 3>(v_.RefOrientation, "MeshType%RefOrientation"); }
  Arr<ReKi, 2> Force() const { return Arr<ReKi, 2>(v_.Force, "MeshType%Force"); }
  Arr<ReKi, 2> Moment() const { return Arr<ReKi, 2>(v_.Moment, "MeshType%Moment"); }
  Arr<R8Ki, 3> Orientation() const { return Arr<R8Ki, 3>(v_.Orientation, "MeshType%Orientation"); }
  Arr<R8Ki, 2> TranslationDisp() const { return Arr<R8Ki, 2>(v_.TranslationDisp, "MeshType%TranslationDisp"); }
  Arr<ReKi, 2> RotationVel() const { return Arr<ReKi, 2>(v_.RotationVel, "MeshType%RotationVel"); }
  Arr<ReKi, 2> TranslationVel() const { return Arr<ReKi, 2>(v_.TranslationVel, "MeshType%TranslationVel"); }
  Arr<ReKi, 2> RotationAcc() const { return Arr<ReKi, 2>(v_.RotationAcc, "MeshType%RotationAcc"); }
  Arr<ReKi, 2> TranslationAcc() const { return Arr<ReKi, 2>(v_.TranslationAcc, "MeshType%TranslationAcc"); }
  Arr<ReKi, 2> Scalars() const { return Arr<ReKi, 2>(v_.Scalars, "MeshType%Scalars"); }
};

// ---- OutParmType (NWTC_Library_Types.f90): one selected output channel. Hand-written. ----
struct OutParmType_cview {
  void* Indx;
  ofk_arr Name, Units;
  void* SignM;
};
extern "C" void ofk_view_OutParmType(void* obj, OutParmType_cview* v);

class OutParmType {
  void* h_ = nullptr;
  OutParmType_cview v_{};

 public:
  OutParmType() = default;
  explicit OutParmType(void* h) : h_(h) {
    if (h_) ofk_view_OutParmType(h_, &v_);
  }
  void* handle() const { return h_; }
  explicit operator bool() const { return h_ != nullptr; }
  std::int32_t& Indx() const { return *static_cast<std::int32_t*>(v_.Indx); }
  Str Name() const { return Str(v_.Name); }
  Str Units() const { return Str(v_.Units); }
  std::int32_t& SignM() const { return *static_cast<std::int32_t*>(v_.SignM); }
};

}  // namespace types
}  // namespace ofk

#endif

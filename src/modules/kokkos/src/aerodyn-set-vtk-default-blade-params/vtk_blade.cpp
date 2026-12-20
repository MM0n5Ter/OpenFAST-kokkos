#include <cmath>
#include <cstddef>

namespace {
// The pin computes the norm in ReKi, then stores it in SiKi.
template <class Real>
float distance_from_root(const Real* point, const Real* root) noexcept {
  const Real dx = point[0] - root[0];
  const Real dy = point[1] - root[1];
  const Real dz = point[2] - root[2];
  return static_cast<float>(std::sqrt(dx * dx + dy * dy + dz * dz));
}

template <class Real>
void fill_tower(int nodes, const Real* position, float base_diameter, float taper,
                float* radii) noexcept {
  // The caller scales the taper at station N-1. Fill all N stations.
  for (int i = 0; i < nodes; ++i) {
    const float length = distance_from_root(position + 3 * std::size_t(i), position);
    const float delta = taper * length;
    radii[i] = static_cast<float>(Real{0.5} * base_diameter + delta);
  }
}

template <class Real>
void fill_sections(int nodes, int points, int root_node, const Real* position,
                   const Real* chords, const Real* xc, const Real* yc, const Real* scale,
                   float length, float cylinder, float split, float outer, float* out) noexcept {
  const Real* root = position + 3 * std::size_t(root_node - 1);
  for (int i = 0; i < nodes; ++i) {
    const float radius = distance_from_root(position + 3 * std::size_t(i), root);
    float chord, pitch;
    // Default-real literals promote expressions in R8, but assignments round to R4.
    if (radius <= split) {
      const float ratio = radius / split;
      chord = static_cast<float>((scale[0] + scale[1] * ratio) * length);
      pitch = static_cast<float>(Real{0.25} + Real{0.125} * ratio);
    } else {
      chord = static_cast<float>((scale[2] - scale[0] * (radius - split) / outer) * length);
      pitch = 0.375f;
    }
    if (chords) chord = static_cast<float>(chords[i]);

    // Fortran AirfoilCoords(2,points,nodes), including both trailing-edge points.
    float* section = out + 2 * std::size_t(i) * points;
    if (radius <= cylinder) {
      chord /= 2.0f;
      for (int j = 0; j < points; ++j) {
        const float x = static_cast<float>(yc[j]);
        const float y = static_cast<float>(xc[j] - Real{0.5});
        const float angle = std::atan2(y, x);
        section[2*j] = chord * std::cos(angle);
        section[2*j+1] = chord * std::sin(angle);
      }
    } else {
      for (int j = 0; j < points; ++j) {
        const float x = static_cast<float>(yc[j]);
        const float y = static_cast<float>(xc[j] - pitch);
        section[2*j] = chord * x;
        section[2*j+1] = chord * y;
      }
    }
  }
}
}  // namespace

#define OFK_VTK_ABI(suffix, Real)                                                       \
  extern "C" void ofk_vtk_blade_##suffix(                                               \
      int nodes, int points, int root_node, const Real* position, const Real* chords,     \
      const Real* xc, const Real* yc, const Real* scale, float length, float cylinder,    \
      float split, float outer, float* out) noexcept {                                   \
    fill_sections(nodes, points, root_node, position, chords, xc, yc, scale, length,      \
                  cylinder, split, outer, out);                                          \
  }

OFK_VTK_ABI(r4, float)
OFK_VTK_ABI(r8, double)
#undef OFK_VTK_ABI

extern "C" void ofk_vtk_tower_r4(int n, const float* position, float base_diameter,
                                  float taper, float* radii) noexcept {
  fill_tower(n, position, base_diameter, taper, radii);
}

extern "C" void ofk_vtk_tower_r8(int n, const double* position, float base_diameter,
                                  float taper, float* radii) noexcept {
  fill_tower(n, position, base_diameter, taper, radii);
}

// Read GNU little-endian stream captures on the local x86 host.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" void ofk_vtk_tower_r4(int, const float*, float, float, float*) noexcept;
extern "C" void ofk_vtk_tower_r8(int, const double*, float, float, float*) noexcept;

template <class Real, class Function>
void replay(const std::string& path, Function fill) {
  std::ifstream input(path, std::ios::binary);
  std::int32_t n = 0;
  input.read(reinterpret_cast<char*>(&n), sizeof(n));
  if (!input || n != 13) throw std::runtime_error("unexpected MHK station count");
  std::vector<Real> xyz(3*n);
  std::vector<float> expected(n), actual(n+2, -91.0f);
  input.read(reinterpret_cast<char*>(xyz.data()), sizeof(Real)*xyz.size());
  input.read(reinterpret_cast<char*>(expected.data()), sizeof(float)*n);
  if (!input || input.peek() != std::char_traits<char>::eof())
    throw std::runtime_error("wrong record size");
  const auto before = xyz;
  Real square = 0;
  for (int axis = 0; axis < 3; ++axis) {
    const Real diff = xyz[3*(n-2)+axis] - xyz[axis];
    square += diff*diff;
  }
  const float height = static_cast<float>(std::sqrt(square));
  if (!(height > 0)) throw std::runtime_error("invalid tower");
  const float ratio = height / 87.6f;
  const float base = static_cast<float>(Real(6.0)*ratio);
  const float top = static_cast<float>(Real(3.87)*ratio);
  const float taper = static_cast<float>(Real(0.5)*(top-base)/height);
  fill(n, xyz.data(), base, taper, actual.data()+1);
  if (std::memcmp(expected.data(), actual.data()+1, n*sizeof(float)) ||
      std::memcmp(before.data(), xyz.data(), xyz.size()*sizeof(Real)) ||
      actual.front() != -91.0f || actual.back() != -91.0f)
    throw std::runtime_error("tower mismatch or modified guard");
  std::cout << path << " exact " << n << '\n';
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const std::string root(argv[1]);
  for (const std::string deck : {"mhk", "profiles"}) {
    const auto suffix = "/pin_trace/" + deck + "/tower.bin";
    replay<float>(root+"/capture-r4"+suffix, ofk_vtk_tower_r4);
    replay<double>(root+"/capture-r8"+suffix, ofk_vtk_tower_r8);
    replay<double>(root+"/capture-omp"+suffix, ofk_vtk_tower_r8);
  }
}

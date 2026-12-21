// Read the GNU driver trace captured at the public FVW output call.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" float ofk_output_radius_r4(int, const float*, const float*, const float*,
                                      const float*, float) noexcept;
extern "C" double ofk_output_radius_r8(int, const double*, const double*, const double*,
                                       const double*, double) noexcept;

template<class Real, class Function>
void replay(const std::string& path, Function radius) {
  std::ifstream input(path, std::ios::binary);
  auto read = [&](auto* ptr, int count) {
    if (!input.read(reinterpret_cast<char*>(ptr), count*sizeof(*ptr)))
      throw std::runtime_error("short trace");
  };
  for (int call = 0; call < 3; ++call) {
    std::int32_t blades, nodes;
    double axes[9];
    Real hub[3], y[3], z[3], expected, maximum = 0;
    read(&blades, 1);
    read(&nodes, 1);
    if (blades != 3 || nodes != 51) throw std::runtime_error("unexpected geometry");
    read(axes, 9);
    read(hub, 3);
    for (int i = 0; i < 3; ++i) {
      y[i] = static_cast<Real>(axes[3*i+1]);
      z[i] = static_cast<Real>(axes[3*i+2]);
    }
    std::vector<Real> xyz(3*nodes);
    for (int b = 0; b < blades; ++b) {
      read(xyz.data(), 3*nodes);
      const auto before = xyz;
      maximum = radius(nodes, xyz.data(), hub, y, z, maximum);
      if (std::memcmp(before.data(), xyz.data(), xyz.size()*sizeof(Real)))
        throw std::runtime_error("mutated mesh");
    }
    read(&expected, 1);
    if (!std::isfinite(expected) || expected <= 0 || std::memcmp(&maximum, &expected, sizeof(Real)))
      throw std::runtime_error("radius mismatch");
  }
  if (input.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra record");
  std::cout << path << " exact 3 calls\n";
}

int main(int argc, char** argv) {
  if (argc!=2) return 2;
  const std::string root(argv[1]);
  replay<float>(root+"/capture-r4/pin_trace/trace.bin", ofk_output_radius_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(root+"/capture-"+cfg+"/pin_trace/trace.bin", ofk_output_radius_r8);
}

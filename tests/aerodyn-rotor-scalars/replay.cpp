// Replay the speed and skew records captured in Calc_WriteOutput.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

extern "C" float ofk_output_speed_r4(const float*, const double*) noexcept;
extern "C" double ofk_output_speed_r8(const double*, const double*) noexcept;
extern "C" float ofk_output_skew_r4(const float*, float, float) noexcept;
extern "C" double ofk_output_skew_r8(const double*, double, double) noexcept;

template<class Real, class Speed, class Skew>
void replay(const std::string& path, Speed speed, Skew skew) {
  std::ifstream file(path, std::ios::binary);
  auto read = [&](auto& value) {
    if (!file.read(reinterpret_cast<char*>(&value), sizeof(value)))
      throw std::runtime_error("short trace");
  };
  for (int i = 0; i < 3; ++i) {
    double matrix[9];
    Real vel[3], omega, wind[3], x, angle, degrees;
    read(matrix);
    read(vel);
    read(omega);
    read(wind);
    read(x);
    read(angle);
    read(degrees);
    Real a = speed(vel, matrix);
    Real b = skew(wind, x, Real{50} * std::numeric_limits<Real>::epsilon());
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(degrees) ||
        std::memcmp(&a, &omega, sizeof(a)) || std::memcmp(&b, &angle, sizeof(b)))
      throw std::runtime_error("scalar mismatch");
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("trailing trace");
  std::cout << path << " exact 3 pairs\n";
}

int main(int argc, char** argv) {
  if (argc!=3) return 2;
  const std::string root(argv[1]);
  const std::string deck(argv[2]);
  replay<float>(root+"/"+deck+"-r4/pin_trace/trace.bin",ofk_output_speed_r4,ofk_output_skew_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(root+"/"+deck+"-"+cfg+"/pin_trace/trace.bin",ofk_output_speed_r8,ofk_output_skew_r8);
}

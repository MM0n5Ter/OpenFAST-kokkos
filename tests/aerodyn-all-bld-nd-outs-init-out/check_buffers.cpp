// Standalone check of fixed-width C records, including non-NUL-terminated inputs.
#include <array>
#include <climits>
#include <cstdio>
#include <string>
#include <vector>

extern "C" void ofk_nodal_headers(int, int, const int*, int, const char*, const char*, char*, char*) noexcept;

int main() {
  constexpr int width = 20;
  constexpr std::array<int, 13> nodes{INT_MIN, -1, 0, 1, 9, 10, 99, 100, 999, 1000, 1001, INT_MAX, 1};
  constexpr int blades = 1000;
  constexpr std::size_t size = nodes.size() * blades * width;
  const std::string name = "abcdefghijklmnopqrst";
  const std::string units = "01234567890123456789";
  std::array<char, width> raw_name, raw_units;
  name.copy(raw_name.data(), width);
  units.copy(raw_units.data(), width);
  std::vector<char> h(size + 2, '#'), u(size + 2, '%');
  ofk_nodal_headers(blades, nodes.size(), nodes.data(), width, raw_name.data(), raw_units.data(), h.data()+1, u.data()+1);
  if (h.front()!='#' || h.back()!='#' || u.front()!='%' || u.back()!='%') return 1;
  std::size_t pos = 1;
  for (int b = 1; b <= blades; ++b) {
    for (int node : nodes) {
      char digits[4] = "***";
      if (node >= 0 && node <= 999) std::snprintf(digits, sizeof digits, "%03d", node);
      const std::string expected = "AB"+std::to_string(b)+"N"+digits+name;
      if (std::string(h.data()+pos,width)!=expected.substr(0,width) ||
          std::string(u.data()+pos,width)!=units) return 2;
      pos += width;
    }
  }
  std::printf("PASS %zu guarded records\n", size / width);
}

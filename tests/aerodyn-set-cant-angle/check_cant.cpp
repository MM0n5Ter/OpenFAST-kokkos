#include <cassert>
#include <vector>

extern "C" void ofk_cant_slopes_r4(int, const float*, const float*, float*) noexcept;
extern "C" void ofk_cant_slopes_r8(int, const double*, const double*, double*) noexcept;

template <class Real, class Function>
void check(Function slopes) {
  for (int n : {3, 4, 17, 1001}) {
    std::vector<Real> z(n), f(n), out(n + 2, -99);
    for (int i = 0; i < n; ++i) {
      z[i] = i;
      f[i] = i * i;
    }
    slopes(n, z.data(), f.data(), out.data() + 1);
    assert(out.front() == -99 && out.back() == -99);
    for (int i = 0; i < n; ++i) assert(out[i + 1] == 2 * i);
  }
}

int main() {
  check<float>(ofk_cant_slopes_r4);
  check<double>(ofk_cant_slopes_r8);
}

// Complement the planar rotor traces with the third component and cancellation.
#include <stdexcept>

extern "C" float ofk_output_speed_r4(const float*, const double*) noexcept;
extern "C" double ofk_output_speed_r8(const double*, const double*) noexcept;

template<class Real, class Speed>
void check(Speed speed) {
  const double tilted[9] = {0, 1, 0, 0, 0, 1, 1, 0, 0};
  const Real v[3] = {2, -3, -7};
  if (speed(v, tilted) != -7) throw std::runtime_error("lost vertical component");

  // First row times v gives 3 - 4 + 0. A transpose gives a different answer.
  const double matrix[9] = {0.6, -0.8, 0, 0.8, 0.6, 0, 0, 0, 1};
  const Real reverse[3] = {5, -5, 1};
  if (speed(reverse, matrix) != -1) throw std::runtime_error("reverse rotation");
}

int main() {
  check<float>(ofk_output_speed_r4);
  check<double>(ofk_output_speed_r8);
}

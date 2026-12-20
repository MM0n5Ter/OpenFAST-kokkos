#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" float ofk_output_bemt_radius_r4(int, int, std::size_t, const float*) noexcept;
extern "C" double ofk_output_bemt_radius_r8(int, int, std::size_t, const double*) noexcept;

template<class Real, class Fn>
void replay(const std::string& path, Fn radius) {
  std::ifstream f(path, std::ios::binary);
  auto read = [&](auto* p, std::size_t count) {
    if (!f.read(reinterpret_cast<char*>(p), count*sizeof(*p)))
      throw std::runtime_error("truncated trace");
  };
  for (int i = 0; i < 3; ++i) {
    std::int32_t dims[3];
    read(dims,3);
    const int n = dims[0], b = dims[1];
    if (n<1 || b<1 || n>10000 || b>10 || (dims[2]!=1 && dims[2]!=2))
      throw std::runtime_error("invalid mesh");
    std::vector<Real> data(n*b);
    Real expected;
    read(data.data(),data.size());
    read(&expected,1);
    const auto saved = data;
    Real actual = radius(n,b,n,data.data());
    if (!std::isfinite(actual) || actual<=0 || std::memcmp(&actual,&expected,sizeof(Real)) ||
        std::memcmp(data.data(),saved.data(),data.size()*sizeof(Real)))
      throw std::runtime_error("radius or input mismatch");
    std::cout << path << " exact " << n << 'x' << b << " sample " << dims[2] << '\n';
  }
  if (f.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  for (int n=1; n<=128; ++n) {
    const int stride = n+3;
    std::vector<Real> data(4*stride,90000);
    for (int k=0;k<4;++k) std::fill_n(data.data()+k*stride,n,Real{-1});
    if (radius(n,4,stride,data.data())!=0) throw std::runtime_error("negative radii");
    for (int k=0;k<4;++k) {
      for (int j=0;j<n;++j) {
        Real& elem = data[k*stride+j];
        elem = 17;
        if (radius(n,4,stride,data.data())!=17) throw std::runtime_error("missed station");
        elem = -1;
      }
    }
  }
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  const std::string root(argv[1]);
  replay<float>(root+"/capture-r4/pin_trace/trace.bin",ofk_output_bemt_radius_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(root+"/capture-"+cfg+"/pin_trace/trace.bin",ofk_output_bemt_radius_r8);
}

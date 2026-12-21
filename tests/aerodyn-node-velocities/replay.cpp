// Replay tower and annulus transforms captured from the pinned MHK driver.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

extern "C" void ofk_output_tower_velocity_r4(const double*,const float*,const float*,float*) noexcept;
extern "C" void ofk_output_tower_velocity_r8(const double*,const double*,const double*,double*) noexcept;
extern "C" void ofk_output_blade_velocity_r4(const double*,const float*,const float*,const float*,float*) noexcept;
extern "C" void ofk_output_blade_velocity_r8(const double*,const double*,const double*,const double*,double*) noexcept;

template<class Real, class Tower, class Blade>
void replay(const std::string& path, Tower tower, Blade blade) {
  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& obj) {
    if (!file.read(reinterpret_cast<char*>(&obj),sizeof(obj))) throw std::runtime_error("short trace");
  };
  int total=0, narrowed=0;
  for (int i=0; i<72; ++i) {
    std::array<std::int32_t,2> frame;
    std::array<double,9> dcm;
    read(frame);
    read(dcm);
    const auto saved_dcm=dcm;
    auto check = [&]<int N>() {
      std::array<Real,N> global, expected;
      read(global);
      read(expected);
      const auto saved=global;
      std::array<Real,N+2> result;
      result.fill(-9876);
      auto x=global.data(), out=result.data()+1;
      if constexpr (N==6) tower(dcm.data(),x,x+3,out);
      else blade(dcm.data(),x,x+3,x+6,out);
      if (result.front()!=-9876 || result.back()!=-9876 ||
          std::memcmp(saved.data(),x,sizeof(global)) ||
          std::memcmp(saved_dcm.data(),dcm.data(),sizeof(dcm)) ||
          std::memcmp(expected.data(),out,sizeof(expected)))
        throw std::runtime_error("transform or guard mismatch");
      for (int j=0;j<N;++j) {
        if (!std::isfinite(out[j])) throw std::runtime_error("nonfinite output");
        Real low=0;
        for (int k=0;k<3;++k) low+=static_cast<Real>(dcm[j%3+3*k])*x[3*(j/3)+k];
        narrowed+=low!=out[j];
      }
      total+=N;
    };
    if (frame[0]) check.template operator()<9>();
    else check.template operator()<6>();
  }
  if (total!=594 || file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("record count");
  std::cout << path << " exact " << total << ", same-kind differences " << narrowed << '\n';
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  const std::string prefix=std::string(argv[1])+"/capture-", suffix="/pin_trace/mhk/trace.bin";
  replay<float>(prefix+"r4"+suffix,ofk_output_tower_velocity_r4,ofk_output_blade_velocity_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(prefix+cfg+suffix,ofk_output_tower_velocity_r8,ofk_output_blade_velocity_r8);
}

// Replay the hub followed by the three reported roots of each HelicalWake call.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

extern "C" void ofk_output_loads_r4(const double*,const float*,const float*,float*,float*) noexcept;
extern "C" void ofk_output_loads_r8(const double*,const double*,const double*,double*,double*) noexcept;

template<class Real, class Transform>
void replay(const std::string& path, Transform transform) {
  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& obj) {
    if (!file.read(reinterpret_cast<char*>(&obj),sizeof(obj))) throw std::runtime_error("short trace");
  };
  int narrowed = 0;
  for (int i=0; i<12; ++i) {
    std::int32_t frame;
    std::array<double,9> dcm;
    std::array<Real,6> global, local;
    read(frame);
    read(dcm);
    read(global);
    read(local);
    if (frame!=i%4) throw std::runtime_error("frame order");
    const auto saved_dcm=dcm;
    const auto saved_global=global;
    Real f[5]={-1,0,0,0,-2},m[5]={-3,0,0,0,-4};
    transform(dcm.data(),global.data(),global.data()+3,f+1,m+1);
    if (f[0]!=-1 || f[4]!=-2 || m[0]!=-3 || m[4]!=-4 ||
        std::memcmp(dcm.data(),saved_dcm.data(),sizeof(dcm)) ||
        std::memcmp(global.data(),saved_global.data(),sizeof(global)) ||
        std::memcmp(f+1,local.data(),3*sizeof(Real)) ||
        std::memcmp(m+1,local.data()+3,3*sizeof(Real)))
      throw std::runtime_error("transform or guard mismatch");
    for (int j=0;j<6;++j) {
      if (!std::isfinite(local[j])) throw std::runtime_error("nonfinite output");
      Real reduced = 0;
      for (int k=0;k<3;++k) reduced += static_cast<Real>(dcm[j%3+3*k])*global[3*(j/3)+k];
      narrowed += reduced!=local[j];
    }
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  std::cout << path << " exact 72, same-kind control differences " << narrowed << '\n';
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  const std::string root(argv[1]);
  replay<float>(root+"/capture-r4/pin_trace/trace.bin",ofk_output_loads_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(root+"/capture-"+cfg+"/pin_trace/trace.bin",ofk_output_loads_r8);
}

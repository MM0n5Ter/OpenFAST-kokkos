// Replay active angle slots, checking both ends and unused capacity.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

extern "C" void ofk_output_angles_r4(int,int,float,float*) noexcept;
extern "C" void ofk_output_angles_r8(int,int,double,double*) noexcept;

template<class Real,class Fn>
void replay(const std::string& path,int az,int n,Fn evaluate) {
  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& obj) {
    if (!file.read(reinterpret_cast<char*>(&obj),sizeof(obj))) throw std::runtime_error("short trace");
  };
  for (int i=0;i<3;++i) {
    std::array<std::int32_t,2> counts;
    std::array<Real,32> input,expected;
    Real deg;
    read(counts);
    read(deg);
    read(input);
    read(expected);
    if (counts[0]!=az || counts[1]!=n) throw std::runtime_error("unexpected slots");
    std::array<Real,34> values;
    values.fill(-9876);
    std::memcpy(values.data()+1,input.data(),n*sizeof(Real));
    evaluate(az,n,deg,values.data()+1);
    if (values.front()!=-9876 || std::memcmp(values.data()+1,expected.data(),n*sizeof(Real)))
      throw std::runtime_error("angle mismatch");
    for (int j=n+1;j<34;++j)
      if (values[j]!=-9876) throw std::runtime_error("inactive slot changed");
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  std::cout << path << " exact " << 3*n << '\n';
}

template<class Real,class Fn>
void check(Fn evaluate) {
  std::array<Real,34> a;
  a.fill(-400);
  a[1]=-Real{0};
  a[2]=-180;
  a[3]=225;
  evaluate(3,32,Real{2},a.data()+1);
  if (a[0]!=-400 || a[33]!=-400 || a[1]!=0 || std::signbit(a[1]) ||
      a[2]!=0 || std::signbit(a[2]) || a[3]!=90) throw std::runtime_error("azimuth boundary");
  for (int j=4;j<33;++j)
    if (a[j]!=-800) throw std::runtime_error("wrapped signed angle");
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  check<float>(ofk_output_angles_r4);
  check<double>(ofk_output_angles_r8);
  const std::string prefix=std::string(argv[1])+"/capture-";
  for (bool fvw : {false,true}) {
    const std::string suffix=fvw ? "/pin_trace/helix/trace.bin" : "/pin_trace/mhk/trace.bin";
    const int az=fvw ? 0 : 2, n=fvw ? 28 : 21;
    replay<float>(prefix+"r4"+suffix,az,n,ofk_output_angles_r4);
    for (auto cfg : {"r8","omp"})
      replay<double>(prefix+cfg+suffix,az,n,ofk_output_angles_r8);
  }
}

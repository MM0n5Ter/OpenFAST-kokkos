// Guarded replay of rotor outputs. BEMT reports its own TSR separately.
#include <array>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#define DECLARE(suffix,T) \
extern "C" void ofk_output_rotor_summary_##suffix(T,T,T,T,T,T,int,T*) noexcept
DECLARE(r4,float);
DECLARE(r8,double);
#undef DECLARE

template<class Real,class Fn>
void replay(const std::string& path,int wake,Fn evaluate) {
  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& obj) {
    if (!file.read(reinterpret_cast<char*>(&obj),sizeof(obj))) throw std::runtime_error("short trace");
  };
  std::array<Real,6> out;
  for (int i=0;i<3;++i) {
    std::array<std::int32_t,2> flags;
    std::array<Real,10> v;
    read(flags);
    read(v);
    if (flags[0]!=wake || flags[1]!=wake) throw std::runtime_error("unexpected wake or divide flag");
    out.fill(-9876);
    evaluate(v[0],v[1],v[2],v[3],v[4],v[5],flags[1],out.data()+1);
    if (out.front()!=-9876 || out.back()!=-9876 ||
        std::memcmp(out.data()+1,v.data()+6,(3+wake)*sizeof(Real)) ||
        (!wake && (out[4]!=0 || std::signbit(out[4]))))
      throw std::runtime_error("output mismatch");
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  std::cout << path << " exact " << 3*(3+wake) << '\n';
}

template<class Real,class Fn>
void check(Fn evaluate) {
  std::array<Real,4> out;
  std::feclearexcept(FE_ALL_EXCEPT);
  evaluate(-3,2,5,-Real{0},10,3,0,out.data());
  if (std::fetestexcept(FE_DIVBYZERO|FE_INVALID) || out!=std::array<Real,4>{-30,12,-15,0} ||
      std::signbit(out[3])) throw std::runtime_error("inactive division");
  evaluate(-3,2,5,-4,10,3,1,out.data());
  if (out[3]!=Real{1.5}) throw std::runtime_error("signed ratio");
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  check<float>(ofk_output_rotor_summary_r4);
  check<double>(ofk_output_rotor_summary_r8);
  const std::string prefix=std::string(argv[1])+"/capture-";
  for (int wake : {0,1}) {
    const std::string suffix=wake ? "/pin_trace/helix/trace.bin" : "/pin_trace/mhk/trace.bin";
    replay<float>(prefix+"r4"+suffix,wake,ofk_output_rotor_summary_r4);
    for (auto cfg : {"r8","omp"})
      replay<double>(prefix+cfg+suffix,wake,ofk_output_rotor_summary_r8);
  }
}

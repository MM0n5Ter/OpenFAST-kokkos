// Replay tower stations and exercise independent support minima.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#define DECLARE(suffix,T) \
extern "C" void ofk_output_clearance_##suffix(int,const int*,const int*,T*,const T*,const T*) noexcept
DECLARE(r4,float);
DECLARE(r8,double);
#undef DECLARE

template<class Real,class Fn>
void replay(const std::string& path,Fn evaluate) {
  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& obj) {
    if (!file.read(reinterpret_cast<char*>(&obj),sizeof(obj))) throw std::runtime_error("short trace");
  };
  const int channels[9]={17,2,4,6,8,10,12,14,16};
  for (int i=0;i<6;++i) {
    std::array<int,4> header;
    std::array<int,9> nodes;
    std::array<Real,32> tower;
    std::array<Real,9> expected;
    read(header);
    read(nodes);
    read(tower);
    read(expected);
    if (header!=std::array<int,4>{1,1+i%2,32,9}) throw std::runtime_error("model or count");
    std::array<Real,19> out;
    out.fill(-9876);
    auto ref=out;
    for (int j=0;j<9;++j) ref[channels[j]]=expected[j];
    const auto saved=tower;
    evaluate(9,nodes.data(),channels,out.data(),tower.data(),nullptr);
    if (std::memcmp(out.data(),ref.data(),sizeof(out)) ||
        std::memcmp(tower.data(),saved.data(),sizeof(tower)))
      throw std::runtime_error("tower gather or guard");
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  std::cout << path << " exact 54\n";
}

template<class Real,class Fn>
void check(Fn evaluate) {
  const int nodes[]={4,1,3,2,4}, channels[]={3,5,1,4,2};
  const Real tower[]={-Real{0},Real{0},-7,8}, support[]={Real{0},-Real{0},2,-3};
  const Real ref[]={-1,-7,-3,-3,-Real{0},Real{0},-1};
  Real out[]={-1,-1,-1,-1,-1,-1,-1};
  evaluate(0,nullptr,nullptr,nullptr,nullptr,nullptr);
  evaluate(5,nodes,channels,out,tower,support);
  if (std::memcmp(out,ref,sizeof(out))) throw std::runtime_error("min or tie sign");
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  check<float>(ofk_output_clearance_r4);
  check<double>(ofk_output_clearance_r8);
  const std::string prefix=std::string(argv[1])+"/capture-",suffix="/pin_trace/mhk/trace.bin";
  replay<float>(prefix+"r4"+suffix,ofk_output_clearance_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(prefix+cfg+suffix,ofk_output_clearance_r8);
}

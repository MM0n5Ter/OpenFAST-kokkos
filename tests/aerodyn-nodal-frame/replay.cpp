// Replay pin frames for all physical blades, including those not requested.
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" void ofk_nodal_frame_r4(int,float,const double*,float*) noexcept;
extern "C" void ofk_nodal_frame_r8(int,double,const double*,double*) noexcept;

template<class Real,class Fn>
void replay(const std::string& path,int blades,Fn frame) {
  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& obj) {
    if (!file.read(reinterpret_cast<char*>(&obj),sizeof(obj))) throw std::runtime_error("short trace");
  };
  const int count=9*blades;
  for (int i=0;i<3;++i) {
    std::array<int,2> header;
    std::array<double,9> hub;
    Real turn;
    read(header);
    read(hub);
    read(turn);
    if (header!=std::array<int,2>{blades,2}) throw std::runtime_error("blade counts");
    std::vector<Real> expected(count),out(count+2,-9876);
    for (Real& v:expected) read(v);
    const auto saved=hub;
    frame(blades,turn,hub.data(),out.data()+1);
    if (out.front()!=-9876 || out.back()!=-9876 ||
        std::memcmp(hub.data(),saved.data(),sizeof(hub)) ||
        std::memcmp(out.data()+1,expected.data(),count*sizeof(Real)))
      throw std::runtime_error("frame, guard or input mismatch");
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  std::cout << path << " exact " << 3*count << '\n';
}

template<class Real,class Fn>
void check(Fn frame) {
  frame(0,Real{0},nullptr,nullptr);
  const double hub[9]={1,0,0,0,1,0,0,0,1};
  Real out[36];
  frame(4,2*std::acos(Real{-1}),hub,out);
  const Real quarter[9]={1,0,0,0,0,-1,0,1,0};
  for (int i=0;i<9;++i)
    if (!(std::abs(quarter[i]-out[9+i])<1.e-6)) throw std::runtime_error("quarter turn");
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  check<float>(ofk_nodal_frame_r4);
  check<double>(ofk_nodal_frame_r8);
  const std::string prefix=std::string(argv[1])+"/active-";
  for (bool fvw : {false,true}) {
    const std::string suffix=fvw ? "/pin_trace/helix/trace.bin" : "/pin_trace/mhk/trace.bin";
    replay<float>(prefix+"r4"+suffix,fvw?3:2,ofk_nodal_frame_r4);
    for (auto cfg : {"r8","omp"})
      replay<double>(prefix+cfg+suffix,fvw?3:2,ofk_nodal_frame_r8);
  }
}

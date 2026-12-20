// Test the extracted Fortran loop and C++ on the same host math library.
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
extern "C" void pin_r4(int,float,const double*,float*,float*);
extern "C" void pin_r8(int,double,const double*,double*,double*);

template<class R,class Oracle,class Fn>
void check(const std::string& path,int n,Oracle pin,Fn frame) {
  std::ifstream file(path,std::ios::binary);
  auto read=[&](auto& x) {
    if (!file.read(reinterpret_cast<char*>(&x),sizeof(x))) throw std::runtime_error("trace");
  };
  int diff=0;
  for (int sample=0;sample<3;++sample) {
    std::array<int,2> header;
    std::array<double,9> hub;
    R turn,trig[3];
    read(header);
    read(hub);
    read(turn);
    if (header!=std::array<int,2>{n,2}) throw std::runtime_error("counts");
    const auto saved=hub;
    std::vector<R> original(9*n),expected(9*n),out(9*n+2,-9876);
    for (R& x:original) read(x);
    pin(n,turn,hub.data(),expected.data(),trig);
    frame(n,turn,hub.data(),out.data()+1);
    if (out.front()!=-9876 || out.back()!=-9876 ||
        std::memcmp(saved.data(),hub.data(),sizeof(hub)) ||
        std::memcmp(expected.data(),out.data()+1,9*n*sizeof(R)))
      throw std::runtime_error("native mismatch");
    for (int i=0;i<9*n;++i) {
      if (!std::memcmp(&original[i],&expected[i],sizeof(R))) continue;
      ++diff;
      std::cout<<path<<' '<<sample<<' '<<i<<' '<<std::hexfloat<<original[i]<<' '<<expected[i]
               <<" next="<<(std::nextafter(original[i],expected[i])==expected[i])<<'\n';
    }
    if (!sample) std::cout<<"psi cos sin "<<std::hexfloat<<trig[0]<<' '<<trig[1]<<' '<<trig[2]<<'\n';
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  std::cout<<path<<" native exact "<<27*n<<" cross-platform differences "<<diff<<'\n';
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  const std::string prefix=std::string(argv[1])+"/active-";
  for (bool fvw : {false,true}) {
    const std::string suffix=fvw ? "/pin_trace/helix/trace.bin" : "/pin_trace/mhk/trace.bin";
    check<float>(prefix+"r4"+suffix,fvw?3:2,pin_r4,ofk_nodal_frame_r4);
    for (auto cfg : {"r8","omp"})
      check<double>(prefix+cfg+suffix,fvw?3:2,pin_r8,ofk_nodal_frame_r8);
  }
}

// Column-major annulus transforms from pinned MHK blade traces.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#define DECLARE(suffix,T) \
extern "C" void ofk_output_induced_##suffix(int,const double*,const T*,const T*, \
                                          const T*,const T*,T*) noexcept
DECLARE(r4,float);
DECLARE(r8,double);
#undef DECLARE

template<class T,class Fn>
void replay(const std::string& path, Fn transform) {
  transform(0,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr);
  // One node, +90 degrees about Z. Row [-6,-5,0] times D gives [5,-6,0].
  const double d[9]={0,-1,0,1,0,0,0,0,1};
  const T x=12,y=-20,a=T(0.5),b=T(0.25);
  T one[3]{};
  transform(1,d,&x,&y,&a,&b,one);
  if (one[0]!=5 || one[1]!=-6 || one[2]!=0) throw std::runtime_error("rotation");

  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& obj) {
    if (!file.read(reinterpret_cast<char*>(&obj),sizeof(obj))) throw std::runtime_error("short trace");
  };
  constexpr int n=32;
  int differences=0;
  for (int i=0;i<6;++i) {
    std::array<std::int32_t,2> header;
    read(header);
    if (header[0]!=1+i%2 || header[1]!=n) throw std::runtime_error("blade order");
    std::array<double,9*n> frame;
    std::array<T,4*n> input;
    std::array<T,3*n> expected;
    std::array<T,3*n+2> guarded;
    read(frame);
    read(input);
    read(expected);
    const auto saved=frame;
    const auto original=input;
    guarded.fill(-9876);
    auto p=input.data(), out=guarded.data()+1;
    transform(n,frame.data(),p,p+n,p+2*n,p+3*n,out);
    if (guarded.front()!=-9876 || guarded.back()!=-9876 ||
        std::memcmp(saved.data(),frame.data(),sizeof(frame)) ||
        std::memcmp(original.data(),p,sizeof(input)) ||
        std::memcmp(out,expected.data(),sizeof(expected)))
      throw std::runtime_error("transform or guard mismatch");
    for (int j=0;j<n;++j) {
      const double u=-double(p[j])*p[2*n+j], v=double(p[n+j])*p[3*n+j];
      for (int k=0;k<3;++k) {
        const auto col=frame.data()+9*j+3*k;
        if (!std::isfinite(out[3*j+k])) throw std::runtime_error("nonfinite");
        differences+=T(u*col[0]+v*col[1])!=out[3*j+k];
      }
    }
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  std::cout << path << " exact " << 18*n << ", widened product differences " << differences << '\n';
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  const std::string prefix=std::string(argv[1])+"/capture-",suffix="/pin_trace/mhk/trace.bin";
  replay<float>(prefix+"r4"+suffix,ofk_output_induced_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(prefix+cfg+suffix,ofk_output_induced_r8);
}

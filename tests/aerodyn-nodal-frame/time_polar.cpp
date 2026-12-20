// Isolated R8 polar frame timings on the same three captured hub inputs.
#include <array>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#endif

extern "C" void pin_r8(int,double,const double*,double*);
extern "C" void ofk_nodal_frame_r8(int,double,const double*,double*) noexcept;
using Frame = decltype(&pin_r8);
using Matrix = std::array<double,63>;
struct Input {
  double hub[9], turn;
  Matrix captured{}, expected{};
};

int main(int argc,char** argv) {
  if (argc!=2) return 2;
#ifdef _WIN32
  DWORD_PTR mask,system_mask;
  if (!GetProcessAffinityMask(GetCurrentProcess(),&mask,&system_mask) ||
      !SetThreadAffinityMask(GetCurrentThread(),mask & -mask))
    throw std::runtime_error("affinity");
  std::cerr<<"CPU mask "<<(mask & -mask)<<'\n';
#endif
  std::ifstream trace(argv[1],std::ios::binary);
  std::array<Input,3> inputs{};
  for (auto& x:inputs) {
    auto read=[&](void* dst,size_t n) {
      if (!trace.read(static_cast<char*>(dst),n)) throw std::runtime_error("short trace");
    };
    int header[2];
    read(header,sizeof header);
    read(x.hub,sizeof x.hub);
    read(&x.turn,sizeof x.turn);
    read(x.captured.data(),27*sizeof(double));
    if (header[0]!=3 || header[1]!=2) throw std::runtime_error("trace counts");
  }
  if (trace.peek()!=EOF) throw std::runtime_error("extra trace data");
  std::cout<<"blades,pair,first,calls,pin_ns,port_ns,port_over_pin\n"<<std::setprecision(12);
  for (int n=1;n<=7;++n) {
    const size_t bytes=9*n*sizeof(double);
    for (auto& x:inputs) {
      Matrix ref{},port{};
      pin_r8(n,x.turn,x.hub,ref.data());
      ofk_nodal_frame_r8(n,x.turn,x.hub,port.data());
      if (std::memcmp(ref.data(),port.data(),bytes) ||
          (n==3 && std::memcmp(ref.data(),x.captured.data(),bytes)))
        throw std::runtime_error("frame mismatch");
      x.expected=ref;
    }
    auto batch=[&](Frame fn,int repeats) {
      std::array<Matrix,3> output{};
      using Clock=std::chrono::steady_clock;
      auto start=Clock::now();
      for (int i=0;i<repeats;++i)
        for (size_t j=0;j<inputs.size();++j)
          fn(n,inputs[j].turn,inputs[j].hub,output[j].data());
      double ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count();
      for (size_t j=0;j<inputs.size();++j)
        if (std::memcmp(output[j].data(),inputs[j].expected.data(),bytes))
          throw std::runtime_error("batch mismatch");
      return ns/(repeats*inputs.size());
    };
    batch(pin_r8,5000);
    batch(ofk_nodal_frame_r8,5000);
    const int repeats=300000/n;
    for (int i=0;i<20;++i) {
      double pin,port;
      if (i%2==0) {
        pin=batch(pin_r8,repeats);
        port=batch(ofk_nodal_frame_r8,repeats);
      } else {
        port=batch(ofk_nodal_frame_r8,repeats);
        pin=batch(pin_r8,repeats);
      }
      if (!(pin>0 && port>0)) throw std::runtime_error("timer");
      std::cout<<n<<','<<i+1<<','<<(i%2 ? "port":"pin")<<','<<repeats*inputs.size()
               <<','<<pin<<','<<port<<','<<port/pin<<'\n';
    }
  }
}

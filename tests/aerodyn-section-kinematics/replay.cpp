// Replay pin records from both selected-output paths with guarded output storage.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#define DECLARE(suffix,T) \
extern "C" void ofk_output_kinematics_##suffix(T,T,T,T,T,T,T,int,T,T,T,T*) noexcept
DECLARE(r4,float);
DECLARE(r8,double);
#undef DECLARE

template<class Real,class Fn>
void replay(const std::string& path,int wake,Fn evaluate) {
  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& obj) {
    if (!file.read(reinterpret_cast<char*>(&obj),sizeof(obj))) throw std::runtime_error("short trace");
  };
  const int count=wake ? 81 : 54;
  for (int i=0;i<count;++i) {
    std::array<std::int32_t,3> header;
    std::array<Real,15> v;
    read(header);
    read(v);
    if (header[0]!=wake || header[1]!=1+(i/9)%(wake ? 3 : 2)) throw std::runtime_error("blade order");
    std::array<Real,7> result;
    result.fill(-9876);
    evaluate(v[0],v[1],v[2],v[3],v[4],v[5],v[6],wake,v[7],v[8],v[9],result.data()+1);
    if (result.front()!=-9876 || result.back()!=-9876 ||
        std::memcmp(result.data()+1,v.data()+10,5*sizeof(Real)))
      throw std::runtime_error("output mismatch");
    for (int j=1;j<=5;++j)
      if (!std::isfinite(result[j])) throw std::runtime_error("nonfinite");
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra records");
  std::cout << path << " exact " << count*5 << '\n';
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  const std::string prefix=std::string(argv[1])+"/capture-";
  for (int wake : {0,1}) {
    const std::string suffix=wake ? "/pin_trace/helix/trace.bin" : "/pin_trace/mhk/trace.bin";
    replay<float>(prefix+"r4"+suffix,wake,ofk_output_kinematics_r4);
    for (auto cfg : {"r8","omp"})
      replay<double>(prefix+cfg+suffix,wake,ofk_output_kinematics_r8);
  }
}

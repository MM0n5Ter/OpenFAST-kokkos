// Replay the HelicalWake output-call records and verify the ReKi boundary.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

extern "C" void ofk_output_hub_wind_r4(const double*,const float*,float*) noexcept;
extern "C" void ofk_output_hub_wind_r8(const double*,const double*,double*) noexcept;
extern "C" float ofk_output_blade_power_r4(const double*,const float*,float) noexcept;
extern "C" double ofk_output_blade_power_r8(const double*,const double*,double) noexcept;

template<class T>
bool same(const T& a, const T& b) { return std::memcmp(&a,&b,sizeof(T))==0; }

template<class Real, class Wind, class Power>
void replay(const std::string& path, Wind wind, Power power) {
  std::ifstream file(path,std::ios::binary);
  auto read = [&](auto& v) {
    if (!file.read(reinterpret_cast<char*>(&v),sizeof(v))) throw std::runtime_error("short trace");
  };
  int delayed=0;
  for (int call=0; call<3; ++call) {
    std::array<double,9> d;
    std::array<Real,3> v,y;
    read(d); read(v); read(y);
    const auto saved_d=d;
    const auto saved_v=v;
    Real guarded[5]={-5,0,0,0,-7};
    wind(d.data(),v.data(),guarded+1);
    if (guarded[0]!=-5 || guarded[4]!=-7 || !same(v,saved_v) ||
        std::memcmp(guarded+1,y.data(),3*sizeof(Real))) throw std::runtime_error("wind mismatch");
    for (int k=1;k<=3;++k) {
      std::int32_t blade;
      std::array<Real,3> m;
      Real w,p;
      read(blade); read(m); read(w); read(p);
      const auto saved_m=m;
      const Real result=power(d.data(),m.data(),w);
      if (blade!=k || !same(m,saved_m) || !same(result,p) || !std::isfinite(p))
        throw std::runtime_error("power mismatch");
      double dot=0;
      for (int j=0;j<3;++j) dot+=d[3*j]*m[j];
      delayed+=!same(static_cast<Real>(w*dot),p);
    }
    if (!same(d,saved_d)) throw std::runtime_error("matrix modified");
  }
  if (file.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra record");
  std::cout<<path<<" exact 18 components, delayed rounding differences "<<delayed<<'\n';
  const double quarter_turn[9]={0,-1,0,1,0,0,0,0,1};
  const Real vector[3]={2,-3,7};
  Real rotated[3];
  wind(quarter_turn,vector,rotated);
  if (rotated[0]!=-3 || rotated[1]!=-2 || rotated[2]!=7 ||
      power(quarter_turn,vector,Real{-2})!=6 ||
      !same(power(quarter_turn,vector,Real{0}),-Real{0}))
    throw std::runtime_error("rotation or signed power");
}

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  const std::string root(argv[1]);
  replay<float>(root+"/capture-r4/pin_trace/trace.bin",ofk_output_hub_wind_r4,ofk_output_blade_power_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(root+"/capture-"+cfg+"/pin_trace/trace.bin",ofk_output_hub_wind_r8,ofk_output_blade_power_r8);
}

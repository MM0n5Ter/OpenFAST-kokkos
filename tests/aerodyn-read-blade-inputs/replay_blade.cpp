// GNU little-endian captures. Reproduce the shim's zero reset after conversion.
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" void ofk_blade_angles_r4(int, float, float*, float*, const float*, int*) noexcept;
extern "C" void ofk_blade_angles_r8(int, double, double*, double*, const double*, int*) noexcept;

template <class T, class Fn>
void replay(const std::string& path, Fn convert) {
  std::ifstream input(path, std::ios::binary);
  auto read = [&](auto* ptr, int n) {
    if (!input.read(reinterpret_cast<char*>(ptr), n*sizeof(*ptr)))
      throw std::runtime_error("incomplete record");
  };
  for (int blade=0; blade<3; ++blade) {
    std::int32_t n, projection, column, flag, status;
    T factor;
    read(&n,1);
    read(&projection,1);
    read(&column,1);
    read(&factor,1);
    if (n!=51 || column>0 || !(factor>0)) throw std::runtime_error("unexpected blade");
    std::vector<T> twist(n+2,-91), angle(n+2,91), offset(n), t(n), a(n);
    read(twist.data()+1,n);
    read(angle.data()+1,n);
    read(offset.data(),n);
    read(t.data(),n);
    read(a.data(),n);
    read(&flag,1);
    read(&status,1);
    const auto saved = offset;
    int straight = -1;
    convert(n,factor,twist.data()+1,angle.data()+1,offset.data(),&straight);
    if (straight!=1 || flag!=1 || status!=0) throw std::runtime_error("flags");
    for (int i=1; i<=n; ++i) angle[i]=T{0};
    if (std::memcmp(offset.data(),saved.data(),n*sizeof(T)) ||
        std::memcmp(t.data(),twist.data()+1,n*sizeof(T)) ||
        std::memcmp(a.data(),angle.data()+1,n*sizeof(T)) ||
        twist.front()!=-91 || twist.back()!=-91 || angle.front()!=91 || angle.back()!=91)
      throw std::runtime_error("angles or guards");
  }
  if (input.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("extra data");
  std::cout << path << " exact 153 stations\n";
}

template <class T, class Fn>
void edges(Fn convert) {
  int straight=-1;
  convert(0,T(0.25),nullptr,nullptr,nullptr,&straight);
  if (straight!=1) throw std::runtime_error("empty predicate");
  for (int n=1; n<=128; ++n) {
    for (int pos=-1; pos<n; ++pos) {
      std::vector<T> twist(n+2,-8), angle(n+2,16), offset(n,-T{0});
      if (pos>=0) offset[pos]=T(1.e-25);
      convert(n,T(0.125),twist.data()+1,angle.data()+1,offset.data(),&straight);
      if (straight!=(pos<0) || twist[0]!=-8 || twist[n+1]!=-8 || angle[0]!=16 || angle[n+1]!=16)
        throw std::runtime_error("offset or guard");
      for (int i=1; i<=n; ++i)
        if (twist[i]!=-1 || angle[i]!=2) throw std::runtime_error("nonstandard factor");
    }
  }
}

int main(int argc, char** argv) {
  if (argc!=2) return 2;
  const std::string root(argv[1]);
  edges<float>(ofk_blade_angles_r4);
  edges<double>(ofk_blade_angles_r8);
  replay<float>(root+"/capture-r4/pin_trace/trace.bin", ofk_blade_angles_r4);
  for (auto cfg : {"r8","omp"})
    replay<double>(root+"/capture-"+cfg+"/pin_trace/trace.bin", ofk_blade_angles_r8);
}

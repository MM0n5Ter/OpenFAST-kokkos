// SPDX-License-Identifier: Apache-2.0
#ifndef OPENFAST_AA_FORTRAN_ARRAY_HPP
#define OPENFAST_AA_FORTRAN_ARRAY_HPP
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>
namespace openfast::aeroacoustics {
template<size_t N> struct FixedString {
 std::array<char,N> bytes;
 FixedString() {bytes.fill(' ');}
 FixedString(const std::string& value) {operator=(value);}
 FixedString& operator=(const std::string& value) {
  bytes.fill(' ');std::copy_n(value.data(),std::min(N,value.size()),bytes.data());return *this;
 }
 std::string str() const {
  size_t n=N;while(n&&(bytes[n-1]==' '||bytes[n-1]=='\0'))--n;return std::string(bytes.data(),n);
 }
};
template<class T,size_t Rank> struct FortranArray {
 std::array<int64_t,Rank> shape{},lower{};
 std::vector<T> values;
 bool allocated=false;
 FortranArray() {lower.fill(1);}
 void allocate(const std::array<int64_t,Rank>& dimensions,const std::array<int64_t,Rank>& bounds) {
  size_t n=1;for(auto size:dimensions) {
   if(size<0||size_t(size)>std::numeric_limits<size_t>::max()/sizeof(T)/std::max(size_t(1),n))
    throw std::invalid_argument("Invalid Fortran array extent");
   n*=size_t(size);
  }
  shape=dimensions;lower=bounds;
  for(size_t axis=0;axis<Rank;++axis)if(shape[axis]==0)lower[axis]=1;
  values.assign(n,T{});allocated=true;
 }
 void allocate(const std::array<int64_t,Rank>& dimensions) {std::array<int64_t,Rank> bounds;bounds.fill(1);allocate(dimensions,bounds);}
 template<class... D> void resize(D... d) {static_assert(sizeof...(D)==Rank);allocate({int64_t(d)...});}
 void reset() {values.clear();values.shrink_to_fit();shape.fill(0);lower.fill(1);allocated=false;}
 size_t size() const {return values.size();}
 T* data() {return values.data();}const T* data() const {return values.data();}
 void fill(const T& value) {std::fill(values.begin(),values.end(),value);}
 template<class... I> size_t offset(I... i) const {
  static_assert(sizeof...(I)==Rank);std::array<int64_t,Rank> indices{int64_t(i)...};size_t stride=1,result=0;
  if(!allocated) throw std::out_of_range("Unallocated Fortran array");
  for(size_t axis=0;axis<Rank;++axis) {
   if(indices[axis]<lower[axis]||indices[axis]-lower[axis]>=shape[axis])throw std::out_of_range("Fortran array index");
   result+=size_t(indices[axis]-lower[axis])*stride;stride*=size_t(shape[axis]);
  }return result;
 }
 template<class... I> T& operator()(I... i) {return values[offset(i...)];}
 template<class... I> const T& operator()(I... i) const {return values[offset(i...)];}
};
template<class T> void copy_registry_value(const T& src,T& dst) {dst=src;}
template<class T,size_t R> void copy_registry_value(const FortranArray<T,R>& src,FortranArray<T,R>& dst) {
 if(!src.allocated)return;
 if(!dst.allocated||dst.shape!=src.shape)dst=src;
 else for(size_t i=0;i<src.size();++i)copy_registry_value(src.values[i],dst.values[i]);
}
} // namespace openfast::aeroacoustics
#endif

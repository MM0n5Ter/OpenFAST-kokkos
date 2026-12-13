// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <initializer_list>
#include <stdexcept>
#include <vector>
namespace openfast::aerodyn::setup {
// Scalars do not allocate. Arrays retain contiguous storage and column order.
class NumericBuffer {
 double small_=0.;std::size_t count_=0;std::vector<double> large_;
public:
 NumericBuffer()=default;
 NumericBuffer(std::initializer_list<double> values){resize(values.size());std::copy(values.begin(),values.end(),begin());}
 NumericBuffer(const NumericBuffer&)=default;
 NumericBuffer& operator=(const NumericBuffer&)=default;
 NumericBuffer(NumericBuffer&& other)noexcept:small_(other.small_),count_(other.count_),large_(std::move(other.large_)){other.count_=0;}
 NumericBuffer& operator=(NumericBuffer&& other)noexcept{if(this!=&other){small_=other.small_;count_=other.count_;large_=std::move(other.large_);other.count_=0;}return *this;}
 std::size_t size()const noexcept{return count_;}
 bool empty()const noexcept{return !count_;}
 double* begin()noexcept{return count_>1?large_.data():&small_;}
 const double* begin()const noexcept{return count_>1?large_.data():&small_;}
 double* end()noexcept{return begin()+count_;}
 const double* end()const noexcept{return begin()+count_;}
 double& operator[](std::size_t i)noexcept{return begin()[i];}
 const double& operator[](std::size_t i)const noexcept{return begin()[i];}
 double& at(std::size_t i){if(i>=count_)throw std::out_of_range("Numeric value index");return (*this)[i];}
 const double& at(std::size_t i)const{if(i>=count_)throw std::out_of_range("Numeric value index");return (*this)[i];}
 void clear()noexcept{large_.clear();count_=0;}
 void resize(std::size_t size){
  if(size<=1){double first=count_?(*this)[0]:0.;large_.clear();small_=first;}
  else if(count_<=1){double first=small_;auto old=count_;large_.resize(size);if(old)large_[0]=first;}
  else large_.resize(size);
  count_=size;
 }
 void assign(std::size_t n,double value){resize(n);std::fill(begin(),end(),value);}
 void insert(double* position,const double* first,const double* last){
  if(position!=end())throw std::runtime_error("Numeric append position");
  auto previous=count_;auto n=std::size_t(last-first);resize(count_+n);std::copy(first,last,begin()+previous);
 }
 friend bool operator==(const NumericBuffer&a,const std::vector<double>& b){return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin());}
};
}

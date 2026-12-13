// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <iomanip>
#include <limits>
#include <ostream>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" int aa_host_format(const char*,double,char*,size_t);
extern "C" int aa_host_format_row(const char*,int32_t,const double*,char*,size_t,size_t*);

namespace openfast::aeroacoustics {
class DriverTextFormatter {
 std::string format_;
 size_t width_=0;
 std::vector<char> buffer_;
public:
 explicit DriverTextFormatter(std::string format):format_(std::move(format)) {
  if(format_.empty())return;
  // Absolute-position controls, literals, zero widths, and compound formats
  // keep the scalar service's semantics. G uses its full declared width.
  static const std::regex single("^ *(?:[+-]?[0-9]+P *,? *)?(?:E[NS]?|[FGED])([1-9][0-9]*)\\.[0-9]+(?:E[0-9]+)? *$",std::regex::icase);
  std::smatch match;
  if(std::regex_match(format_,match,single)) {
   auto width=std::stoull(match[1].str());
   if(width<65536)width_=size_t(width);
  }
 }
 bool uses_row_format()const{return width_!=0;}
 void write(std::ostream& out,double time,const std::vector<double>& values) {
  out<<std::fixed<<std::setprecision(4)<<std::setw(15)<<time;
  if(width_&&values.size()<=size_t(INT32_MAX)) {
   if(values.size()>(std::numeric_limits<size_t>::max()-1)/(width_+1))
    throw std::length_error("Driver output row is too large");
   buffer_.resize(values.size()*(width_+1)+1);size_t written=0;
   if(aa_host_format_row(format_.c_str(),int32_t(values.size()),values.data(),buffer_.data(),buffer_.size(),&written)!=0)
    throw std::runtime_error("Invalid driver output format");
   out.write(buffer_.data(),std::streamsize(written));
  } else {
   buffer_.resize(65536);
   for(double value:values) {
    if(aa_host_format(format_.c_str(),value,buffer_.data(),buffer_.size())!=0)
     throw std::runtime_error("Invalid driver output format");
    out<<'\t'<<buffer_.data();
   }
  }
  out<<'\n';
 }
};
} // namespace openfast::aeroacoustics

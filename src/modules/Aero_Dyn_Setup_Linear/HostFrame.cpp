// SPDX-License-Identifier: Apache-2.0
#include "HostFrame.hpp"
#include "Profile.hpp"
#include <ISO_Fortran_binding.h>
#include <cstdio>
#include <cstring>
#include <array>
#include <atomic>
#include <cstdlib>
#include <fstream>

namespace openfast::aerodyn::setup {
static thread_local int observe_id=-1,observe_op=-1;
void observe_store(std::int32_t id,std::int32_t op){observe_id=id;observe_op=op;}
static void observe_descriptor(int id,int op,const CFI_cdesc_t* descriptor);
static std::vector<std::int64_t> common_shape(const Value&a,const Value&b) {
 if(a.shape.empty())return b.shape;if(b.shape.empty())return a.shape;
 if(a.shape!=b.shape)throw std::runtime_error("Nonconformable array operands");return a.shape;
}
Value binary(const Value&a,const Value&b,const std::string&op) {
 ProfileScope profile(2);
 Value out;out.shape=common_shape(a,b);auto count=a.shape.empty()?b.size():a.size();
 if(a.shape.empty()&&b.shape.empty())count=1;
 const bool relation=op=="=="||op=="!="||op=="<"||op==">"||op=="<="||op==">="||op=="eqv"||op=="neqv";
 if(op=="//") {out.kind=Kind::character;out.strings.resize(count);out.numbers.clear();}
 else {
  out.kind=relation?Kind::logical:(a.kind==Kind::real||b.kind==Kind::real?Kind::real:Kind::integer);
  out.numbers.resize(count);
 }
 for(std::size_t i=0;i<count;++i) {
  auto ai=a.shape.empty()?0:i,bi=b.shape.empty()?0:i;
  if(a.kind==Kind::character||b.kind==Kind::character) {
   if(a.kind!=b.kind)throw std::runtime_error("Character/numeric operand mismatch");
   auto x=a.strings.at(ai),y=b.strings.at(bi);
   if(op=="//"){out.strings[i]=x+y;continue;}
   auto length=std::max(x.size(),y.size());x.resize(length,' ');y.resize(length,' ');
   if(op=="==")out.numbers[i]=x==y;else if(op=="!=")out.numbers[i]=x!=y;
   else if(op=="<")out.numbers[i]=x<y;else if(op==">")out.numbers[i]=x>y;
   else if(op=="<=")out.numbers[i]=x<=y;else if(op==">=")out.numbers[i]=x>=y;
   else throw std::runtime_error("Unsupported character operation: "+op);
   continue;
  }
  double x=a.numbers.at(ai),y=b.numbers.at(bi),z;
  if(op=="+")z=x+y;else if(op=="-")z=x-y;else if(op=="*")z=x*y;
  else if(op=="/"){z=x/y;if(out.kind==Kind::integer)z=std::trunc(z);}
  else if(op=="**"){z=b.kind==Kind::integer&&y==2.?x*x:std::pow(x,y);if(out.kind==Kind::integer)z=std::trunc(z);}
  else if(op=="==")z=x==y;else if(op=="!=")z=x!=y;
  else if(op=="<")z=x<y;else if(op==">")z=x>y;else if(op=="<=")z=x<=y;else if(op==">=")z=x>=y;
  else if(op=="eqv")z=(x!=0)==(y!=0);else if(op=="neqv")z=(x!=0)!=(y!=0);
  else throw std::runtime_error("Unsupported binary operation: "+op);
  out.numbers[i]=z;
 }
 return out;
}
Value unary(const Value&a,const std::string&op) {
 auto out=a;
 for(auto& x:out.numbers){if(op=="-")x=-x;else if(op=="not")x=x==0.;else if(op!="+")throw std::runtime_error("Unknown unary operation");}
 if(op=="not")out.kind=Kind::logical;return out;
}
Value concatenate(const std::vector<Value>& values) {
 Value out;out.numbers.clear();out.strings.clear();out.kind=values.empty()?Kind::integer:values.front().kind;
 for(const auto& value:values) {
  if(value.kind==Kind::character)out.strings.insert(out.strings.end(),value.strings.begin(),value.strings.end());
  else {out.numbers.insert(out.numbers.end(),value.numbers.begin(),value.numbers.end());if(value.kind==Kind::real)out.kind=Kind::real;}
 }
 out.shape={std::int64_t(out.size())};return out;
}
static std::size_t trimmed_length(const std::string& value) {
 const auto last=value.find_last_not_of(' ');
 return last==std::string::npos ? 0 : last+1;
}

Value intrinsic(const std::string& name,const std::vector<Value>& a) {
 ProfileScope profile(3);
 if(a.empty())throw std::runtime_error("Intrinsic without arguments: "+name);
 if(name=="trim") {
  auto out=a[0];
  for(auto& s:out.strings) s.resize(trimmed_length(s));
  return out;
 }
 if(name=="len_trim") return v(std::int64_t(trimmed_length(a[0].strings.at(0))));
 if(name=="index") {const auto& s=a[0].strings.at(0);const auto& needle=a[1].strings.at(0);auto p=a.size()>2&&bool(a[2])?s.rfind(needle):s.find(needle);return v(std::int64_t(p==std::string::npos?0:p+1));}
 if(name=="sum"||name=="minval"||name=="maxval"||name=="all"||name=="any") {
  if(a.size()!=1)throw std::runtime_error("Reduction with unsupported dimension/mask");
  const auto& x=a[0].numbers;double result=0.;
  if(name=="sum")for(double n:x)result+=n;
  else if(name=="all")result=std::all_of(x.begin(),x.end(),[](double n){return n!=0.;});
  else if(name=="any")result=std::any_of(x.begin(),x.end(),[](double n){return n!=0.;});
  else {if(x.empty())throw std::runtime_error("Empty min/max reduction");result=name=="minval"?*std::min_element(x.begin(),x.end()):*std::max_element(x.begin(),x.end());}
  auto out=v(result);out.kind=name=="all"||name=="any"?Kind::logical:a[0].kind;return out;
 }
 if(name=="dot_product") {if(a[0].shape!=a[1].shape)throw std::runtime_error("Dot-product shape");double x=0;for(std::size_t i=0;i<a[0].size();++i)x+=a[0].numbers[i]*a[1].numbers[i];return v(x);}
 if(name=="matmul") {
  const auto& x=a[0];const auto& y=a[1];auto xr=x.shape.size(),yr=y.shape.size();
  if(!((xr==1&&yr==2)||(xr==2&&yr==1)||(xr==2&&yr==2)))throw std::runtime_error("MATMUL ranks");
  auto rows=xr==1?1:x.shape[0],inner=xr==1?x.shape[0]:x.shape[1],columns=yr==1?1:y.shape[1];
  if(inner!=y.shape[0])throw std::runtime_error("MATMUL extents");
  Value out;out.kind=Kind::real;out.shape=xr==1?std::vector<std::int64_t>{columns}:(yr==1?std::vector<std::int64_t>{rows}:std::vector<std::int64_t>{rows,columns});out.numbers.assign(rows*columns,0.);
  // Match the configured original: Debug vector/matrix uses a fused runtime
  // kernel; GNU Fortran Release inlines the expression with contraction off.
  for(std::int64_t j=0;j<columns;++j)for(std::int64_t i=0;i<rows;++i)for(std::int64_t k=0;k<inner;++k) {
   #ifndef J2_OPTIMIZED_REFERENCE
   if(xr==1)out.numbers[i+rows*j]=std::fma(x.numbers[i+rows*k],y.numbers[k+inner*j],out.numbers[i+rows*j]);
   else
#endif
   out.numbers[i+rows*j]+=x.numbers[i+rows*k]*y.numbers[k+inner*j];
  }
  return out;
 }
 if(name=="transpose") {const auto& x=a[0];if(x.shape.size()!=2)throw std::runtime_error("TRANSPOSE rank");auto out=x;std::swap(out.shape[0],out.shape[1]);for(std::int64_t j=0;j<x.shape[1];++j)for(std::int64_t i=0;i<x.shape[0];++i)out.numbers[j+x.shape[1]*i]=x.numbers[i+x.shape[0]*j];return out;}
 if(name=="max" || name=="min") {
  Value out=a[0];
  for(std::size_t k=1; k<a.size(); ++k) {
   const Value& next=a[k];
   const bool broadcast=out.shape.empty();
   const double scalar=broadcast ? out.numbers.at(0) : 0.;
   const auto count=broadcast ? next.size() : out.size();
   out.shape=common_shape(out,next);
   out.numbers.resize(count);
   for(std::size_t i=0; i<count; ++i) {
    const double left=broadcast ? scalar : out.numbers[i];
    const double right=next.numbers[next.shape.empty()?0:i];
    out.numbers[i]=name=="max" ? std::max(left,right) : std::min(left,right);
   }
  }
  return out;
 }
 if(name=="ior")return v(a[0].integer()|a[1].integer());
 auto out=a[0];
 for(std::size_t i=0;i<out.size();++i) {auto& x=out.numbers[i];
  if(name=="sqrt")x=std::sqrt(x);else if(name=="abs")x=std::abs(x);else if(name=="sin")x=std::sin(x);
  else if(name=="atan2")x=std::atan2(x,a[1].numbers[a[1].shape.empty()?0:i]);
  else if(name=="real"){out.kind=Kind::real;}
  else throw std::runtime_error("Unsupported intrinsic: "+name);
 }
 return out;
}
// All bridge arguments have known shape. GNU Fortran 11 can pass a negative
// extent for an empty allocated dimension (e.g. 1:-1). Fortran SIZE is zero.
static std::size_t extent(const CFI_cdesc_t* descriptor,int axis) {
 const auto length=descriptor->dim[axis].extent;
 return length>0 ? static_cast<std::size_t>(length) : 0;
}
static std::size_t count(const CFI_cdesc_t*d) {
 std::size_t n=1;
 for(int axis=0;axis<d->rank;++axis)n*=extent(d,axis);
 return n;
}
static char* element(const CFI_cdesc_t*d,std::size_t index) {auto p=static_cast<char*>(d->base_addr);for(int j=0;j<d->rank;++j){auto extent=std::size_t(d->dim[j].extent);p+=(index%extent)*d->dim[j].sm;index/=extent;}return p;}
} // namespace openfast::aerodyn::setup

extern "C" void ofk_j2_capture(void* destination,const CFI_cdesc_t* d) {
 using namespace openfast::aerodyn::setup;ProfileScope profile(0);if(profiling())profile_record(d->rank==0?4:5,0.);auto& out=*static_cast<Value*>(destination);
 try {
  auto type=d->type&CFI_type_mask;out.shape.clear();for(int j=0;j<d->rank;++j)out.shape.push_back(extent(d,j));
  auto n=count(d);out.numbers.clear();out.strings.clear();
  if(type==CFI_type_Character){out.kind=Kind::character;for(std::size_t i=0;i<n;++i)out.strings.emplace_back(element(d,i),d->elem_len);return;}
  out.kind=type==CFI_type_Real?Kind::real:(type==CFI_type_Logical?Kind::logical:Kind::integer);out.numbers.resize(n);
  for(std::size_t i=0;i<n;++i){auto p=element(d,i);
   if(type==CFI_type_Real&&d->elem_len==8){double x;std::memcpy(&x,p,8);out.numbers[i]=x;}
   else if(type==CFI_type_Real&&d->elem_len==4){float x;std::memcpy(&x,p,4);out.numbers[i]=x;}
   else if((type==CFI_type_Integer||type==CFI_type_Logical)&&d->elem_len==4){int32_t x;std::memcpy(&x,p,4);out.numbers[i]=x;}
   else if((type==CFI_type_Integer||type==CFI_type_Logical)&&d->elem_len==8){int64_t x;std::memcpy(&x,p,8);out.numbers[i]=double(x);}
   else throw std::runtime_error("Unsupported descriptor type/kind "+std::to_string(d->type));
  }
 }catch(const std::exception& e){out.error=e.what();}
}
extern "C" void ofk_j2_publish(const void* source,CFI_cdesc_t* d) {
 using namespace openfast::aerodyn::setup;ProfileScope profile(1);const auto& value=*static_cast<const Value*>(source);
 auto n=count(d);if(!value.shape.empty()&&n!=value.size()){std::fprintf(stderr,"Job 2 store shape mismatch\n");std::abort();}
 auto type=d->type&CFI_type_mask;
 for(std::size_t i=0;i<n;++i){auto p=element(d,i);auto index=value.shape.empty()?0:i;
  if(type==CFI_type_Character){const auto& s=value.strings.at(index);std::memset(p,' ',d->elem_len);std::memcpy(p,s.data(),std::min(s.size(),d->elem_len));continue;}
  auto number=value.numbers.at(index);
  if(type==CFI_type_Real&&d->elem_len==8){double x=number;std::memcpy(p,&x,8);}
  else if(type==CFI_type_Real&&d->elem_len==4){float x=float(number);std::memcpy(p,&x,4);}
  else if(d->elem_len==4){int32_t x=int32_t(number);std::memcpy(p,&x,4);}
  else if(d->elem_len==8){int64_t x=int64_t(number);std::memcpy(p,&x,8);}
  else {std::fprintf(stderr,"Unsupported Job 2 store kind\n");std::abort();}
 }
 observe_descriptor(observe_id,observe_op,d);
}
namespace openfast::aerodyn::setup {
static void observe_descriptor(int id,int op,const CFI_cdesc_t*d) {
 static const char* path=std::getenv("AD_JOB2_OBSERVE");if(!path||id<0||(d->type&CFI_type_mask)!=CFI_type_Real)return;
 static std::ofstream stream(path);static std::size_t rows=0;if(rows++>=10000)return;
 Value value;ofk_j2_capture(&value,d);stream<<id<<' '<<op<<' '<<value.size();stream<<std::hexfloat;
 for(auto x:value.numbers)stream<<' '<<x;stream<<'\n';stream.flush();
}
}
extern "C" void ofk_j2_observe(int32_t id,int32_t op,const CFI_cdesc_t*d) {openfast::aerodyn::setup::observe_descriptor(id,op,d);}
extern "C" void ofk_j2_value_info(const void* source,int32_t* rank,int64_t* dims,int64_t* length) {
 using namespace openfast::aerodyn::setup;const auto& value=*static_cast<const Value*>(source);*rank=int32_t(value.shape.size());
 for(std::size_t i=0;i<value.shape.size();++i)dims[i]=value.shape[i];*length=0;
 for(const auto& s:value.strings)*length=std::max(*length,std::int64_t(s.size()));
}
extern "C" int32_t ofk_j2_execute(int32_t id,openfast::aerodyn::setup::Dispatch dispatch) {
 static std::array<std::atomic<std::uint64_t>,128> counts{};
 static bool registered=[](){std::atexit([](){const char* path=std::getenv("AD_JOB2_TRACE");if(!path)return;
  std::ofstream out(path);out<<"{\n";bool first=true;
  for(int i=0;i<128;++i){auto n=counts[i].load();if(n){if(!first)out<<",\n";first=false;out<<"  \""<<openfast::aerodyn::setup::procedure_name(i)<<"\": "<<n;}}out<<"\n}\n";
 });return true;}();
 (void)registered;if(id<0||id>=128)return 4;static const bool tracing=std::getenv("AD_JOB2_TRACE")!=nullptr;if(tracing)counts[id].fetch_add(1,std::memory_order_relaxed);
 try {openfast::aerodyn::setup::Frame frame{dispatch,id};openfast::aerodyn::setup::execute(id,frame);return 0;}
 catch(const std::exception&e){std::fprintf(stderr,"Job 2 C++ routine %d: %s\n",int(id),e.what());return 4;}
}

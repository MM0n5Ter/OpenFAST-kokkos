// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include "NumericBuffer.hpp"
#include <cmath>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>

namespace openfast::aerodyn::setup {
enum class Kind { integer,real,logical,character };
struct Value {
 Kind kind=Kind::integer;
 std::vector<std::int64_t> shape;
 NumericBuffer numbers;
 std::vector<std::string> strings;
 std::string error;
 Value():numbers{0}{}
 Value(double x):kind(Kind::real),numbers{x}{}
 Value(std::int64_t x):kind(Kind::integer),numbers{double(x)}{}
 Value(bool x):kind(Kind::logical),numbers{x?1.:0.}{}
 Value(std::string x):kind(Kind::character),strings{std::move(x)}{}
 std::size_t size()const{return kind==Kind::character?strings.size():numbers.size();}
 double scalar()const {if(size()!=1)throw std::runtime_error("Expected scalar value");return numbers.at(0);}
 std::int64_t integer()const{return std::int64_t(scalar());}
 explicit operator bool()const{return scalar()!=0.;}
};
inline Value v(double x){return Value(x);}
inline Value v(std::int64_t x){return Value(x);}
inline Value v(bool x){return Value(x);}
inline Value text(const std::string& x){return Value(x);}
Value binary(const Value&,const Value&,const std::string&);
Value unary(const Value&,const std::string&);
Value intrinsic(const std::string&,const std::vector<Value>&);
Value concatenate(const std::vector<Value>&);
// Specialize the common scalar case; arrays and padded characters retain
// the shared checked runtime. IEEE operation order and integer truncation stay
// identical to the generic implementation.
template<char Operation> inline Value arithmetic(const Value&a,const Value&b) {
 if(a.shape.empty()&&b.shape.empty()&&a.kind!=Kind::character&&b.kind!=Kind::character) {
  const double x=a.scalar(),y=b.scalar();double z;
  if constexpr(Operation=='+')z=x+y;
  else if constexpr(Operation=='-')z=x-y;
  else if constexpr(Operation=='*')z=x*y;
  else z=x/y;
  const Kind kind=a.kind==Kind::real||b.kind==Kind::real?Kind::real:Kind::integer;
  if constexpr(Operation=='/')if(kind==Kind::integer)z=std::trunc(z);
  Value result(z);result.kind=kind;return result;
 }
 return binary(a,b,std::string(1,Operation));
}
enum class Relation {eq,ne,lt,le,gt,ge};
inline Value compare(const Value&a,const Value&b,Relation relation) {
 if(a.shape.empty()&&b.shape.empty()&&a.kind!=Kind::character&&b.kind!=Kind::character) {
  const double x=a.scalar(),y=b.scalar();
  switch(relation){case Relation::eq:return v(x==y);case Relation::ne:return v(x!=y);
   case Relation::lt:return v(x<y);case Relation::le:return v(x<=y);
   case Relation::gt:return v(x>y);case Relation::ge:return v(x>=y);}
 }
 static const char* labels[]={"==","!=","<","<=",">",">="};
 return binary(a,b,labels[static_cast<unsigned>(relation)]);
}
inline Value operator+(const Value&a,const Value&b){return arithmetic<'+'>(a,b);}
inline Value operator-(const Value&a,const Value&b){return arithmetic<'-'>(a,b);}
inline Value operator*(const Value&a,const Value&b){return arithmetic<'*'>(a,b);}
inline Value operator/(const Value&a,const Value&b){return arithmetic<'/'>(a,b);}
inline Value operator-(const Value&a){return unary(a,"-");}
using Dispatch=void(*)(std::int32_t,void*);
void observe_store(std::int32_t,std::int32_t);
inline bool observing(){static const bool enabled=std::getenv("AD_JOB2_OBSERVE")!=nullptr;return enabled;}
struct Frame {
 Dispatch dispatch;
 std::int32_t id=0;
 void debug(const char* action,std::int32_t op)const {static const bool enabled=std::getenv("AD_JOB2_DEBUG")!=nullptr;if(enabled)std::fprintf(stderr,"Job2 %d %s %d\n",int(id),action,int(op));}
 Value get(std::int32_t op)const {debug("get",op);Value value;dispatch(op,&value);if(!value.error.empty())throw std::runtime_error(value.error);return value;}
 void set(std::int32_t op,const Value& value)const {debug("set",op);if(observing())observe_store(id,op);dispatch(op,const_cast<Value*>(&value));if(observing())observe_store(-1,-1);}
 void service(std::int32_t op)const {debug("service",op);dispatch(op,nullptr);}
};
void execute(std::int32_t,Frame&);
const char* procedure_name(std::int32_t);
} // namespace openfast::aerodyn::setup

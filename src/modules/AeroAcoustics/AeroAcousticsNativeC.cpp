// SPDX-License-Identifier: Apache-2.0
#include "AeroAcousticsNativeC.h"
#include "AeroAcousticsNative.hpp"
#include "AeroAcousticsVariables.hpp"
#include "TipNoiseC.h"
#include <cstdio>
#include <cstdlib>
#include <mutex>
namespace {
using namespace openfast::aeroacoustics;
struct Context {NativeState state;AA_BladePropsType blade;std::vector<AirfoilMetadata> af;std::vector<uint8_t> packed;};
void require(bool condition,const char* message) {if(!condition)throw std::invalid_argument(message);}
int result(int code,const char* text,char* message,size_t capacity) {if(message&&capacity)std::snprintf(message,capacity,"%s",text);return code;}
template<class F> int guarded(char* message,size_t capacity,F function) {
 if(!message&&capacity)return 4;try{function();return result(0,"",message,capacity);}
 catch(const std::exception& error){return result(4,error.what(),message,capacity);}catch(...){return result(4,"Unknown native AeroAcoustics failure",message,capacity);}
}
template<class F> void object(Context& c,int type,F function) {
 switch(type) {
 case 1:function(c.blade);break;case 2:function(c.state.init);break;case 3:function(c.state.initout);break;
 case 4:function(c.state.input_file);break;case 5:function(c.state.xd);break;case 6:function(c.state.other);break;
 case 7:function(c.state.m);break;case 8:function(c.state.p);break;case 9:function(c.state.u);break;
 case 10:function(c.state.y);break;default:throw std::invalid_argument("Unknown native Registry type");
 }
}
template<class T> void describe(T& value,AA_NativeField& field) {
 field.data=&value;field.rank=0;field.allocated=1;field.element_bytes=sizeof(T);field.bytes=sizeof(T);
}
template<class T,size_t R> void describe(FortranArray<T,R>& value,AA_NativeField& field) {
 field.data=value.data();field.rank=R;field.allocated=value.allocated;field.element_bytes=sizeof(T);field.bytes=int64_t(value.size()*sizeof(T));
 for(size_t i=0;i<R;++i){field.shape[i]=value.shape[i];field.lower[i]=value.lower[i];}
}
template<class T> void import(T& value,const AA_NativeField& field) {
 require(field.rank==0&&field.allocated&&field.data&&field.bytes==sizeof(T)&&field.element_bytes==sizeof(T),"Invalid scalar descriptor");
 std::memcpy(&value,field.data,sizeof(T));
}
template<class T,size_t R> void import(FortranArray<T,R>& value,const AA_NativeField& field) {
 require(field.rank==R&&field.element_bytes==sizeof(T),"Invalid array descriptor kind/rank");
 if(!field.allocated){value.reset();return;}
 std::array<int64_t,R> shape,lower;size_t n=1;
 for(size_t i=0;i<R;++i){require(field.shape[i]>=0&&size_t(field.shape[i])<=100000000/std::max(size_t(1),n),"Array descriptor extent overflow");shape[i]=field.shape[i];lower[i]=field.lower[i];n*=size_t(shape[i]);}
 require(field.bytes==int64_t(n*sizeof(T))&&(!n||field.data),"Array descriptor length mismatch");value.allocate(shape,lower);
 if(n)std::memcpy(value.data(),field.data,n*sizeof(T));
}
void runtime() {
 static std::once_flag hook;
 char message[256];int code=aa_tipnois_runtime_initialize(message,sizeof(message));require(code==0,message);
 std::call_once(hook,[]{std::atexit([]{char message[256];aa_tipnois_runtime_finalize(message,sizeof(message));});});
}
}
namespace openfast::aeroacoustics {
NativeState& native_state(void* context) {if(!context)throw std::invalid_argument("Null native context");return static_cast<Context*>(context)->state;}
const std::vector<AirfoilMetadata>& native_airfoils(void* context) {if(!context)throw std::invalid_argument("Null native context");return static_cast<Context*>(context)->af;}
}
extern "C" void* aa_native_create() {try{return new Context;}catch(...){return nullptr;}}
extern "C" void aa_native_release(void* context) {delete static_cast<Context*>(context);}
extern "C" int aa_native_import(void* context,int32_t type,const AA_NativeField* field,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(context&&field,"Null import argument");require(std::memchr(field->name,0,sizeof(field->name)),"Unterminated field name");bool found=false;
  object(*static_cast<Context*>(context),type,[&](auto& value){value.visit([&](const char* name,auto& item){if(std::strcmp(name,field->name)==0){import(item,*field);found=true;}});});require(found,"Unknown Registry field");});
}
extern "C" int aa_native_field(void* context,int32_t type,const char* name,AA_NativeField* field,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(context&&name&&field,"Null export argument");bool found=false;*field={};
  object(*static_cast<Context*>(context),type,[&](auto& value){value.visit([&](const char* key,auto& item){if(std::strcmp(key,name)==0){describe(item,*field);std::snprintf(field->name,sizeof(field->name),"%s",key);found=true;}});});require(found,"Unknown Registry field");});
}
extern "C" int aa_native_copy(void* source,void* destination,int32_t type,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(source&&destination,"Null copy context");auto& dst=*static_cast<Context*>(destination);
  object(*static_cast<Context*>(source),type,[&](const auto& src){using T=std::decay_t<decltype(src)>;object(dst,type,[&](auto& value){if constexpr(std::is_same_v<T,std::decay_t<decltype(value)>>)value.copy_from(src);});});});
}
extern "C" int aa_native_destroy(void* context,int32_t type,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(context,"Null destroy context");object(*static_cast<Context*>(context),type,[](auto& value){value.destroy();});});
}
extern "C" int aa_native_pack(void* context,int32_t type,void** bytes,int64_t* length,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(context&&bytes&&length,"Null pack argument");auto& c=*static_cast<Context*>(context);ArchiveWriter out;out.value(uint32_t(type));out.value(AA_REGISTRY_FINGERPRINT);
  object(c,type,[&](const auto& value){out.value(value);});c.packed=std::move(out.bytes);*bytes=c.packed.data();*length=int64_t(c.packed.size());});
}
extern "C" int aa_native_unpack(void* context,int32_t type,const void* bytes,int64_t length,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(context&&bytes&&length>=12&&length<1000000000,"Invalid unpack argument");auto ptr=static_cast<const uint8_t*>(bytes);
  std::vector<uint8_t> input(ptr,ptr+length);ArchiveReader in{input};uint32_t tag;uint64_t schema;in.value(tag);in.value(schema);
  require(tag==uint32_t(type)&&schema==AA_REGISTRY_FINGERPRINT,"Packed Registry type/schema mismatch");
  std::vector<uint8_t> payload(input.begin()+12,input.end());object(*static_cast<Context*>(context),type,[&](auto& value){unpack(payload,value);});});
}
extern "C" int aa_native_airfoil(void* context,int32_t index,int32_t tables,int32_t coordinate_count,int32_t count,
 const double* x,const double* y,double stall,const char* bl_file,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(context&&index>=1&&index<=10000&&count>=0&&count<=1000000&&(!count||(x&&y))&&bl_file,"Invalid airfoil metadata");
  auto& af=static_cast<Context*>(context)->af;if(af.size()<size_t(index))af.resize(index);auto& a=af[index-1];
  require(coordinate_count>=0&&(coordinate_count==0||count>0),"Invalid airfoil coordinate count");
  a.tables=tables;a.coordinate_count=coordinate_count;a.stall_radians=stall;a.bl_file=bl_file;
  if(count){a.x.assign(x,x+count);a.y.assign(y,y+count);}else{a.x.clear();a.y.clear();}
 });
}
extern "C" int aa_native_run(void* context,int32_t operation,double time,int32_t step,double interval,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(context,"Null module context");runtime();auto& c=*static_cast<Context*>(context);
  switch(operation){case 1:AA_Init(c.state,c.af,interval);break;case 2:AA_CalcOutput(c.state,time);break;
   case 3:AA_UpdateStates(c.state,time,step);break;case 4:AA_End(c.state);break;case 5:AA_CalcOutput(c.state,time,false);break;
   default:throw std::invalid_argument("Unknown module operation");}
 });
}
extern "C" int aa_native_variable(void* context,int32_t output,int32_t unpacking,const AA_NativeVariable* variable,
 double* values,int64_t count,char* message,size_t capacity) {
 return guarded(message,capacity,[&]{require(context&&variable&&count>=0&&count<=100000000&&(!count||values),"Invalid variable arguments");
  auto& s=static_cast<Context*>(context)->state;auto& v=*variable;
  NativeVariable item{v.number,v.first,v.last,v.lower,v.upper,v.j,v.k,v.m};
  std::vector<double> buffer;if(count)buffer.assign(values,values+count);
  if(output){if(unpacking)AA_VarUnpackOutput(item,buffer,s.y);else AA_VarPackOutput(item,s.y,buffer);}
  else {if(unpacking)AA_VarUnpackInput(item,buffer,s.u);else AA_VarPackInput(item,s.u,buffer);}
  if(!unpacking&&count)std::copy(buffer.begin(),buffer.end(),values);
 });
}
extern "C" int aa_native_field_name(int32_t output,int32_t number,char* name,size_t capacity) {
 if(!name||capacity<33)return 4;
 try{auto field=output?AA_OutputFieldName(number):AA_InputFieldName(number);
  std::memcpy(name,field.bytes.data(),32);name[32]=0;return 0;
 }catch(...){return 4;}
}

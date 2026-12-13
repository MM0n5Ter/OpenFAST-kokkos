// SPDX-License-Identifier: Apache-2.0
#include "SmallKernels.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
namespace {
bool integer(double x,int lo,int hi) {return x>=lo&&x<=hi&&std::floor(x)==x;}
bool ordered(const double* x,int n) {return std::is_sorted(x,x+n);}
int input_width(int op) {
 switch(op) {
 case AA_LOG10:case AA_AMIN:case AA_AMAX:case AA_BMIN:case AA_BMAX:case AA_A0COMP:return 1;
 case AA_G5COMP:case AA_EQUAL_REAL:return 2;
 case AA_DIRECTH_TE:case AA_DIRECTH_LE:case AA_DIRECTL:case AA_ISOPARAMETRIC:case AA_TWO_NORM:return 3;
 case AA_GUIDATI:return 4;case AA_THICK:return 5;case AA_TIPNOIS:return 9;
 case AA_LE_LOCATION:return 15;case AA_OBSERVE:return 21;
 case AA_LBLVS:case AA_BLUNT:case AA_INFLOW:case AA_FUSED_SPECTRA:return 25;
 case AA_BL_INTERP:case AA_LOCATE:return -1;default:return 0;
 }
}
bool valid(int op,const double* x,int width) {
 if(op>=AA_DIRECTH_TE&&op<=AA_DIRECTL) return x[0]>=0.&&x[0]<1.;
 if(op==AA_G5COMP) return x[0]>=0.;
 if(op==AA_THICK) return x[0]>0.&&x[1]>0.&&integer(x[3],0,2);
 if(op==AA_GUIDATI) return x[0]>0.&&x[1]>0.;
 if(op==AA_TIPNOIS||op==AA_LBLVS||op==AA_BLUNT||op==AA_INFLOW||op==AA_FUSED_SPECTRA) {
  if(!(x[1]>=0.&&x[2]>0.&&x[3]>0.&&x[6]>0.&&x[7]>x[3]&&integer(x[8],0,1))) return false;
  if(op==AA_TIPNOIS) return true;
  return x[9]>0.&&x[10]>0.&&integer(x[12],0,2)&&integer(x[13],1,2)&&
    x[14]>0.&&x[15]>0.&&x[16]>0.&&x[17]>0.&&x[18]>=0.&&x[18]<=30.&&
    x[19]>=0.&&x[20]>0.&&x[21]>0.;
 }
 if(op==AA_BL_INTERP) {
  if(width<12||x[0]<=0.||x[2]<=0.||x[3]<=0.||!integer(x[7],1,width)||
     !integer(x[8],1,width)||!integer(x[9],1,width)) return false;
  size_t a=size_t(x[7]),r=size_t(x[8]),af=size_t(x[9]);
  if(a*r>size_t(width)/8/af||10+a+r+8*a*r*af!=size_t(width)) return false;
  return integer(x[4],1,int(af))&&integer(x[5],-1000000,1000000)&&integer(x[6],-1000000,1000000)
    &&ordered(x+10,int(a))&&ordered(x+10+a,int(r));
 }
 if(op==AA_LOCATE) return width>=4&&integer(x[2],1,width-3)&&width==3+int(x[2])&&
    integer(x[1],-1000000,1000000)&&ordered(x+3,int(x[2]));
 return true;
}
int result(int code,const char* text,char* message,size_t capacity) {
 if(message&&capacity) std::snprintf(message,capacity,"%s",text);return code;
}
}
extern "C" int32_t aa_small_output_width(int32_t op,int32_t bands) {
 if(op<1||op>AA_FUSED_SPECTRA||bands<=0) return 0;
 if(op==AA_THICK||op==AA_LE_LOCATION) return 3;
 if(op==AA_OBSERVE) return 9;if(op==AA_BL_INTERP) return 10;
 if(op==AA_GUIDATI||op==AA_TIPNOIS||op==AA_LBLVS||op==AA_BLUNT||op==AA_INFLOW) return bands;
 if(op==AA_FUSED_SPECTRA) return bands<=std::numeric_limits<int32_t>::max()/5?5*bands:0;
 return 1;
}
extern "C" int aa_small_evaluate_f64(int32_t op,int32_t cases,int32_t iw,const double* input,
 int32_t bands,const double* frequencies,int32_t ow,double* output,char* message,size_t capacity) {
 if(!message&&capacity) return AA_TIPNOIS_INVALID_ARGUMENT;
 if(!Kokkos::is_initialized()||Kokkos::is_finalized()) return result(2,"Initialize the shared Kokkos runtime",message,capacity);
 const int expected=input_width(op);
 if(!expected||cases<0||iw<=0||bands<=0||!frequencies||ow!=aa_small_output_width(op,bands)||
    ow<=0||(expected>0&&iw!=expected)||(cases&&(!input||!output)))
  return result(1,"Invalid operation, extent, width, or pointer",message,capacity);
 const size_t limit=std::numeric_limits<size_t>::max()/sizeof(double);
 if(size_t(cases)>limit/size_t(iw)||size_t(cases)>limit/size_t(ow)) return result(1,"Extent overflow",message,capacity);
 for(int i=0;i<bands;++i) if(!std::isfinite(frequencies[i])||frequencies[i]<=0.)
  return result(1,"Frequencies must be finite positive Hz",message,capacity);
 for(int row=0;row<cases;++row) {
  const double* x=input+size_t(row)*iw;
  for(int i=0;i<iw;++i) if(!std::isfinite(x[i])) return result(1,"Nonfinite input",message,capacity);
  if(!valid(op,x,iw)) return result(1,"Input violates the operation contract",message,capacity);
 }
 if(!cases) return result(0,"",message,capacity);
 try {
  using E=Kokkos::DefaultExecutionSpace;using M=E::memory_space;
  using H=Kokkos::View<const double*,Kokkos::HostSpace,Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
  Kokkos::View<double*,M> x("AA batch inputs",size_t(cases)*iw),f("AA frequencies",bands),y("AA outputs",size_t(cases)*ow);
  Kokkos::deep_copy(x,H(input,x.extent(0)));Kokkos::deep_copy(f,H(frequencies,bands));
  Kokkos::parallel_for("AA small procedure batch",Kokkos::RangePolicy<E>(0,cases),KOKKOS_LAMBDA(int i) {
   openfast::aeroacoustics::evaluate_small(op,x.data()+size_t(i)*iw,bands,f.data(),y.data()+size_t(i)*ow);
  });
  E().fence("AA synchronous host API");
  auto host=Kokkos::create_mirror_view_and_copy(Kokkos::HostSpace(),y);
  for(size_t i=0;i<host.extent(0);++i) if(!std::isfinite(host(i))) return result(4,"Nonfinite result",message,capacity);
  std::copy(host.data(),host.data()+host.extent(0),output);return result(0,"",message,capacity);
 } catch(const std::exception& error) {return result(3,error.what(),message,capacity);}
 catch(...) {return result(3,"Unknown Kokkos failure",message,capacity);}
}

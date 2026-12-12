// SPDX-License-Identifier: Apache-2.0
#ifndef OPENFAST_AA_BPM_HPP
#define OPENFAST_AA_BPM_HPP
#include "SmallKernels.hpp"
namespace openfast::aeroacoustics {
KOKKOS_INLINE_FUNCTION void tblte(const double* x,int bands,const double* f,double* pres,double* suct,double* alpha) {
 double a=x[0],c=x[2],u=x[3],m=u/x[7],rc=u*c/x[10],bl[3];
 if(int(x[13])==2) {bl[0]=x[14];bl[1]=x[15];bl[2]=x[16];}else thick(c,rc,a,int(x[12]),x[11],bl);
 double ds=bl[1],dp=bl[2],dh=directivity_high_te(m,x[4],x[5]),dl=directivity_low(m,x[4],x[5]);
 double rdsp=dp*u/x[10],st1=.02*Kokkos::pow(m,-.6),st2=a<=1.333?st1:(a<=x[11]?st1*power10(.0054*sq(a-1.333)):4.72*st1);
 double stprime=(st1+st2)/2.,a0=a0comp(rc),a02=a0comp(3.*rc);
 double ar=(20.+amin(a0))/(amin(a0)-amax(a0)),ar2=(20.+amin(a02))/(amin(a02)-amax(a02));
 double b0=rc<9.52e4?.30:(rc<8.57e5?-4.48e-13*sq(rc-8.57e5)+.56:.56);
 double br=(20.+bmin(b0))/(bmin(b0)-bmax(b0));
 double k1=rc<2.47e5?-4.31*log10_aa(rc)+156.3:(rc<=8.e5?-9.*Kokkos::log10(rc)+181.6:128.5);
 double dk1=rdsp<=5000.?-a*(5.29-1.43*log10_aa(rdsp)):0.;
 double gamma=27.094*m+3.31,beta=72.650*m+10.74,g0=23.430*m+4.651,b0level=-34.190*m-13.820;
 double k2=a<=g0-gamma?-1000.:(a<=g0+gamma?Kokkos::sqrt(sq(beta)-sq(beta/gamma)*sq(a-g0))+b0level:-12.);
 k2=k2+k1;bool change=a>=g0||a>x[11];
 for(int band=0;band<bands;++band) {
  double ap=log10_aa((f[band]*dp/u)/st1),level=amin(ap)+ar*(amax(ap)-amin(ap));
  pres[band]=level+k1-3.+10.*log10_aa(dp*Kokkos::pow(m,5.)*dh*x[9]/sq(x[6]))+dk1;
  double sts=f[band]*ds/u;
  if(!change) {
   double as=log10_aa(sts/stprime),slevel=amin(as)+ar*(amax(as)-amin(as));
   suct[band]=slevel+k1-3.+10.*log10_aa(ds*Kokkos::pow(m,5.)*dh*x[9]/sq(x[6]));
   double b=log10_aa(sts/st2),blevel=bmin(b)+br*(bmax(b)-bmin(b));
   alpha[band]=blevel+k2+10.*log10_aa(ds*Kokkos::pow(m,5.)*dh*x[9]/sq(x[6]));
  }else {
   suct[band]=10.*log10_aa(ds*Kokkos::pow(m,5.)*dl*x[9]/sq(x[6]));
   pres[band]=10.*log10_aa(dp*Kokkos::pow(m,5.)*dl*x[9]/sq(x[6]));
   double b=log10_aa(sts/st2),blevel=amin(b)+ar2*(amax(b)-amin(b));
   alpha[band]=blevel+k2+10.*log10_aa(ds*Kokkos::pow(m,5.)*dl*x[9]/sq(x[6]));
  }
  if(pres[band]< -100.)pres[band]=-100.;if(suct[band]< -100.)suct[band]=-100.;if(alpha[band]< -100.)alpha[band]=-100.;
 }
}
} // namespace openfast::aeroacoustics
#endif

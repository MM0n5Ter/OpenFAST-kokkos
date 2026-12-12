// SPDX-License-Identifier: Apache-2.0
// Ports of the selected AeroAcoustics and NWTC numerical procedures.
#ifndef OPENFAST_AA_SMALL_KERNELS_HPP
#define OPENFAST_AA_SMALL_KERNELS_HPP
#include "TipNoise.hpp"
#include "SmallKernelsC.h"
#include <cfloat>
namespace openfast::aeroacoustics {
KOKKOS_INLINE_FUNCTION double sq(double x) { return x*x; }
KOKKOS_INLINE_FUNCTION double cube(double x) { return x*x*x; }
KOKKOS_INLINE_FUNCTION double power10(double x) { return Kokkos::pow(10.,x); }
KOKKOS_INLINE_FUNCTION bool equal_real(double a,double b) {
 return Kokkos::abs(a-b)<=Kokkos::fmax(Kokkos::abs(a+b),1.)*(100.*DBL_EPSILON/2.);
}
KOKKOS_INLINE_FUNCTION double isoparametric(double x,double lo,double hi) {
 const double dx=hi-lo;
 return equal_real(dx,0.)?1.:Kokkos::fmax(-1.,Kokkos::fmin(1.,(2.*x-lo-hi)/dx));
}
KOKKOS_INLINE_FUNCTION int locate(double x,const double* grid,int n,int hint) {
 if(x<grid[0]) return 0;
 if(x>=grid[n-1]) return n;
 int i=hint<1?1:(hint>n-1?n-1:hint);
 while(true) { if(x<grid[i-1]) --i; else if(x>=grid[i]) ++i; else return i; }
}
KOKKOS_INLINE_FUNCTION double two_norm(const double* x) {return Kokkos::sqrt(x[0]*x[0]+x[1]*x[1]+x[2]*x[2]);}
KOKKOS_INLINE_FUNCTION double directivity_high_le(double m,double theta,double phi) {
 double t=theta*.017453,p=phi*.017453;
 return 2.*sq(Kokkos::cos(t/2.))*sq(Kokkos::sin(p))/cube(1.+m*Kokkos::cos(t));
}
KOKKOS_INLINE_FUNCTION double directivity_low(double m,double theta,double phi) {
 double t=theta*.017453,p=phi*.017453;
 return sq(Kokkos::sin(t)*Kokkos::sin(p))/sq(sq(1.+m*Kokkos::cos(t)));
}
KOKKOS_INLINE_FUNCTION double amin(double a) {
 double x=Kokkos::abs(a);
 if(x<=.204) return Kokkos::sqrt(67.552-886.788*sq(x))-8.219;
 if(x<=.244) return -32.665*x+3.981;
 return -142.795*cube(x)+103.656*sq(x)-57.757*x+6.006;
}
KOKKOS_INLINE_FUNCTION double amax(double a) {
 double x=Kokkos::abs(a);
 if(x<=.13) return Kokkos::sqrt(67.552-886.788*sq(x))-8.219;
 if(x<=.321) return -15.901*x+1.098;
 return -4.669*cube(x)+3.491*sq(x)-16.699*x+1.149;
}
KOKKOS_INLINE_FUNCTION double bmin(double a) {
 double x=Kokkos::abs(a);
 if(x<=.13) return Kokkos::sqrt(16.888-886.788*sq(x))-4.109;
 if(x<=.145) return -83.607*x+8.138;
 return -817.81*cube(x)+355.21*sq(x)-135.024*x+10.619;
}
KOKKOS_INLINE_FUNCTION double bmax(double a) {
 double x=Kokkos::abs(a);
 if(x<=.1) return Kokkos::sqrt(16.888-886.788*sq(x))-4.109;
 if(x<=.187) return -31.313*x+1.854;
 return -80.541*cube(x)+44.174*sq(x)-39.381*x+2.344;
}
KOKKOS_INLINE_FUNCTION double a0comp(double rc) {
 return rc<9.52e4?.57:(rc<8.57e5?-9.57e-13*sq(rc-8.57e5)+1.13:1.13);
}
struct G5Coefficients { double mu,m,eta0; };
KOKKOS_INLINE_FUNCTION G5Coefficients prepare_g5(double h) {
 double mu=h<.25?.1211:(h<=.62?-.2175*h+.1755:(h<1.15?-.0308*h+.0596:.0242));
 double m=h<=.02?0.:(h<.5?68.724*h-1.35:(h<=.62?308.475*h-121.23:
           (h<=1.15?224.811*h-69.354:(h<1.2?1583.28*h-1631.592:268.344))));
 m=Kokkos::fmax(m,0.);
 return {mu,m,-Kokkos::sqrt((m*m*sq(sq(mu)))/(6.25+m*m*mu*mu))};
}
KOKKOS_INLINE_FUNCTION double g5_prepared(G5Coefficients p,double eta) {
 if(eta<=p.eta0) {
  double k=2.5*Kokkos::sqrt(1.-sq(p.eta0/p.mu))-2.5-p.m*p.eta0;
  return p.m*eta+k;
 }
 if(eta<=0.) return 2.5*Kokkos::sqrt(1.-sq(eta/p.mu))-2.5;
 if(eta<=.03615995) return Kokkos::sqrt(1.5625-1194.99*sq(eta))-1.25;
 return -155.543*eta+4.375;
}
KOKKOS_INLINE_FUNCTION double g5comp(double h,double eta) {return g5_prepared(prepare_g5(h),eta);}
KOKKOS_INLINE_FUNCTION void thick(double c,double rc,double a,int trip,double stall,double* out) {
 const double lr=log10_aa(rc);
 double d0=power10(1.6569-.9045*lr+.0596*sq(lr))*c;
 if(trip!=0) d0=power10(1.892-.9045*lr+.0596*sq(lr))*c;
 if(trip==2) d0=.6*d0;
 out[0]=power10(-.04175*a+.00106*sq(a))*d0;
 double s0;
 if(trip!=0) {
  s0=rc<=.3e6?.0601*Kokkos::pow(rc,-.114)*c:power10(3.411-1.5397*lr+.1059*sq(lr))*c;
  if(trip==2) s0=s0*.6;
 } else s0=power10(3.0187-1.5397*lr+.1059*sq(lr))*c;
 out[2]=power10(-.0432*a+.00113*sq(a))*s0;
 if(trip==1) out[1]=a<=5.?power10(.0679*a)*s0:
   (a<=stall?.381*power10(.1516*a)*s0:14.296*power10(.0258*a)*s0);
 else out[1]=a<=7.5?power10(.0679*a)*s0:
   (a<=stall?.0162*power10(.3066*a)*s0:52.42*power10(.0258*a)*s0);
}
// Matrix storage is Fortran column-major. The original LE operation is vector*matrix.
KOKKOS_INLINE_FUNCTION void le_location(const double* local,const double* rot,const double* center,double* out) {
 for(int j=0;j<3;++j) out[j]=local[0]*rot[3*j]+local[1]*rot[3*j+1]+local[2]*rot[3*j+2]+center[j];
}
KOKKOS_INLINE_FUNCTION void observe(const double* x,double* out) {
 const double* rot=x+6;const double* center=x+15;const double* obs=x+18;
 le_location(x,rot,center,out);
 double te[3];le_location(x+3,rot,center,te);
 const double r2d=180./Kokkos::acos(-1.);
 for(int side=0;side<2;++side) {
  double g[3],l[3];for(int j=0;j<3;++j) g[j]=obs[j]-(side==0?te[j]:out[j]);
  for(int i=0;i<3;++i) l[i]=rot[i]*g[0]+rot[i+3]*g[1]+rot[i+6]*g[2];
  out[3+side]=Kokkos::fmax(1.e-16,two_norm(l));
  double phi=Kokkos::atan2(l[0],l[2]);
  double theta=Kokkos::atan2(l[2]*Kokkos::cos(phi)+l[0]*Kokkos::sin(phi),l[1]);
  out[5+side*2]=theta*r2d;out[6+side*2]=phi*r2d;
 }
}
KOKKOS_INLINE_FUNCTION void bl_interpolate(const double* x,double* out) {
 int na=int(x[7]),nr=int(x[8]),nf=int(x[9]),af=int(x[4])-1;
 const double* a=x+10;const double* r=a+na;const double* tables=r+nr;
 int ia=locate(x[1],a,na,int(x[5])),ir=locate(x[0]*x[2]/x[3],r,nr,int(x[6]));
 out[8]=ia;out[9]=ir;
 int la=ia==0?1:(ia==na?(na>1?na-1:1):ia);
 int lr=ir==0?1:(ir==nr?(nr>1?nr-1:1):ir);
 int ha=la+1<na?la+1:na,hr=lr+1<nr?lr+1:nr;
 double u=isoparametric(x[1],a[la-1],a[ha-1]);
 double v=isoparametric(x[0]*x[2]/x[3],r[lr-1],r[hr-1]);
 double n[4]={(1.+u)*(1.-v)/4.,(1.+u)*(1.+v)/4.,(1.-u)*(1.+v)/4.,(1.-u)*(1.-v)/4.};
 for(int field=0;field<8;++field) {
  const double* t=tables+na*nr*(af+nf*field);
  out[field]=n[0]*t[ha-1+na*(lr-1)]+n[1]*t[ha-1+na*(hr-1)]
            +n[2]*t[la-1+na*(hr-1)]+n[3]*t[la-1+na*(lr-1)];
 }
}
KOKKOS_INLINE_FUNCTION AA_TipNoiseInputF64 tip_input(const double* x) {
 return {x[0],x[1],x[2],x[3],x[4],x[5],x[6],x[7],int(x[8])};
}
KOKKOS_INLINE_FUNCTION double blunt_prefix_correction(double sum) {
 return 10.*Kokkos::log10(sum!=0. ? Kokkos::fmax(1.e-16,1./sum) : 1.);
}
KOKKOS_INLINE_FUNCTION void spectral(int op,const double* x,int nb,const double* freq,double* out,double* blunt_power=nullptr) {
 const double pi=Kokkos::acos(-1.),twopi=2.*pi;
 if(op==AA_GUIDATI) {
  double t=x[2]+x[3],slope=1.123*t+5.317*t*t;
  double c1=-slope*twopi*x[1]/x[0],c2=-slope*5.;
  for(int i=0;i<nb;++i) out[i]=c1*freq[i]+c2;return;
 }
 const double a=x[0],c=x[2],u=x[3],theta=x[4],phi=x[5],r=x[6],sound=x[7];
 if(op==AA_TIPNOIS) {
  auto p=prepare_tip_noise(tip_input(x));for(int i=0;i<nb;++i) out[i]=tip_noise_band(p,freq[i]);return;
 }
 const double mach=u/sound;
 if(op==AA_INFLOW) {
  double low=directivity_low(mach,theta,phi),high=directivity_high_le(mach,theta,phi);
  if(high<=0.) {for(int i=0;i<nb;++i) out[i]=0.;return;}
  double cutoff=10.*u/pi/c,ke=3./(4.*x[20]),beta=1.-mach*mach;
  for(int i=0;i<nb;++i) {
   double d=freq[i]<=cutoff?low:high,wave=twopi*freq[i]/u,kbar=wave*c/2.,khat=wave/ke;
   double highspl=10.*log10_aa(sq(x[21])*sq(sq(sound))*x[20]*(x[9]/2.)/sq(r)*
      Kokkos::pow(mach,5.)*sq(x[19])*cube(khat)*Kokkos::pow(1.+sq(khat),-7./3.)*d)+78.4;
   highspl=highspl+10.*Kokkos::log10(1.+9.*sq(x[24]));
   double sears=1./(twopi*kbar/beta+1./(1.+2.4*kbar/beta));
   double lfc=Kokkos::fmax(1.e-16,10.*sears*mach*sq(kbar)/beta);
   out[i]=highspl+10.*log10_aa(lfc/(1.+lfc));
  }return;
 }
 double rc=u*c/x[10],bl[3];
 if(int(x[13])==2) {bl[0]=x[14];bl[1]=x[15];bl[2]=x[16];}
 else thick(c,rc,a,int(x[12]),x[11],bl);
 double dh=directivity_high_te(mach,theta,phi);
 if(dh<=0.) {for(int i=0;i<nb;++i) {out[i]=0.;if(blunt_power) blunt_power[i]=0.;}return;}
 if(op==AA_LBLVS) {
  double st1=rc<=1.3e5?.18:(rc<=4.e5?.001756*Kokkos::pow(rc,.3931):.28);
  double peak=power10(-.04*a)*st1;
  double rc0=a<=3.?power10(.215*a+4.978):power10(.120*a+5.263),d=rc/rc0,g2;
  if(d<=.3237) g2=77.852*log10_aa(d)+15.328;
  else if(d<=.5689) g2=65.188*Kokkos::log10(d)+9.125;
  else if(d<=1.7579) g2=-114.052*sq(Kokkos::log10(d));
  else if(d<=3.0889) g2=-65.188*Kokkos::log10(d)+9.125;
  else g2=-77.852*Kokkos::log10(d)+15.328;
  double g3=171.04-3.03*a,scale=10.*log10_aa(bl[0]*Kokkos::pow(mach,5.)*dh*x[9]/sq(r));
  for(int i=0;i<nb;++i) {
   double e=(freq[i]*bl[0]/u)/peak,g1;
   if(e<=.5974) g1=39.8*log10_aa(e)-11.12;
   else if(e<=.8545) g1=98.409*Kokkos::log10(e)+2.;
   else if(e<=1.17) g1=-5.076+Kokkos::sqrt(2.484-506.25*sq(Kokkos::log10(e)));
   else if(e<=1.674) g1=-98.409*Kokkos::log10(e)+2.;
   else g1=-39.80*Kokkos::log10(e)-11.12;
   out[i]=g1+g2+g3+scale;
  }return;
 }
 double h=x[17],psi=x[18],avg=(bl[1]+bl[2])/2.,hd=h/avg,inv=1./hd;
 double at=.212-.0045*psi,peak=hd>=.2?at/(1.+.235*inv-.0132*sq(inv)):.1*hd+.095-.00243*psi;
 double g4=hd<=5.?17.5*log10_aa(hd)+157.5-1.114*psi:169.7-1.114*psi;
 double scale=10.*log10_aa(Kokkos::pow(mach,5.5)*h*dh*x[9]/sq(r)),sum=0.;
 const double hp=6.724*sq(hd)-4.019*hd+1.107;
 const auto p14=prepare_g5(hd),p0=prepare_g5(hp);
 // Original G5Sum is a frequency-prefix recurrence; retain serial band order.
 for(int i=0;i<nb;++i) {
  double eta=log10_aa((freq[i]*h/u)/peak),g14=g5_prepared(p14,eta),g0=g5_prepared(p0,eta);
  double g=Kokkos::fmin(0.,g0+.0714*psi*(g14-g0));
  const double power=power10(g/10.);
  out[i]=g4+g+scale;
  if (blunt_power) blunt_power[i]=power;
  else {
   sum=power+sum;
   out[i]-=blunt_prefix_correction(sum);
  }
 }
}
KOKKOS_INLINE_FUNCTION void evaluate_small(int op,const double* x,int nb,const double* f,double* o) {
 switch(op) {
 case AA_LOG10:o[0]=log10_aa(x[0]);break;
 case AA_DIRECTH_TE:o[0]=directivity_high_te(x[0],x[1],x[2]);break;
 case AA_DIRECTH_LE:o[0]=directivity_high_le(x[0],x[1],x[2]);break;
 case AA_DIRECTL:o[0]=directivity_low(x[0],x[1],x[2]);break;
 case AA_AMIN:o[0]=amin(x[0]);break;case AA_AMAX:o[0]=amax(x[0]);break;
 case AA_BMIN:o[0]=bmin(x[0]);break;case AA_BMAX:o[0]=bmax(x[0]);break;
 case AA_A0COMP:o[0]=a0comp(x[0]);break;case AA_G5COMP:o[0]=g5comp(x[0],x[1]);break;
 case AA_THICK:thick(x[0],x[1],x[2],int(x[3]),x[4],o);break;
 case AA_LE_LOCATION:le_location(x,x+3,x+12,o);break;
 case AA_OBSERVE:observe(x,o);break;case AA_BL_INTERP:bl_interpolate(x,o);break;
 case AA_EQUAL_REAL:o[0]=equal_real(x[0],x[1])?1.:0.;break;
 case AA_ISOPARAMETRIC:o[0]=isoparametric(x[0],x[1],x[2]);break;
 case AA_LOCATE:o[0]=locate(x[0],x+3,int(x[2]),int(x[1]));break;
 case AA_TWO_NORM:o[0]=two_norm(x);break;
 case AA_FUSED_SPECTRA: {
  spectral(AA_TIPNOIS,x,nb,f,o);spectral(AA_LBLVS,x,nb,f,o+nb);
  spectral(AA_BLUNT,x,nb,f,o+2*nb);spectral(AA_INFLOW,x,nb,f,o+3*nb);
  double g[4]={x[3],x[2],x[22],x[23]};spectral(AA_GUIDATI,g,nb,f,o+4*nb);break;
 }
 default:spectral(op,x,nb,f,o);
 }
}
} // namespace openfast::aeroacoustics
#endif

// SPDX-License-Identifier: Apache-2.0
#ifndef OPENFAST_AA_TNO_HPP
#define OPENFAST_AA_TNO_HPP
#include "Quadrature61.hpp"
namespace openfast::aeroacoustics {
struct TnoContext {
 double omega,mach,sound,density,viscosity,cf[2],delta[2],edge[2];bool suction;
};
// Wall-normal terms are independent of the outer wavenumber.
struct TnoWallPoint {
 double x,ke,uc,ag,amplitude;
 KOKKOS_INLINE_FUNCTION static TnoWallPoint sample(const TnoContext& p,double x) {
  constexpr double kappa=.41,cnuk=5.5,cmu=.09;
  const double pi=Kokkos::acos(-1.);
  int side=p.suction?0:1;
  double alpha=p.suction?.45:.30,delta=p.delta[side];
  double uo=p.mach*p.sound*Kokkos::abs(p.edge[side]);
  double star=uo*Kokkos::sqrt(p.cf[side]/2.);
  double length=.085*delta*Kokkos::tanh(kappa*x/(.085*delta));
  double w=1.-Kokkos::cos(pi*x/delta);
  double profile=uo/star-1./kappa*Kokkos::log(star*delta/p.viscosity)-cnuk;
  double u=star*(1./kappa*Kokkos::log(star*x/p.viscosity)+cnuk+profile*.5*w);
  double dudx=star*(1./(kappa*x)+profile*.5*(pi/delta)*Kokkos::sin(pi*x/delta));
  double ke=Kokkos::sqrt(pi)/length*.4213560764;
  double nut=sq(length*kappa)*Kokkos::abs(dudx),kt=Kokkos::sqrt(sq(nut*dudx)/cmu);
  double uc=.7*u;
  return {x,ke,uc,.05*uc/length,length*(alpha*kt)*sq(dudx)};
 }
 KOKKOS_INLINE_FUNCTION double evaluate(double omega,double k1,double wave_magnitude) const {
  double pi=Kokkos::acos(-1.),k1hat=k1/ke;
  double phim=1./(ag*Kokkos::sqrt(pi))*Kokkos::exp(-sq((omega-uc*k1)/ag));
  double phi22=4./9./pi*1./sq(ke)*sq(k1hat)/Kokkos::pow(1.+sq(k1hat),7./3.);
  return amplitude*phi22*phim*Kokkos::exp(-2.*Kokkos::abs(wave_magnitude)*x);
 }
};
struct TnoInner {
 TnoContext p;double k1,wave_magnitude;
 KOKKOS_INLINE_FUNCTION double operator()(double x) const {
  if(x>p.delta[p.suction?0:1])return 0.;
  return TnoWallPoint::sample(p,x).evaluate(p.omega,k1,wave_magnitude);
 }
};
KOKKOS_INLINE_FUNCTION double tno_pressure(TnoContext p,double k1) {
 double k=Kokkos::sqrt(k1*k1);TnoInner f{p,k1,k};
 double answer=quadrature61(f,0.,p.delta[p.suction?0:1]).value;
 return 4.*sq(p.density)*sq(k1)/sq(k1)*answer;
}
struct TnoOuter {
 TnoContext p;
 KOKKOS_INLINE_FUNCTION double operator()(double k1) const {return p.omega/p.sound/k1*tno_pressure(p,k1);}
};
KOKKOS_INLINE_FUNCTION double kronrod_position(int index, double half, const Kronrod61Weights& rule) {
 if (index == 60) return half;
 const double shift = half*rule.xgk[index/2];
 return index%2 ? half+shift : half-shift;
}

// The 61 wall points are common to every outer wavenumber for a node and side.
KOKKOS_INLINE_FUNCTION double tno_outer_cached(const TnoContext& p, double k1, double half,
 const TnoWallPoint* wall, const Kronrod61Weights& rule) {
 const double k = Kokkos::sqrt(k1*k1);
 double sum = rule.wgk[30]*wall[60].evaluate(p.omega,k1,k);
 for (int parity=1; parity>=0; --parity) for (int j=parity; j<30; j+=2) {
  sum += rule.wgk[j]*(wall[2*j].evaluate(p.omega,k1,k)+wall[2*j+1].evaluate(p.omega,k1,k));
 }
 const double pressure = 4.*sq(p.density)*sq(k1)/sq(k1)*(sum*half);
 return p.omega/p.sound/k1*pressure;
}
inline double tno_integral_host(const TnoContext& p,double lo,double hi) {
 const Kronrod61Weights rule{};
 const double half=.5*p.delta[p.suction?0:1];
 TnoWallPoint wall[61];
 for (int i=0; i<61; ++i) wall[i] = TnoWallPoint::sample(p,kronrod_position(i,half,rule));
 auto outer = [&](double k1) { return tno_outer_cached(p,k1,half,wall,rule); };
 // This loop stays host-only, so the CUDA compiler never instantiates a
 // device quadrature with a host lambda or per-thread wall-profile table.
 const double mid=.5*(hi+lo),radius=.5*(hi-lo);
 double total=rule.wgk[30]*outer(mid);
 for(int parity=1;parity>=0;--parity)for(int j=parity;j<30;j+=2) {
  const double d=radius*rule.xgk[j];
  total+=rule.wgk[j]*(outer(mid-d)+outer(mid+d));
 }
 return total*radius;
}
KOKKOS_INLINE_FUNCTION double tno_integral(TnoContext p,double lo,double hi) {
 KOKKOS_IF_ON_HOST((return tno_integral_host(p,lo,hi);))
 KOKKOS_IF_ON_DEVICE((return quadrature61(TnoOuter{p},lo,hi).value;))
}
// Intrinsic wall-pressure integrals depend on the blade node, frequency and side.
// Observer-specific geometry is applied afterward with the original operation order.
KOKKOS_INLINE_FUNCTION void tblte_tno_observer(const TnoContext& input,double theta,double phi,
 double span,double distance,int bands,const double* frequencies,const double* integrals,double* pressure,double* suction) {
 double pi=Kokkos::acos(-1.),dh=directivity_high_te(input.mach,theta,phi),ratio=Kokkos::pow(2.,1./3.);
 for(int band=0;band<bands;++band) {
  double omega=2.*pi*frequencies[band],bw=2.*omega*(Kokkos::sqrt(ratio)-1./Kokkos::sqrt(ratio));
  for(int side=0;side<2;++side) {
   double spl=0.;if(input.cf[side]>0.) {
    double spectrum=span/(4.*pi*sq(distance))*integrals[2*band+side];
    spl=10.*Kokkos::log10(spectrum*dh/2.e-5/2.e-5)+10.*Kokkos::log10(bw);
   }
   if(spl< -100.)spl=-100.;(side==0?suction:pressure)[band]=spl;
  }
 }
}
KOKKOS_INLINE_FUNCTION void tblte_tno(const TnoContext& input,double velocity,double theta,double phi,
 double span,double distance,int bands,const double* frequencies,double* pressure,double* suction) {
 double pi=Kokkos::acos(-1.),dh=directivity_high_te(input.mach,theta,phi),ratio=Kokkos::pow(2.,1./3.);
 for(int band=0;band<bands;++band) {
  double omega=2.*pi*frequencies[band],bw=2.*omega*(Kokkos::sqrt(ratio)-1./Kokkos::sqrt(ratio));
  for(int side=0;side<2;++side) {
   double spl=0.;if(input.cf[side]>0.) {
    TnoContext p=input;p.omega=omega;p.suction=side==0;
    double answer=tno_integral(p,0.,10.*omega/(input.mach*input.sound));
    double spectrum=span/(4.*pi*sq(distance))*answer;
    spl=10.*Kokkos::log10(spectrum*dh/2.e-5/2.e-5)+10.*Kokkos::log10(bw);
   }
   if(spl< -100.)spl=-100.;(side==0?suction:pressure)[band]=spl;
  }
 }
}
} // namespace openfast::aeroacoustics
#endif

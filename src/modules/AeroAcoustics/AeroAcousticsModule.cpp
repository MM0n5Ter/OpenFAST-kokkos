// SPDX-License-Identifier: Apache-2.0
#include "AeroAcousticsNative.hpp"
#include "AeroAcousticsBPM.hpp"
#include "AeroAcousticsTNO.hpp"
#include <cmath>
#include <numeric>
namespace openfast::aeroacoustics {
namespace {
constexpr double pi=3.141592653589793238462643383279502884;
int nint(double x) {return int(std::round(x));}
double wrapped(double x) {double y=std::fmod(x+pi,2.*pi);if(y<0.)y+=2.*pi;return y-pi;}
void valid(bool condition,const char* message) {if(!condition)throw std::invalid_argument(message);}
}
void SetParameters(NativeState& s,const std::vector<AirfoilMetadata>& af) {
 auto& p=s.p;auto& d=s.input_file;auto& init=s.init;
 p.dt=d.dt_aa;p.num_total_sampleti=std::max(nint(5./d.dt_aa),1);p.aastart=d.aastart;
 p.iblunt=d.iblunt;p.ilam=d.ilam;p.itip=d.itip;p.itrip=d.itrip;p.iturb=d.iturb;p.iinflow=d.iinflow;
 p.x_blmethod=d.x_blmethod;p.ticalcmeth=d.ticalcmeth;p.aweightflag=d.aweightflag;p.round=d.round;
 p.alprat=d.alprat;p.nroutfile=d.nroutfile;p.outfmt="ES15.6E3";p.numblnds=init.numblnds;
 p.airdens=init.airdens;p.kinvisc=init.kinvisc;p.spdsound=init.spdsound;p.hubheight=init.hubheight;
 p.lturb=d.lturb;p.nrobsloc=d.nrobsloc;p.ftitle=d.ftitle;p.ti=d.ti;p.avgv=d.avgv;
 if(p.iturb==2||p.iinflow==2||p.iinflow==3) for(const auto& a:af) if((a.coordinate_count<0?int(a.x.size()):a.coordinate_count)<5) {p.iturb=1;p.iinflow=1;break;}
 if(p.iturb==2)p.x_blmethod=2;if(p.itrip!=0)p.ilam=0;
 const double freq[34]={10.,12.5,16.,20.,25.,31.5,40.,50.,63.,80.,100.,125.,160.,200.,250.,315.,400.,500.,630.,800.,1000.,1250.,1600.,2000.,2500.,3150.,4000.,5000.,6300.,8000.,10000.,12500.,16000.,20000.};
 p.freqlist.resize(34);std::copy(freq,freq+34,p.freqlist.data());p.aweight.resize(34);
 for(int i=1;i<=34;++i) {
  double f2=sq(p.freqlist(i)),f4=sq(f2);
  p.aweight(i)=10.*std::log(1.562339*f4/((f2+sq(107.65265))*(f2+sq(737.86223))))/std::log(10.)+
    10.*std::log(2.242881e16*f4/(sq(f2+sq(20.598997))*sq(f2+sq(12194.22))))/std::log(10.);
 }
 p.obsxyz=std::move(d.obsxyz);d.obsxyz=decltype(d.obsxyz){};
 p.blafid=std::move(init.blafid);init.blafid=decltype(init.blafid){};
 int nn=p.numblnds,nb=p.numblades;
 p.tethick.resize(nn,nb);p.teangle.resize(nn,nb);p.stallstart.resize(nn,nb);
 for(int i=1;i<=nb;++i)for(int j=1;j<=nn;++j) {
  int k=p.blafid(j,i);valid(k>=1&&size_t(k)<=af.size(),"Invalid airfoil ID");
  p.tethick(j,i)=d.bladeprops(k).tethick;p.teangle(j,i)=d.bladeprops(k).teangle;
  valid(af[k-1].tables==1,"Only one table per airfoil is supported");p.stallstart(j,i)=af[k-1].stall_radians*180./pi;
 }
 p.blspn=init.blspn;p.blchord=init.blchord;p.blelemspn.resize(nn,nb);p.aercent.resize(2,nn,nb);
 p.startnode=std::max(1,nn-1);double used=p.blspn(nn,1)*(1.-d.aa_bl_prcntge/100.);
 for(int j=nn-1;j>=2;--j)if(p.blspn(j,1)<used){p.startnode=j;break;}
 p.startnode=std::max(std::min(nn,2),p.startnode);
 for(int i=1;i<=nb;++i)for(int j=p.startnode;j<=nn;++j) {
  if(j<2)p.blelemspn(j,i)=p.blspn(j,i);
  else if(j==nn)p.blelemspn(j,i)=p.blspn(j,i)-p.blspn(j-1,i);
  else p.blelemspn(j,i)=(p.blspn(j,i)-p.blspn(j-1,i))/2.+(p.blspn(j+1,i)-p.blspn(j,i))/2.;
 }
 p.afleco.resize(3,nn,nb);p.afteco.resize(3,nn,nb);
 for(int i=1;i<=nb;++i)for(int j=1;j<=nn;++j) {
  auto& a=af[p.blafid(j,i)-1];bool coordinates=a.coordinate_count<0?!a.x.empty():a.coordinate_count>0;
  double acx=coordinates?a.x.at(0):0.,acy=coordinates?a.y.at(0):0.;
  p.aercent(1,j,i)=acx;p.aercent(2,j,i)=acy;
  p.afleco(1,j,i)=-acy*p.blchord(j,i);p.afleco(2,j,i)=-acx*p.blchord(j,i);
  p.afteco(1,j,i)=-acy*p.blchord(j,i);p.afteco(2,j,i)=(1.-acx)*p.blchord(j,i);
 }
 if(p.x_blmethod==2) {
  p.aoalistbl=std::move(d.aoalistbl);p.relistbl=std::move(d.relistbl);
  p.dstarall1=std::move(d.suct_dispthick);p.dstarall2=std::move(d.pres_dispthick);
  p.d99all1=std::move(d.suct_blthick);p.d99all2=std::move(d.pres_blthick);
  p.cfall1=std::move(d.suct_cf);p.cfall2=std::move(d.pres_cf);
  p.edgevelrat1=std::move(d.suct_edgevelrat);p.edgevelrat2=std::move(d.pres_edgevelrat);
 }
 if(p.iinflow==2) {
  p.afthickguida.resize(2,int(af.size()));
  for(size_t k=0;k<af.size();++k) {
   const auto& a=af[k];size_t le=0;
   for(size_t i=2;i<a.x.size();++i)if(a.x[i]-a.x[i-1]>0.){le=i;break;}
   valid(le>0,"Airfoil leading edge is not defined");
   for(int n=0;n<2;++n) {
    double pos=n==0?.01:.10,du=std::abs(a.x[le]-pos),dl=1.-pos;size_t iu=a.x.size(),il=a.x.size();
    for(size_t i=le+1;i<a.x.size();++i)if(std::abs(a.x[i]-pos)<du){du=std::abs(a.x[i]-pos);iu=i;}
    for(size_t i=0;i<le;++i)if(std::abs(a.x[i]-pos)<dl){dl=std::abs(a.x[i]-pos);il=i;}
    valid(iu<a.x.size()&&il<a.x.size(),"Undefined original Guidati coordinate selection");p.afthickguida(n+1,k+1)=a.y[iu]-a.y[il];
   }
  }
 }
 p.numrotorregionlimitsalph=nint(360./60.)+1;
 p.numrotorregionlimitsrad=int(std::ceil(*std::max_element(p.blspn.values.begin(),p.blspn.values.end())/5.))+2;
 p.rotorregion_k_minus1.resize(nn,nb);
 for(int i=1;i<=nb;++i)for(int j=1;j<=nn;++j)p.rotorregion_k_minus1(j,i)=std::min(p.numrotorregionlimitsrad-1,std::max(1,int(std::ceil(p.blspn(j,i)/5.))));
 p.outputfiles=d.aaoutfile;
}
void Init_u(NativeState& s) {int n=s.p.numblnds,b=s.p.numblades;s.u.aoanoise.resize(n,b);s.u.vrel.resize(n,b);s.u.aerocent_g.resize(3,n,b);s.u.inflow.resize(3,n,b);s.u.rotgtol.resize(3,3,n,b);}
void Init_MiscVars(NativeState& s) {
 auto& m=s.m;auto& p=s.p;int o=p.nrobsloc,n=p.numblnds,b=p.numblades,f=int(p.freqlist.size());
 m.chordanglele.resize(o,n,b);m.spananglele.resize(o,n,b);m.chordanglete.resize(o,n,b);m.spananglete.resize(o,n,b);
 m.rletoobserve.resize(o,n,b);m.rtetoobserve.resize(o,n,b);m.le_location.resize(3,n,b);
 for(auto* a:{&m.spllbl,&m.splp,&m.spls,&m.splalph,&m.splblunt,&m.spltip,&m.splti,&m.spltigui})a->resize(f);
 m.directivioutput.resize(o);m.sumspecnoisesep.resize(7,f,o);m.ptotalfreq.resize(f,o);m.oaspl.resize(o,n,b);
}
void Init_states(NativeState& s) {
 auto& p=s.p;s.xd.tivx.resize(p.numblnds,p.numblades);
 if(p.ticalcmeth==2){s.xd.regvxstor.resize(p.num_total_sampleti,p.numrotorregionlimitsrad-1,p.numrotorregionlimitsalph-1);s.other.allregcounter.resize(p.numrotorregionlimitsrad-1,p.numrotorregionlimitsalph-1);}
}
void Init_y(NativeState& s) {
 auto& p=s.p;p.numoutsall.fill(0);p.numoutsall(1)=int(s.m.directivioutput.size());
 if(p.nroutfile>1)p.numoutsall(2)=int(s.m.ptotalfreq.size());if(p.nroutfile>2)p.numoutsall(3)=int(s.m.sumspecnoisesep.size());
 if(p.nroutfile>3)p.numoutsall(4)=int(s.m.oaspl.size());p.numouts=0;
 s.y.writeoutput.resize(p.numoutsall(1));s.y.writeoutputforpe.resize(p.numoutsall(2));s.y.writeoutputsep.resize(p.numoutsall(3));s.y.writeoutputnodes.resize(p.numoutsall(4));
}
void AA_Init(NativeState& s,const std::vector<AirfoilMetadata>& af,double interval) {
 valid(s.init.airdens>0.&&s.init.kinvisc>0.&&s.init.spdsound>0.&&s.init.numblnds>=1,"Invalid initialization environment");
 s.p=AA_ParameterType{};s.u=AA_InputType{};s.m=AA_MiscVarType{};s.xd=AA_DiscreteStateType{};
 s.other=AA_OtherStateType{};s.y=AA_OutputType{};s.initout=AA_InitOutputType{};
 s.p.numblades=s.init.numblades;s.p.rootname=s.init.rootname.str()+".AA";
 s.input_file=ReadInputFiles(s.init.inputfile.str(),af,interval,s.p.rootname.str());ValidateInputData(s.input_file,s.p.numblades);
 SetParameters(s,af);Init_u(s);Init_MiscVars(s);Init_states(s);Init_y(s);AA_SetInitOut(s);AA_InitializeOutputFile(s);s.input_file.destroy();
}
void Calc_LE_Location_Array(NativeState& s) {
 auto& p=s.p;for(int i=1;i<=p.numblades;++i)for(int j=1;j<=p.numblnds;++j)
  le_location(&p.afleco(1,j,i),&s.u.rotgtol(1,1,j,i),&s.u.aerocent_g(1,j,i),&s.m.le_location(1,j,i));
}
void CalcObserve(NativeState& s) {
 auto& p=s.p;auto& m=s.m;for(int i=1;i<=p.numblades;++i)for(int j=1;j<=p.numblnds;++j)for(int k=1;k<=p.nrobsloc;++k) {
  double x[21],out[9];std::copy_n(&p.afleco(1,j,i),3,x);std::copy_n(&p.afteco(1,j,i),3,x+3);
  std::copy_n(&s.u.rotgtol(1,1,j,i),9,x+6);std::copy_n(&s.u.aerocent_g(1,j,i),3,x+15);std::copy_n(&p.obsxyz(1,k),3,x+18);observe(x,out);
  std::copy_n(out,3,&m.le_location(1,j,i));m.rtetoobserve(k,j,i)=out[3];m.rletoobserve(k,j,i)=out[4];
  m.chordanglete(k,j,i)=out[5];m.spananglete(k,j,i)=out[6];m.chordanglele(k,j,i)=out[7];m.spananglele(k,j,i)=out[8];
 }
}
void BL_Param_Interp(NativeState& s,double velocity,double alpha,double chord,int af) {
 auto& p=s.p;auto& m=s.m;int na=int(p.aoalistbl.size()),nr=int(p.relistbl.size());
 int ia=locate(alpha,p.aoalistbl.data(),na,m.lastindex(1)),ir=locate(velocity*chord/p.kinvisc,p.relistbl.data(),nr,m.lastindex(2));
 m.lastindex(1)=ia;m.lastindex(2)=ir;
 int la=ia==0?1:(ia==na?std::max(na-1,1):ia),lr=ir==0?1:(ir==nr?std::max(nr-1,1):ir);
 int ha=std::min(la+1,na),hr=std::min(lr+1,nr);
 double u=isoparametric(alpha,p.aoalistbl(la),p.aoalistbl(ha)),v=isoparametric(velocity*chord/p.kinvisc,p.relistbl(lr),p.relistbl(hr));
 double n[4]={(1.+u)*(1.-v)/4.,(1.+u)*(1.+v)/4.,(1.-u)*(1.+v)/4.,(1.-u)*(1.-v)/4.};
 auto interp=[&](const auto& a){return n[0]*a(ha,lr,af)+n[1]*a(ha,hr,af)+n[2]*a(la,hr,af)+n[3]*a(la,lr,af);};
 m.dstarvar(1)=interp(p.dstarall1);m.dstarvar(2)=interp(p.dstarall2);m.d99var(1)=interp(p.d99all1);m.d99var(2)=interp(p.d99all2);
 m.cfvar(1)=interp(p.cfall1);m.cfvar(2)=interp(p.cfall2);m.edgevelvar(1)=interp(p.edgevelrat1);m.edgevelvar(2)=interp(p.edgevelrat2);
}
void AA_UpdateStates(NativeState& s,double time,int step) {
 auto& p=s.p;auto& xd=s.xd;auto& u=s.u;s.last_time=time;s.step=step;
 if(p.ticalcmeth==2) {
  Calc_LE_Location_Array(s);
  for(int i=1;i<=p.numblades;++i)for(int j=1;j<=p.numblnds;++j) {
   double z=s.m.le_location(3,j,i)-p.hubheight;int region=1;
   if(!equal_real(z,0.)){double angle=std::atan2(s.m.le_location(2,j,i),z)*180./pi;if(angle<0.)angle+=360.;region=std::min(p.numrotorregionlimitsalph-1,std::max(1,int(std::ceil(angle/60.))));}
   int radial=p.rotorregion_k_minus1(j,i);auto& counter=s.other.allregcounter(radial,region);
   valid(counter<std::numeric_limits<int32_t>::max(),"TI counter overflow");++counter;
   double wind=two_norm(&u.inflow(1,j,i));int n=p.num_total_sampleti;
   if(counter<=n){xd.regvxstor(counter,radial,region)=wind;xd.tivx(j,i)=0.;}
   else {
    xd.regvxstor(counter%n+1,radial,region)=wind;double mean=0.;for(int k=1;k<=n;++k)mean+=xd.regvxstor(k,radial,region);mean/=n;
    double variance=0.;if(!equal_real(mean,0.))for(int k=1;k<=n;++k)variance+=sq(xd.regvxstor(k,radial,region)-mean);
    xd.tivx(j,i)=equal_real(mean,0.)?0.:std::sqrt(variance/n)/mean;
   }
  }
 }else for(int i=1;i<=p.numblades;++i)for(int j=1;j<=p.numblnds;++j)xd.tivx(j,i)=p.ti*p.avgv/u.vrel(j,i);
}
namespace {
struct ModelRow {double x[25],le_theta,le_phi,le_distance,cf[2];int blade,node,observer,mask,iturb,weight,tno_index;};
// Independent bands can be distributed across GPU lanes. BLUNT retains its
// ordered prefix sum, applied after the per-band power terms are available.
KOKKOS_INLINE_FUNCTION void model_row(ModelRow row, int bands, int first, int length,
 const double* frequencies, const double* weights, const double* integrals, double* spectra, double* blunt_power=nullptr) {
 double* x = row.x;
 double* out = spectra + first;
 const double* freq = frequencies + first;
 for (int channel = 0; channel < 8; ++channel) {
  if (channel == 4 && (row.mask & 16)) continue;
  for (int i = 0; i < length; ++i) out[channel*bands+i] = 0.;
 }
 if (row.mask & 1) spectral(AA_LBLVS, x, length, freq, out);
 if (row.mask & 2) {
  tblte(x, length, freq, out+bands, out+2*bands, out+3*bands);
  if (row.iturb == 2) {
   TnoContext context{};
   context.mach = x[3]/x[7];
   for (int side = 0; side < 2; ++side) context.cf[side] = row.cf[side];
   const auto offset = (size_t(row.tno_index)*bands + first)*2;
   tblte_tno_observer(context, x[4], x[5], x[9], x[6], length, freq,
                      integrals+offset, out+bands, out+2*bands);
  }
 }
 if (row.mask & 16) {
  double* blunt = out + 4*bands;
  spectral(AA_BLUNT, x, length, freq, blunt, blunt_power);
  if (!blunt_power && row.weight)
   for (int i=0; i<length; ++i) blunt[i] += weights[first+i];
 }
 if (row.mask & 32) spectral(AA_TIPNOIS, x, length, freq, out+5*bands);
 if (row.mask & 64) {
  x[4] = row.le_theta;
  x[5] = row.le_phi;
  x[6] = row.le_distance;
  spectral(AA_INFLOW, x, length, freq, out+6*bands);
  if (row.mask & 128) {
   double guidati[4] = {x[3], x[2], x[22], x[23]};
   spectral(AA_GUIDATI, guidati, length, freq, out+7*bands);
   for (int i = 0; i < length; ++i) out[6*bands+i] = out[6*bands+i] + out[7*bands+i] + 10.;
  }
 }
 if (row.weight) {
  for (int channel = 0; channel < 7; ++channel) {
   if (channel == 4 || !(row.mask & (1 << channel))) continue;
   for (int i = 0; i < length; ++i) out[channel*bands+i] += weights[first+i];
  }
 }
}
}
void CalcAeroAcousticsOutput(NativeState& s) {
 auto& p=s.p;auto& m=s.m;int nf=int(p.freqlist.size());m.oaspl.fill(0.);m.directivioutput.fill(0.);m.sumspecnoisesep.fill(0.);
 for(auto* a:{&m.spllbl,&m.splp,&m.spls,&m.splalph,&m.splblunt,&m.spltip,&m.splti})a->fill(0.);
 std::vector<ModelRow> rows;std::vector<TnoContext> tno_nodes;
 for(int blade=1;blade<=p.numblades;++blade)for(int node=p.startnode;node<=p.numblnds;++node) {
  double velocity=std::copysign(std::max(std::abs(s.u.vrel(node,blade)),.1),s.u.vrel(node,blade));
  double a=wrapped(s.u.aoanoise(node,blade)),degrees=a*180./pi;
  if(p.x_blmethod==2){BL_Param_Interp(s,velocity,degrees,p.blchord(node,blade),p.blafid(node,blade));for(int side=1;side<=2;++side){m.d99var(side)*=p.blchord(node,blade);m.dstarvar(side)*=p.blchord(node,blade);}}
  if(p.iturb==2)m.edgevelvar.fill(1.);
  int tno_index=int(tno_nodes.size());
  if(p.iturb==2){TnoContext context{};context.mach=velocity/p.spdsound;context.sound=p.spdsound;context.density=p.airdens;context.viscosity=p.kinvisc;
   for(int side=0;side<2;++side){context.cf[side]=m.cfvar(side+1);context.delta[side]=m.d99var(side+1);context.edge[side]=1.;}tno_nodes.push_back(context);}
  for(int obs=1;obs<=p.nrobsloc;++obs) {
   ModelRow row{};row.blade=blade;row.node=node;row.observer=obs;row.iturb=p.iturb;row.weight=p.aweightflag;row.tno_index=tno_index;
   row.mask=(p.ilam==1&&p.itrip==0?1:0)|(p.iturb!=0?14:0)|(p.iblunt==1?16:0)|(p.itip==1&&node==p.numblnds?32:0)|(p.iinflow!=0?64:0)|(p.iinflow==2?128:0);
   valid(p.iinflow!=3,"Full Guidati removed");
   double* x=row.x;x[0]=degrees;x[1]=p.alprat;x[2]=p.blchord(node,blade);x[3]=velocity;x[4]=m.chordanglete(obs,node,blade);x[5]=m.spananglete(obs,node,blade);x[6]=m.rtetoobserve(obs,node,blade);x[7]=p.spdsound;x[8]=p.round;
   x[9]=p.blelemspn(node,blade);x[10]=p.kinvisc;x[11]=p.stallstart(node,blade);x[12]=p.itrip;x[13]=p.x_blmethod;x[14]=m.d99var(2);x[15]=m.dstarvar(1);x[16]=m.dstarvar(2);x[17]=p.tethick(node,blade);x[18]=p.teangle(node,blade);x[19]=s.xd.tivx(node,blade);x[20]=p.lturb;x[21]=p.airdens;x[24]=a;
   if(p.iinflow==2){x[22]=p.afthickguida(2,p.blafid(node,blade));x[23]=p.afthickguida(1,p.blafid(node,blade));}
   row.le_theta=m.chordanglele(obs,node,blade);row.le_phi=m.spananglele(obs,node,blade);row.le_distance=m.rletoobserve(obs,node,blade);
   for(int side=0;side<2;++side) row.cf[side]=m.cfvar(side+1);
   rows.push_back(row);
  }
 }
 using E=Kokkos::DefaultExecutionSpace;using M=E::memory_space;
 using RH=Kokkos::View<const ModelRow*,Kokkos::HostSpace,Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
 using DH=Kokkos::View<const double*,Kokkos::HostSpace,Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
 valid(rows.size()<=size_t(std::numeric_limits<int>::max()),"Too many acoustic rows");int count=int(rows.size());
 // Every element is copied or assigned before use, including inactive spectra in model_row.
 E execution;
 auto buffer = [&](const char* label) {
  return Kokkos::view_alloc(execution, Kokkos::WithoutInitializing, std::string(label));
 };
 Kokkos::View<ModelRow*, M> input(buffer("AA module rows"), count);
 Kokkos::View<double*, M> freq(buffer("AA bands"), nf);
 Kokkos::View<double*, M> weights(buffer("AA weighting"), nf);
 Kokkos::View<double*, M> output(buffer("AA component spectra"), size_t(count)*8*nf);
 Kokkos::deep_copy(execution, input, RH(rows.data(), count));
 Kokkos::deep_copy(execution, freq, DH(p.freqlist.data(), nf));
 if (p.aweightflag) Kokkos::deep_copy(execution, weights, DH(p.aweight.data(), nf));
 Kokkos::View<TnoContext*, M> contexts(buffer("AA TNO node contexts"), tno_nodes.size());
 Kokkos::View<double*, M> integrals(buffer("AA observer-independent TNO integrals"), tno_nodes.size()*2*nf);
 if(!tno_nodes.empty()) {
  using TH=Kokkos::View<const TnoContext*,Kokkos::HostSpace,Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
  Kokkos::deep_copy(execution,contexts,TH(tno_nodes.data(),tno_nodes.size()));
  valid(tno_nodes.size()*2*nf<=size_t(std::numeric_limits<int>::max()),"Too many TNO integrals");
#ifdef KOKKOS_ENABLE_CUDA
  if constexpr (std::is_same_v<E,Kokkos::Cuda>) {
   // One team per (node, frequency, side). Evaluate all outer abscissae in
   // parallel, then sum their pairs in the original Kronrod order.
   using Policy=Kokkos::TeamPolicy<E>;
   using Team=typename Policy::member_type;
   const int jobs=int(tno_nodes.size()*2*nf);
   auto policy=Policy(execution,jobs,64).set_scratch_size(0,Kokkos::PerTeam(61*(sizeof(double)+sizeof(TnoWallPoint))));
   Kokkos::parallel_for("AeroAcoustics TNO parallel outer quadrature",policy,
    KOKKOS_LAMBDA(const Team& team) {
     const int i=team.league_rank(),side=i%2;
     auto context=contexts(i/(2*nf));
     if(context.cf[side]<=0.) {
      Kokkos::single(Kokkos::PerTeam(team),[&](){integrals(i)=0.;});
      return;
     }
     context.omega=2.*Kokkos::acos(-1.)*freq((i/2)%nf);
     context.suction=side==0;
     const double half=.5*(10.*context.omega/(context.mach*context.sound));
     const Kronrod61Weights rule{};
     auto* values=static_cast<double*>(team.team_shmem().get_shmem(61*sizeof(double)));
     auto* wall=static_cast<TnoWallPoint*>(team.team_shmem().get_shmem(61*sizeof(TnoWallPoint)));
     const double depth=.5*context.delta[side];
     Kokkos::parallel_for(Kokkos::TeamThreadRange(team,61),[&](int sample) {
      wall[sample]=TnoWallPoint::sample(context,kronrod_position(sample,depth,rule));
     });
     team.team_barrier();
     Kokkos::parallel_for(Kokkos::TeamThreadRange(team,61),[&](int sample) {
      const double k1=kronrod_position(sample,half,rule);
      values[sample]=depth<0. ? TnoOuter{context}(k1) : tno_outer_cached(context,k1,depth,wall,rule);
     });
     team.team_barrier();
     Kokkos::single(Kokkos::PerTeam(team),[&]() {
      double sum=rule.wgk[30]*values[60];
      for(int parity=1;parity>=0;--parity)for(int j=parity;j<30;j+=2)
       sum+=rule.wgk[j]*(values[2*j]+values[2*j+1]);
      integrals(i)=sum*half;
     });
    });
  } else
#endif
  {
  Kokkos::parallel_for("AeroAcoustics TNO intrinsic integrals",Kokkos::RangePolicy<E>(execution,0,int(tno_nodes.size()*2*nf)),KOKKOS_LAMBDA(int i){
   int node=i/(2*nf),band=(i/2)%nf,side=i%2;auto context=contexts(node);double answer=0.;
   if(context.cf[side]>0.){context.omega=2.*Kokkos::acos(-1.)*freq(band);context.suction=side==0;answer=tno_integral(context,0.,10.*context.omega/(context.mach*context.sound));}
   integrals(i)=answer;
  });
  }
 }
#ifdef KOKKOS_ENABLE_CUDA
 using ComponentPolicy = Kokkos::TeamPolicy<E>;
 if (std::is_same_v<E,Kokkos::Cuda> && size_t(nf) <= size_t(ComponentPolicy::scratch_size_max(0))/sizeof(double)) {
  using Policy = ComponentPolicy;
  auto policy = Policy(execution,count,32).set_scratch_size(0,Kokkos::PerTeam(nf*sizeof(double)));
  Kokkos::parallel_for("AeroAcoustics component spectra",policy,KOKKOS_LAMBDA(const Policy::member_type& team) {
   const auto row = input(team.league_rank());
   double* spectra = output.data()+size_t(team.league_rank())*8*nf;
   double* power = static_cast<double*>(team.team_shmem().get_shmem(nf*sizeof(double)));
   Kokkos::parallel_for(Kokkos::TeamThreadRange(team,nf),[&](int band) {
    model_row(row,nf,band,1,freq.data(),weights.data(),integrals.data(),spectra,power+band);
   });
   if (row.mask & 16) {
    team.team_barrier();
    Kokkos::single(Kokkos::PerTeam(team),[&]() {
     double sum=0.;
     for (int i=0; i<nf; ++i) {sum=power[i]+sum;power[i]=sum;}
    });
    team.team_barrier();
    Kokkos::parallel_for(Kokkos::TeamThreadRange(team,nf),[&](int band) {
     double& level=spectra[4*nf+band];
     level-=blunt_prefix_correction(power[band]);
     if (row.weight) level+=weights(band);
    });
   }
  });
 } else
#endif
 {
  Kokkos::parallel_for("AeroAcoustics component spectra",Kokkos::RangePolicy<E>(execution,0,count),
   KOKKOS_LAMBDA(int row) {
    model_row(input(row),nf,0,nf,freq.data(),weights.data(),integrals.data(),output.data()+size_t(row)*8*nf);
   });
 }
 execution.fence("AeroAcoustics module synchronous boundary");auto host=Kokkos::create_mirror_view_and_copy(Kokkos::HostSpace(),output);
 FortranArray<double,1>* arrays[8]={&m.spllbl,&m.splp,&m.spls,&m.splalph,&m.splblunt,&m.spltip,&m.splti,&m.spltigui};
 for(int r=0;r<count;++r) {
  const auto& row=rows[r];double total=0.;
  for(int mechanism=0;mechanism<8;++mechanism) {
   if(mechanism==7&&!(row.mask&128))continue;
   const double* values=host.data()+(size_t(r)*8+mechanism)*nf;std::copy_n(values,nf,arrays[mechanism]->data());
   if(mechanism<7&&(row.mask&(1<<mechanism))) {
    double sum=0.;for(int band=0;band<nf;++band) {
     valid(std::isfinite(values[band]),"Nonfinite acoustic spectrum");double pressure=std::pow(10.,values[band]/10.);
     sum+=pressure;m.sumspecnoisesep(mechanism+1,band+1,row.observer)+=pressure;
    }total+=sum;
   }
  }m.oaspl(row.observer,row.node,row.blade)+=total;
 }
 for(int obs=1;obs<=p.nrobsloc;++obs) {
  double sum=0.;for(int band=1;band<=nf;++band)for(int mechanism=1;mechanism<=7;++mechanism)sum+=m.sumspecnoisesep(mechanism,band,obs);
  m.directivioutput(obs)=sum!=0.?10.*std::log10(sum):sum;
 }
 if(p.nroutfile>1)for(int obs=1;obs<=p.nrobsloc;++obs)for(int band=1;band<=nf;++band) {
  double sum=0.;for(int mechanism=1;mechanism<=7;++mechanism)sum+=m.sumspecnoisesep(mechanism,band,obs);m.ptotalfreq(band,obs)=sum!=0.?10.*std::log10(sum):sum;
 }
 if(p.nroutfile>2)for(auto& x:m.sumspecnoisesep.values)if(x!=0.)x=10.*std::log10(x);
 if(p.nroutfile>3)for(auto& x:m.oaspl.values)if(x!=0.)x=10.*std::log10(x);
}
void Calc_WriteOutput(NativeState& s) {
 if(s.p.nroutfile>0)s.y.writeoutput.values=s.m.directivioutput.values;
 if(s.p.nroutfile>1)s.y.writeoutputforpe.values=s.m.ptotalfreq.values;
 if(s.p.nroutfile>2)s.y.writeoutputsep.values=s.m.sumspecnoisesep.values;
 if(s.p.nroutfile>3)s.y.writeoutputnodes.values=s.m.oaspl.values;
}
void AA_CalcOutput(NativeState& s,double time,bool write_files) {
 if(time>=s.p.aastart&&std::fmod(time+1.e-10,s.p.dt)<1.e-6) {
  CalcObserve(s);CalcAeroAcousticsOutput(s);Calc_WriteOutput(s);if(write_files)AA_WriteOutputLine(s,time);
 }
}
void AA_End(NativeState& s) {for(auto& unit:s.p.unoutfile.values)if(unit>0)unit=-1;}
} // namespace openfast::aeroacoustics

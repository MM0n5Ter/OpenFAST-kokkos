// SPDX-License-Identifier: Apache-2.0
// Generated from AeroAcoustics_Registry.txt. Regenerate with generate_cpp_types.py.
#ifndef OPENFAST_AA_NATIVE_TYPES_HPP
#define OPENFAST_AA_NATIVE_TYPES_HPP
#include "FortranArray.hpp"
namespace openfast::aeroacoustics {
inline constexpr uint64_t AA_REGISTRY_FINGERPRINT=0x012cfe4ad9db18d7ULL;
inline constexpr const char* AA_REGISTRY_SHA256="012cfe4ad9db18d77e4aa97f01a6fd75cc54c776cc1763a45ec9952bd26e7731";
struct AA_BladePropsType {
 double tethick{};
 double teangle{};
 template<class Visitor> void visit(Visitor&& v) {
  v("tethick",tethick);
  v("teangle",teangle);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("tethick",tethick);
  v("teangle",teangle);
 }
 void copy_from(const AA_BladePropsType& src) {
  copy_registry_value(src.tethick,tethick);
  copy_registry_value(src.teangle,teangle);
 }
 void destroy() {
 }
};
struct AA_InitInputType {
 FixedString<1024> inputfile{};
 int32_t numblades{};
 int32_t numblnds{};
 FixedString<1024> rootname{};
 FortranArray<double,2> blspn{};
 FortranArray<double,2> blchord{};
 double airdens{};
 double kinvisc{};
 double spdsound{};
 double hubheight{};
 FortranArray<int32_t,2> blafid{};
 template<class Visitor> void visit(Visitor&& v) {
  v("inputfile",inputfile);
  v("numblades",numblades);
  v("numblnds",numblnds);
  v("rootname",rootname);
  v("blspn",blspn);
  v("blchord",blchord);
  v("airdens",airdens);
  v("kinvisc",kinvisc);
  v("spdsound",spdsound);
  v("hubheight",hubheight);
  v("blafid",blafid);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("inputfile",inputfile);
  v("numblades",numblades);
  v("numblnds",numblnds);
  v("rootname",rootname);
  v("blspn",blspn);
  v("blchord",blchord);
  v("airdens",airdens);
  v("kinvisc",kinvisc);
  v("spdsound",spdsound);
  v("hubheight",hubheight);
  v("blafid",blafid);
 }
 void copy_from(const AA_InitInputType& src) {
  copy_registry_value(src.inputfile,inputfile);
  copy_registry_value(src.numblades,numblades);
  copy_registry_value(src.numblnds,numblnds);
  copy_registry_value(src.rootname,rootname);
  copy_registry_value(src.blspn,blspn);
  copy_registry_value(src.blchord,blchord);
  copy_registry_value(src.airdens,airdens);
  copy_registry_value(src.kinvisc,kinvisc);
  copy_registry_value(src.spdsound,spdsound);
  copy_registry_value(src.hubheight,hubheight);
  copy_registry_value(src.blafid,blafid);
 }
 void destroy() {
  blspn.reset();
  blchord.reset();
  blafid.reset();
 }
};
struct AA_InitOutputType {
 FortranArray<FixedString<20>,1> writeoutputhdr{};
 FortranArray<FixedString<20>,1> writeoutputunt{};
 FortranArray<FixedString<20>,1> writeoutputhdrforpe{};
 FortranArray<FixedString<20>,1> writeoutputuntforpe{};
 FortranArray<FixedString<25>,1> writeoutputhdrsep{};
 FortranArray<FixedString<25>,1> writeoutputuntsep{};
 FortranArray<FixedString<25>,1> writeoutputhdrnodes{};
 FortranArray<FixedString<25>,1> writeoutputuntnodes{};
 template<class Visitor> void visit(Visitor&& v) {
  v("writeoutputhdr",writeoutputhdr);
  v("writeoutputunt",writeoutputunt);
  v("writeoutputhdrforpe",writeoutputhdrforpe);
  v("writeoutputuntforpe",writeoutputuntforpe);
  v("writeoutputhdrsep",writeoutputhdrsep);
  v("writeoutputuntsep",writeoutputuntsep);
  v("writeoutputhdrnodes",writeoutputhdrnodes);
  v("writeoutputuntnodes",writeoutputuntnodes);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("writeoutputhdr",writeoutputhdr);
  v("writeoutputunt",writeoutputunt);
  v("writeoutputhdrforpe",writeoutputhdrforpe);
  v("writeoutputuntforpe",writeoutputuntforpe);
  v("writeoutputhdrsep",writeoutputhdrsep);
  v("writeoutputuntsep",writeoutputuntsep);
  v("writeoutputhdrnodes",writeoutputhdrnodes);
  v("writeoutputuntnodes",writeoutputuntnodes);
 }
 void copy_from(const AA_InitOutputType& src) {
  copy_registry_value(src.writeoutputhdr,writeoutputhdr);
  copy_registry_value(src.writeoutputunt,writeoutputunt);
  copy_registry_value(src.writeoutputhdrforpe,writeoutputhdrforpe);
  copy_registry_value(src.writeoutputuntforpe,writeoutputuntforpe);
  copy_registry_value(src.writeoutputhdrsep,writeoutputhdrsep);
  copy_registry_value(src.writeoutputuntsep,writeoutputuntsep);
  copy_registry_value(src.writeoutputhdrnodes,writeoutputhdrnodes);
  copy_registry_value(src.writeoutputuntnodes,writeoutputuntnodes);
 }
 void destroy() {
  writeoutputhdr.reset();
  writeoutputunt.reset();
  writeoutputhdrforpe.reset();
  writeoutputuntforpe.reset();
  writeoutputhdrsep.reset();
  writeoutputuntsep.reset();
  writeoutputhdrnodes.reset();
  writeoutputuntnodes.reset();
 }
};
struct AA_InputFile {
 double dt_aa{};
 int32_t iblunt{};
 int32_t ilam{};
 int32_t itip{};
 int32_t itrip{};
 int32_t iturb{};
 int32_t iinflow{};
 int32_t x_blmethod{};
 int32_t ticalcmeth{};
 int32_t nrelistbl{};
 int32_t aweightflag{};
 int32_t round{};
 double alprat{};
 int32_t aa_bl_prcntge{};
 int32_t nrobsloc{};
 FortranArray<double,2> obsxyz{};
 FortranArray<AA_BladePropsType,1> bladeprops{};
 int32_t nroutfile{};
 FortranArray<FixedString<1024>,1> aaoutfile{};
 FixedString<1024> ftitle{};
 double aastart{};
 double ti{};
 double avgv{};
 double lturb{};
 FortranArray<double,1> relistbl{};
 FortranArray<double,1> aoalistbl{};
 FortranArray<double,3> pres_dispthick{};
 FortranArray<double,3> suct_dispthick{};
 FortranArray<double,3> pres_blthick{};
 FortranArray<double,3> suct_blthick{};
 FortranArray<double,3> pres_cf{};
 FortranArray<double,3> suct_cf{};
 FortranArray<double,3> pres_edgevelrat{};
 FortranArray<double,3> suct_edgevelrat{};
 AA_InputFile() {
  aaoutfile.resize(4);
 }
 template<class Visitor> void visit(Visitor&& v) {
  v("dt_aa",dt_aa);
  v("iblunt",iblunt);
  v("ilam",ilam);
  v("itip",itip);
  v("itrip",itrip);
  v("iturb",iturb);
  v("iinflow",iinflow);
  v("x_blmethod",x_blmethod);
  v("ticalcmeth",ticalcmeth);
  v("nrelistbl",nrelistbl);
  v("aweightflag",aweightflag);
  v("round",round);
  v("alprat",alprat);
  v("aa_bl_prcntge",aa_bl_prcntge);
  v("nrobsloc",nrobsloc);
  v("obsxyz",obsxyz);
  v("bladeprops",bladeprops);
  v("nroutfile",nroutfile);
  v("aaoutfile",aaoutfile);
  v("ftitle",ftitle);
  v("aastart",aastart);
  v("ti",ti);
  v("avgv",avgv);
  v("lturb",lturb);
  v("relistbl",relistbl);
  v("aoalistbl",aoalistbl);
  v("pres_dispthick",pres_dispthick);
  v("suct_dispthick",suct_dispthick);
  v("pres_blthick",pres_blthick);
  v("suct_blthick",suct_blthick);
  v("pres_cf",pres_cf);
  v("suct_cf",suct_cf);
  v("pres_edgevelrat",pres_edgevelrat);
  v("suct_edgevelrat",suct_edgevelrat);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("dt_aa",dt_aa);
  v("iblunt",iblunt);
  v("ilam",ilam);
  v("itip",itip);
  v("itrip",itrip);
  v("iturb",iturb);
  v("iinflow",iinflow);
  v("x_blmethod",x_blmethod);
  v("ticalcmeth",ticalcmeth);
  v("nrelistbl",nrelistbl);
  v("aweightflag",aweightflag);
  v("round",round);
  v("alprat",alprat);
  v("aa_bl_prcntge",aa_bl_prcntge);
  v("nrobsloc",nrobsloc);
  v("obsxyz",obsxyz);
  v("bladeprops",bladeprops);
  v("nroutfile",nroutfile);
  v("aaoutfile",aaoutfile);
  v("ftitle",ftitle);
  v("aastart",aastart);
  v("ti",ti);
  v("avgv",avgv);
  v("lturb",lturb);
  v("relistbl",relistbl);
  v("aoalistbl",aoalistbl);
  v("pres_dispthick",pres_dispthick);
  v("suct_dispthick",suct_dispthick);
  v("pres_blthick",pres_blthick);
  v("suct_blthick",suct_blthick);
  v("pres_cf",pres_cf);
  v("suct_cf",suct_cf);
  v("pres_edgevelrat",pres_edgevelrat);
  v("suct_edgevelrat",suct_edgevelrat);
 }
 void copy_from(const AA_InputFile& src) {
  copy_registry_value(src.dt_aa,dt_aa);
  copy_registry_value(src.iblunt,iblunt);
  copy_registry_value(src.ilam,ilam);
  copy_registry_value(src.itip,itip);
  copy_registry_value(src.itrip,itrip);
  copy_registry_value(src.iturb,iturb);
  copy_registry_value(src.iinflow,iinflow);
  copy_registry_value(src.x_blmethod,x_blmethod);
  copy_registry_value(src.ticalcmeth,ticalcmeth);
  copy_registry_value(src.nrelistbl,nrelistbl);
  copy_registry_value(src.aweightflag,aweightflag);
  copy_registry_value(src.round,round);
  copy_registry_value(src.alprat,alprat);
  copy_registry_value(src.aa_bl_prcntge,aa_bl_prcntge);
  copy_registry_value(src.nrobsloc,nrobsloc);
  copy_registry_value(src.obsxyz,obsxyz);
  copy_registry_value(src.bladeprops,bladeprops);
  copy_registry_value(src.nroutfile,nroutfile);
  copy_registry_value(src.aaoutfile,aaoutfile);
  copy_registry_value(src.ftitle,ftitle);
  copy_registry_value(src.aastart,aastart);
  copy_registry_value(src.ti,ti);
  copy_registry_value(src.avgv,avgv);
  copy_registry_value(src.lturb,lturb);
  copy_registry_value(src.relistbl,relistbl);
  copy_registry_value(src.aoalistbl,aoalistbl);
  copy_registry_value(src.pres_dispthick,pres_dispthick);
  copy_registry_value(src.suct_dispthick,suct_dispthick);
  copy_registry_value(src.pres_blthick,pres_blthick);
  copy_registry_value(src.suct_blthick,suct_blthick);
  copy_registry_value(src.pres_cf,pres_cf);
  copy_registry_value(src.suct_cf,suct_cf);
  copy_registry_value(src.pres_edgevelrat,pres_edgevelrat);
  copy_registry_value(src.suct_edgevelrat,suct_edgevelrat);
 }
 void destroy() {
  obsxyz.reset();
  bladeprops.reset();
  relistbl.reset();
  aoalistbl.reset();
  pres_dispthick.reset();
  suct_dispthick.reset();
  pres_blthick.reset();
  suct_blthick.reset();
  pres_cf.reset();
  suct_cf.reset();
  pres_edgevelrat.reset();
  suct_edgevelrat.reset();
 }
};
struct AA_DiscreteStateType {
 FortranArray<double,2> tivx{};
 FortranArray<double,3> regvxstor{};
 template<class Visitor> void visit(Visitor&& v) {
  v("tivx",tivx);
  v("regvxstor",regvxstor);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("tivx",tivx);
  v("regvxstor",regvxstor);
 }
 void copy_from(const AA_DiscreteStateType& src) {
  copy_registry_value(src.tivx,tivx);
  copy_registry_value(src.regvxstor,regvxstor);
 }
 void destroy() {
  tivx.reset();
  regvxstor.reset();
 }
};
struct AA_OtherStateType {
 FortranArray<int32_t,2> allregcounter{};
 template<class Visitor> void visit(Visitor&& v) {
  v("allregcounter",allregcounter);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("allregcounter",allregcounter);
 }
 void copy_from(const AA_OtherStateType& src) {
  copy_registry_value(src.allregcounter,allregcounter);
 }
 void destroy() {
  allregcounter.reset();
 }
};
struct AA_MiscVarType {
 FortranArray<double,1> allouts{};
 FortranArray<double,3> chordanglete{};
 FortranArray<double,3> spananglete{};
 FortranArray<double,3> chordanglele{};
 FortranArray<double,3> spananglele{};
 FortranArray<double,3> rtetoobserve{};
 FortranArray<double,3> rletoobserve{};
 FortranArray<double,3> le_location{};
 double rotspeedaoa{};
 FortranArray<double,1> spllbl{};
 FortranArray<double,1> splp{};
 FortranArray<double,1> spls{};
 FortranArray<double,1> splalph{};
 FortranArray<double,1> spltip{};
 FortranArray<double,1> splti{};
 FortranArray<double,1> spltigui{};
 FortranArray<double,1> splblunt{};
 FortranArray<double,1> cfvar{};
 FortranArray<double,1> d99var{};
 FortranArray<double,1> dstarvar{};
 FortranArray<double,1> edgevelvar{};
 FortranArray<int32_t,1> lastindex{};
 FortranArray<double,3> sumspecnoisesep{};
 FortranArray<double,3> oaspl{};
 FortranArray<double,1> directivioutput{};
 FortranArray<double,2> ptotalfreq{};
 AA_MiscVarType() {
  cfvar.resize(2);
  d99var.resize(2);
  dstarvar.resize(2);
  edgevelvar.resize(2);
  lastindex.resize(2);
 }
 template<class Visitor> void visit(Visitor&& v) {
  v("allouts",allouts);
  v("chordanglete",chordanglete);
  v("spananglete",spananglete);
  v("chordanglele",chordanglele);
  v("spananglele",spananglele);
  v("rtetoobserve",rtetoobserve);
  v("rletoobserve",rletoobserve);
  v("le_location",le_location);
  v("rotspeedaoa",rotspeedaoa);
  v("spllbl",spllbl);
  v("splp",splp);
  v("spls",spls);
  v("splalph",splalph);
  v("spltip",spltip);
  v("splti",splti);
  v("spltigui",spltigui);
  v("splblunt",splblunt);
  v("cfvar",cfvar);
  v("d99var",d99var);
  v("dstarvar",dstarvar);
  v("edgevelvar",edgevelvar);
  v("lastindex",lastindex);
  v("sumspecnoisesep",sumspecnoisesep);
  v("oaspl",oaspl);
  v("directivioutput",directivioutput);
  v("ptotalfreq",ptotalfreq);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("allouts",allouts);
  v("chordanglete",chordanglete);
  v("spananglete",spananglete);
  v("chordanglele",chordanglele);
  v("spananglele",spananglele);
  v("rtetoobserve",rtetoobserve);
  v("rletoobserve",rletoobserve);
  v("le_location",le_location);
  v("rotspeedaoa",rotspeedaoa);
  v("spllbl",spllbl);
  v("splp",splp);
  v("spls",spls);
  v("splalph",splalph);
  v("spltip",spltip);
  v("splti",splti);
  v("spltigui",spltigui);
  v("splblunt",splblunt);
  v("cfvar",cfvar);
  v("d99var",d99var);
  v("dstarvar",dstarvar);
  v("edgevelvar",edgevelvar);
  v("lastindex",lastindex);
  v("sumspecnoisesep",sumspecnoisesep);
  v("oaspl",oaspl);
  v("directivioutput",directivioutput);
  v("ptotalfreq",ptotalfreq);
 }
 void copy_from(const AA_MiscVarType& src) {
  copy_registry_value(src.allouts,allouts);
  copy_registry_value(src.chordanglete,chordanglete);
  copy_registry_value(src.spananglete,spananglete);
  copy_registry_value(src.chordanglele,chordanglele);
  copy_registry_value(src.spananglele,spananglele);
  copy_registry_value(src.rtetoobserve,rtetoobserve);
  copy_registry_value(src.rletoobserve,rletoobserve);
  copy_registry_value(src.le_location,le_location);
  copy_registry_value(src.rotspeedaoa,rotspeedaoa);
  copy_registry_value(src.spllbl,spllbl);
  copy_registry_value(src.splp,splp);
  copy_registry_value(src.spls,spls);
  copy_registry_value(src.splalph,splalph);
  copy_registry_value(src.spltip,spltip);
  copy_registry_value(src.splti,splti);
  copy_registry_value(src.spltigui,spltigui);
  copy_registry_value(src.splblunt,splblunt);
  copy_registry_value(src.cfvar,cfvar);
  copy_registry_value(src.d99var,d99var);
  copy_registry_value(src.dstarvar,dstarvar);
  copy_registry_value(src.edgevelvar,edgevelvar);
  copy_registry_value(src.lastindex,lastindex);
  copy_registry_value(src.sumspecnoisesep,sumspecnoisesep);
  copy_registry_value(src.oaspl,oaspl);
  copy_registry_value(src.directivioutput,directivioutput);
  copy_registry_value(src.ptotalfreq,ptotalfreq);
 }
 void destroy() {
  allouts.reset();
  chordanglete.reset();
  spananglete.reset();
  chordanglele.reset();
  spananglele.reset();
  rtetoobserve.reset();
  rletoobserve.reset();
  le_location.reset();
  spllbl.reset();
  splp.reset();
  spls.reset();
  splalph.reset();
  spltip.reset();
  splti.reset();
  spltigui.reset();
  splblunt.reset();
  sumspecnoisesep.reset();
  oaspl.reset();
  directivioutput.reset();
  ptotalfreq.reset();
 }
};
struct AA_ParameterType {
 double dt{};
 int32_t iblunt{};
 int32_t ilam{};
 int32_t itip{};
 int32_t itrip{};
 int32_t iturb{};
 int32_t iinflow{};
 int32_t x_blmethod{};
 int32_t ticalcmeth{};
 int32_t round{};
 double alprat{};
 int32_t numblades{};
 int32_t numblnds{};
 double airdens{};
 double kinvisc{};
 double spdsound{};
 double hubheight{};
 FortranArray<int32_t,2> rotorregion_k_minus1{};
 int32_t numrotorregionlimitsalph{};
 int32_t numrotorregionlimitsrad{};
 int32_t nrobsloc{};
 int32_t aweightflag{};
 int32_t txtfileoutput{};
 double aastart{};
 FortranArray<double,2> obsxyz{};
 FortranArray<double,1> freqlist{};
 FortranArray<double,1> aweight{};
 int32_t num_total_sampleti{};
 int32_t startnode{};
 double lturb{};
 double avgv{};
 double ti{};
 FixedString<1024> ftitle{};
 FixedString<20> outfmt{};
 int32_t nroutfile{};
 int32_t numouts{};
 FortranArray<int32_t,1> numoutsall{};
 FortranArray<int32_t,1> unoutfile{};
 FixedString<1024> rootname{};
 FortranArray<FixedString<1024>,1> outputfiles{};
 FortranArray<double,2> stallstart{};
 FortranArray<double,2> tethick{};
 FortranArray<double,2> teangle{};
 FortranArray<double,3> aercent{};
 FortranArray<int32_t,2> blafid{};
 FortranArray<double,3> afleco{};
 FortranArray<double,3> afteco{};
 FortranArray<double,2> blspn{};
 FortranArray<double,2> blelemspn{};
 FortranArray<double,2> blchord{};
 FortranArray<double,1> relistbl{};
 FortranArray<double,1> aoalistbl{};
 FortranArray<double,3> dstarall1{};
 FortranArray<double,3> dstarall2{};
 FortranArray<double,3> d99all1{};
 FortranArray<double,3> d99all2{};
 FortranArray<double,3> cfall1{};
 FortranArray<double,3> cfall2{};
 FortranArray<double,3> edgevelrat1{};
 FortranArray<double,3> edgevelrat2{};
 FortranArray<double,2> afthickguida{};
 AA_ParameterType() {
  numoutsall.resize(4);
  unoutfile.resize(4);
  outputfiles.resize(4);
 }
 template<class Visitor> void visit(Visitor&& v) {
  v("dt",dt);
  v("iblunt",iblunt);
  v("ilam",ilam);
  v("itip",itip);
  v("itrip",itrip);
  v("iturb",iturb);
  v("iinflow",iinflow);
  v("x_blmethod",x_blmethod);
  v("ticalcmeth",ticalcmeth);
  v("round",round);
  v("alprat",alprat);
  v("numblades",numblades);
  v("numblnds",numblnds);
  v("airdens",airdens);
  v("kinvisc",kinvisc);
  v("spdsound",spdsound);
  v("hubheight",hubheight);
  v("rotorregion_k_minus1",rotorregion_k_minus1);
  v("numrotorregionlimitsalph",numrotorregionlimitsalph);
  v("numrotorregionlimitsrad",numrotorregionlimitsrad);
  v("nrobsloc",nrobsloc);
  v("aweightflag",aweightflag);
  v("txtfileoutput",txtfileoutput);
  v("aastart",aastart);
  v("obsxyz",obsxyz);
  v("freqlist",freqlist);
  v("aweight",aweight);
  v("num_total_sampleti",num_total_sampleti);
  v("startnode",startnode);
  v("lturb",lturb);
  v("avgv",avgv);
  v("ti",ti);
  v("ftitle",ftitle);
  v("outfmt",outfmt);
  v("nroutfile",nroutfile);
  v("numouts",numouts);
  v("numoutsall",numoutsall);
  v("unoutfile",unoutfile);
  v("rootname",rootname);
  v("outputfiles",outputfiles);
  v("stallstart",stallstart);
  v("tethick",tethick);
  v("teangle",teangle);
  v("aercent",aercent);
  v("blafid",blafid);
  v("afleco",afleco);
  v("afteco",afteco);
  v("blspn",blspn);
  v("blelemspn",blelemspn);
  v("blchord",blchord);
  v("relistbl",relistbl);
  v("aoalistbl",aoalistbl);
  v("dstarall1",dstarall1);
  v("dstarall2",dstarall2);
  v("d99all1",d99all1);
  v("d99all2",d99all2);
  v("cfall1",cfall1);
  v("cfall2",cfall2);
  v("edgevelrat1",edgevelrat1);
  v("edgevelrat2",edgevelrat2);
  v("afthickguida",afthickguida);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("dt",dt);
  v("iblunt",iblunt);
  v("ilam",ilam);
  v("itip",itip);
  v("itrip",itrip);
  v("iturb",iturb);
  v("iinflow",iinflow);
  v("x_blmethod",x_blmethod);
  v("ticalcmeth",ticalcmeth);
  v("round",round);
  v("alprat",alprat);
  v("numblades",numblades);
  v("numblnds",numblnds);
  v("airdens",airdens);
  v("kinvisc",kinvisc);
  v("spdsound",spdsound);
  v("hubheight",hubheight);
  v("rotorregion_k_minus1",rotorregion_k_minus1);
  v("numrotorregionlimitsalph",numrotorregionlimitsalph);
  v("numrotorregionlimitsrad",numrotorregionlimitsrad);
  v("nrobsloc",nrobsloc);
  v("aweightflag",aweightflag);
  v("txtfileoutput",txtfileoutput);
  v("aastart",aastart);
  v("obsxyz",obsxyz);
  v("freqlist",freqlist);
  v("aweight",aweight);
  v("num_total_sampleti",num_total_sampleti);
  v("startnode",startnode);
  v("lturb",lturb);
  v("avgv",avgv);
  v("ti",ti);
  v("ftitle",ftitle);
  v("outfmt",outfmt);
  v("nroutfile",nroutfile);
  v("numouts",numouts);
  v("numoutsall",numoutsall);
  v("unoutfile",unoutfile);
  v("rootname",rootname);
  v("outputfiles",outputfiles);
  v("stallstart",stallstart);
  v("tethick",tethick);
  v("teangle",teangle);
  v("aercent",aercent);
  v("blafid",blafid);
  v("afleco",afleco);
  v("afteco",afteco);
  v("blspn",blspn);
  v("blelemspn",blelemspn);
  v("blchord",blchord);
  v("relistbl",relistbl);
  v("aoalistbl",aoalistbl);
  v("dstarall1",dstarall1);
  v("dstarall2",dstarall2);
  v("d99all1",d99all1);
  v("d99all2",d99all2);
  v("cfall1",cfall1);
  v("cfall2",cfall2);
  v("edgevelrat1",edgevelrat1);
  v("edgevelrat2",edgevelrat2);
  v("afthickguida",afthickguida);
 }
 void copy_from(const AA_ParameterType& src) {
  copy_registry_value(src.dt,dt);
  copy_registry_value(src.iblunt,iblunt);
  copy_registry_value(src.ilam,ilam);
  copy_registry_value(src.itip,itip);
  copy_registry_value(src.itrip,itrip);
  copy_registry_value(src.iturb,iturb);
  copy_registry_value(src.iinflow,iinflow);
  copy_registry_value(src.x_blmethod,x_blmethod);
  copy_registry_value(src.ticalcmeth,ticalcmeth);
  copy_registry_value(src.round,round);
  copy_registry_value(src.alprat,alprat);
  copy_registry_value(src.numblades,numblades);
  copy_registry_value(src.numblnds,numblnds);
  copy_registry_value(src.airdens,airdens);
  copy_registry_value(src.kinvisc,kinvisc);
  copy_registry_value(src.spdsound,spdsound);
  copy_registry_value(src.hubheight,hubheight);
  copy_registry_value(src.rotorregion_k_minus1,rotorregion_k_minus1);
  copy_registry_value(src.numrotorregionlimitsalph,numrotorregionlimitsalph);
  copy_registry_value(src.numrotorregionlimitsrad,numrotorregionlimitsrad);
  copy_registry_value(src.nrobsloc,nrobsloc);
  copy_registry_value(src.aweightflag,aweightflag);
  copy_registry_value(src.txtfileoutput,txtfileoutput);
  copy_registry_value(src.aastart,aastart);
  copy_registry_value(src.obsxyz,obsxyz);
  copy_registry_value(src.freqlist,freqlist);
  copy_registry_value(src.aweight,aweight);
  copy_registry_value(src.num_total_sampleti,num_total_sampleti);
  copy_registry_value(src.startnode,startnode);
  copy_registry_value(src.lturb,lturb);
  copy_registry_value(src.avgv,avgv);
  copy_registry_value(src.ti,ti);
  copy_registry_value(src.ftitle,ftitle);
  copy_registry_value(src.outfmt,outfmt);
  copy_registry_value(src.nroutfile,nroutfile);
  copy_registry_value(src.numouts,numouts);
  copy_registry_value(src.numoutsall,numoutsall);
  copy_registry_value(src.unoutfile,unoutfile);
  copy_registry_value(src.rootname,rootname);
  copy_registry_value(src.outputfiles,outputfiles);
  copy_registry_value(src.stallstart,stallstart);
  copy_registry_value(src.tethick,tethick);
  copy_registry_value(src.teangle,teangle);
  copy_registry_value(src.aercent,aercent);
  copy_registry_value(src.blafid,blafid);
  copy_registry_value(src.afleco,afleco);
  copy_registry_value(src.afteco,afteco);
  copy_registry_value(src.blspn,blspn);
  copy_registry_value(src.blelemspn,blelemspn);
  copy_registry_value(src.blchord,blchord);
  copy_registry_value(src.relistbl,relistbl);
  copy_registry_value(src.aoalistbl,aoalistbl);
  copy_registry_value(src.dstarall1,dstarall1);
  copy_registry_value(src.dstarall2,dstarall2);
  copy_registry_value(src.d99all1,d99all1);
  copy_registry_value(src.d99all2,d99all2);
  copy_registry_value(src.cfall1,cfall1);
  copy_registry_value(src.cfall2,cfall2);
  copy_registry_value(src.edgevelrat1,edgevelrat1);
  copy_registry_value(src.edgevelrat2,edgevelrat2);
  copy_registry_value(src.afthickguida,afthickguida);
 }
 void destroy() {
  rotorregion_k_minus1.reset();
  obsxyz.reset();
  freqlist.reset();
  aweight.reset();
  stallstart.reset();
  tethick.reset();
  teangle.reset();
  aercent.reset();
  blafid.reset();
  afleco.reset();
  afteco.reset();
  blspn.reset();
  blelemspn.reset();
  blchord.reset();
  relistbl.reset();
  aoalistbl.reset();
  dstarall1.reset();
  dstarall2.reset();
  d99all1.reset();
  d99all2.reset();
  cfall1.reset();
  cfall2.reset();
  edgevelrat1.reset();
  edgevelrat2.reset();
  afthickguida.reset();
 }
};
struct AA_InputType {
 FortranArray<double,4> rotgtol{};
 FortranArray<double,3> aerocent_g{};
 FortranArray<double,2> vrel{};
 FortranArray<double,2> aoanoise{};
 FortranArray<double,3> inflow{};
 template<class Visitor> void visit(Visitor&& v) {
  v("rotgtol",rotgtol);
  v("aerocent_g",aerocent_g);
  v("vrel",vrel);
  v("aoanoise",aoanoise);
  v("inflow",inflow);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("rotgtol",rotgtol);
  v("aerocent_g",aerocent_g);
  v("vrel",vrel);
  v("aoanoise",aoanoise);
  v("inflow",inflow);
 }
 void copy_from(const AA_InputType& src) {
  copy_registry_value(src.rotgtol,rotgtol);
  copy_registry_value(src.aerocent_g,aerocent_g);
  copy_registry_value(src.vrel,vrel);
  copy_registry_value(src.aoanoise,aoanoise);
  copy_registry_value(src.inflow,inflow);
 }
 void destroy() {
  rotgtol.reset();
  aerocent_g.reset();
  vrel.reset();
  aoanoise.reset();
  inflow.reset();
 }
};
struct AA_OutputType {
 FortranArray<double,1> writeoutputforpe{};
 FortranArray<double,1> writeoutput{};
 FortranArray<double,1> writeoutputsep{};
 FortranArray<double,1> writeoutputnodes{};
 template<class Visitor> void visit(Visitor&& v) {
  v("writeoutputforpe",writeoutputforpe);
  v("writeoutput",writeoutput);
  v("writeoutputsep",writeoutputsep);
  v("writeoutputnodes",writeoutputnodes);
 }
 template<class Visitor> void visit(Visitor&& v) const {
  v("writeoutputforpe",writeoutputforpe);
  v("writeoutput",writeoutput);
  v("writeoutputsep",writeoutputsep);
  v("writeoutputnodes",writeoutputnodes);
 }
 void copy_from(const AA_OutputType& src) {
  copy_registry_value(src.writeoutputforpe,writeoutputforpe);
  copy_registry_value(src.writeoutput,writeoutput);
  copy_registry_value(src.writeoutputsep,writeoutputsep);
  copy_registry_value(src.writeoutputnodes,writeoutputnodes);
 }
 void destroy() {
  writeoutputforpe.reset();
  writeoutput.reset();
  writeoutputsep.reset();
  writeoutputnodes.reset();
 }
};
inline constexpr int AA_u_RotGtoL=1;
inline constexpr int AA_u_AeroCent_G=2;
inline constexpr int AA_u_Vrel=3;
inline constexpr int AA_u_AoANoise=4;
inline constexpr int AA_u_Inflow=5;
inline constexpr int AA_y_WriteOutputForPE=6;
inline constexpr int AA_y_WriteOutput=7;
inline constexpr int AA_y_WriteOutputSep=8;
inline constexpr int AA_y_WriteOutputNodes=9;
} // namespace openfast::aeroacoustics
#endif

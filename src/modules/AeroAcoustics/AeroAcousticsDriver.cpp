// SPDX-License-Identifier: Apache-2.0
#include "AeroAcousticsNative.hpp"
#include "AeroAcousticsNativeC.h"
#include "TipNoiseC.h"
#include "AeroAcousticsDriverText.hpp"
#include <cmath>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
extern "C" int aa_host_airfoil(void*,const char*,char*,size_t);
extern "C" int aa_host_binary(const char*,int32_t,int32_t,double,const char*,const char*,const double*,char*,size_t);
extern "C" int aa_host_check_format(const char*,int32_t*,char*,size_t);
namespace openfast::aeroacoustics {
namespace {
struct DriverData {
 double tmax=0.,dt=0.,density=0.,viscosity=0.,sound=0.,wind=0.,aoa=0.,velocity=0.,center[3]{},height=0.,span=0.;
 std::string primary,airfoil,root,format;int file_format=0,width=0;bool text=false,binary=false;
};
struct DriverCheckpoint {
 NativeState state;FortranArray<double,2> storage;
 template<class V> void visit(V&& v){v("state",state);v("storage",storage);}
 template<class V> void visit(V&& v)const{v("state",state);v("storage",storage);}
};
void require(bool value,const std::string& text){if(!value)throw std::runtime_error(text);}
struct DriverRecords {
 std::ifstream input;std::vector<std::string> lines;
 explicit DriverRecords(const std::string& path):input(path){require(bool(input),"Cannot open driver input: "+path);}
 std::string line(){std::string s;require(bool(std::getline(input,s)),"Truncated driver input");if(!s.empty()&&s.back()=='\r')s.pop_back();lines.push_back(s);return s;}
 std::string token(){auto s=line();size_t first=s.find_first_not_of(" \t");require(first!=std::string::npos,"Empty driver value");
  if(s[first]=='\''||s[first]=='\"'){char q=s[first];std::string value;for(size_t i=first+1;i<s.size();++i){if(s[i]==q){if(i+1<s.size()&&s[i+1]==q){value+=q;++i;}else return value;}else value+=s[i];}throw std::runtime_error("Unterminated driver string");}
  return s.substr(first,s.find_first_of(" \t,",first)-first);}
 static double number(std::string s){for(auto& c:s)if(c=='D'||c=='d')c='e';size_t n;double x=std::stod(s,&n);require(n==s.size()&&std::isfinite(x),"Invalid driver real");return x;}
 double real(){return number(token());}
};
DriverData ReadDriverInputFile(const std::string& path) {
 // ParseVar starts at one-based line 3 in the original driver.
 DriverRecords f(path);DriverData d;f.line();f.line();auto echo=f.token();for(auto& c:echo)c=char(std::toupper(static_cast<unsigned char>(c)));
 require(echo=="TRUE"||echo=="T"||echo==".TRUE."||echo=="FALSE"||echo=="F"||echo==".FALSE.","Invalid driver Echo flag");
 d.tmax=f.real();d.dt=f.real();d.primary=f.token();d.airfoil=f.token();f.line();d.density=f.real();d.viscosity=f.real();d.sound=f.real();
 f.line();d.wind=f.real();d.aoa=f.real()*std::acos(-1.)/180.;d.velocity=f.real();
 {std::string line=f.line();for(auto& c:line)if(c==',')c=' ';std::istringstream values(line);for(double& x:d.center){std::string part;require(bool(values>>part),"Invalid aerodynamic center");x=DriverRecords::number(part);}}
 d.height=f.real();d.span=f.real();f.line();d.format=f.token();double output_format=f.real();require(output_format>=INT32_MIN&&output_format<=INT32_MAX&&std::floor(output_format)==output_format,"Invalid OutFileFmt integer");d.file_format=int(output_format);
 auto parent=std::filesystem::path(path).parent_path();
 auto relative=[&](const std::string& name){auto p=std::filesystem::path(name);return (p.is_absolute()?p:parent/p).lexically_normal().string();};
 d.primary=relative(d.primary);d.airfoil=relative(d.airfoil);auto root=std::filesystem::path(path);root.replace_extension();d.root=root.string();
 d.text=d.file_format==1||d.file_format==3;d.binary=d.file_format==2||d.file_format==3;
 require(d.dt>0.&&d.tmax>=0.,"Invalid driver time interval");
 if(d.text){char message[4096];int32_t width;int code=aa_host_check_format(d.format.c_str(),&width,message,sizeof(message));require(code<4,message);d.width=width;if(code)std::cerr<<message<<"\n";}
 if(echo=="TRUE"||echo=="T"||echo==".TRUE."){std::ofstream out(path+".ech");for(const auto& line:f.lines)out<<line<<'\n';}
 return d;
}
void Init_AAmodule(NativeState& s,const DriverData& d,const std::vector<AirfoilMetadata>& af) {
 s.init.inputfile=d.primary;s.init.rootname=d.root;s.init.numblades=1;s.init.numblnds=1;
 s.init.airdens=d.density;s.init.kinvisc=d.viscosity;s.init.spdsound=d.sound;s.init.hubheight=d.height;
 s.init.blspn.resize(1,1);s.init.blspn(1,1)=d.span;s.init.blchord.resize(1,1);s.init.blchord(1,1)=1.;s.init.blafid.resize(1,1);s.init.blafid(1,1)=1;
 AA_Init(s,af,d.dt);s.init.destroy();s.initout.writeoutputhdr.values.shrink_to_fit();
}
void SetInputsForAA(NativeState& s,const DriverData& d) {
 for(int b=1;b<=s.p.numblades;++b)for(int n=1;n<=s.p.numblnds;++n) {
  for(int j=1;j<=3;++j)for(int i=1;i<=3;++i)s.u.rotgtol(i,j,n,b)=i==j?1.:0.;
  for(int i=1;i<=3;++i){s.u.aerocent_g(i,n,b)=d.center[i-1];s.u.inflow(i,n,b)=i==1?d.wind:0.;}
  s.u.vrel(n,b)=d.velocity;s.u.aoanoise(n,b)=d.aoa;
 }
}
void driver_channels(const NativeState& s,FortranArray<FixedString<20>,1>& headers,FortranArray<FixedString<20>,1>& units) {
 int count=1;for(auto n:s.p.numoutsall.values)count+=n;headers.resize(count);units.resize(count);headers(1)="Time";units(1)="(s)";int at=1;
 auto append=[&](const auto& h,const auto& u){for(size_t i=0;i<h.size();++i){++at;headers(at)=h.values[i].str();units(at)=u.values[i].str();}};
 append(s.initout.writeoutputhdr,s.initout.writeoutputunt);append(s.initout.writeoutputhdrforpe,s.initout.writeoutputuntforpe);
 append(s.initout.writeoutputhdrsep,s.initout.writeoutputuntsep);append(s.initout.writeoutputhdrnodes,s.initout.writeoutputuntnodes);
}
void Dvr_InitializeOutputs(const DriverData& d,const FortranArray<FixedString<20>,1>& headers,const FortranArray<FixedString<20>,1>& units,std::ofstream& out) {
 if(!d.text)return;out.open(d.root+".out");require(bool(out),"Cannot create driver output");
 out<<"\nPredictions were generated using AeroAcoustics_driver Kokkos C++\n\n\nOutput from AeroAcoustics driver\n\n";
 int width=std::min(20,std::max(10,d.width));for(const auto& h:headers.values)width=std::max(width,int(h.str().size()));for(const auto& u:units.values)width=std::max(width,int(u.str().size()));
 for(const auto* fields:{&headers,&units}){out<<std::string(fields->values[0].bytes.data(),15);for(size_t i=1;i<fields->size();++i){std::string text(fields->values[i].bytes.data(),20);text.resize(width,' ');out<<'\t'<<text;}out<<'\n';}
}
void Dvr_WriteOutputs(const DriverData& d, double time, int step, const NativeState& state,
                      std::ofstream& text, FortranArray<double,2>& storage,
                      DriverTextFormatter& formatter, std::vector<double>& row) {
 if (!d.binary && !d.text) return;
 row.clear();
 for (const auto* field : {&state.y.writeoutput, &state.y.writeoutputforpe,
                           &state.y.writeoutputsep, &state.y.writeoutputnodes}) {
  row.insert(row.end(), field->values.begin(), field->values.end());
 }
 if (d.binary) std::copy(row.begin(), row.end(), &storage(1,step));
 if (d.text) formatter.write(text,time,row);
}
void Dvr_EndOutput(const DriverData& d,int written,const FortranArray<FixedString<20>,1>& h,const FortranArray<FixedString<20>,1>& u,std::ofstream& text,const FortranArray<double,2>& storage) {
 if(text.is_open())text.close();if(d.binary&&written>0){char message[4096];require(aa_host_binary((d.root+".outb").c_str(),int(storage.shape[0]),written,d.dt,reinterpret_cast<const char*>(h.data()),reinterpret_cast<const char*>(u.data()),storage.data(),message,sizeof(message))<4,message);}
}
struct Runtime {
 Runtime(){char message[256];require(aa_tipnois_runtime_initialize(message,sizeof(message))==0,message);}
 ~Runtime(){char message[256];aa_tipnois_runtime_finalize(message,sizeof(message));}
};
struct ContextOwner {void* context=aa_native_create();~ContextOwner(){aa_native_release(context);}};
}
int driver_main(int argc,char** argv) {
 require(argc>=2,"Usage: aeroacoustics_driver INPUT [--checkpoint FILE --stop-after STEP] [--resume FILE]");
 std::string flag=argv[1];for(auto& c:flag)c=char(std::toupper(static_cast<unsigned char>(c)));
 if(flag=="-H"){std::cout<<"AeroAcoustics_driver Kokkos C++\nUsage: aeroacoustics_driver [-h] [-v] INPUT [--checkpoint FILE --stop-after STEP] [--resume FILE]\n";return 0;}
 if(flag=="-V"){std::cout<<"AeroAcoustics_driver Kokkos C++ FP64\nRegistry SHA256: "<<AA_REGISTRY_SHA256<<"\n";return 0;}
 std::string checkpoint,resume;int stop_after=INT32_MAX;
 for(int i=2;i<argc;++i){require(i+1<argc,"Missing driver option value");std::string option=argv[i];std::string value=argv[++i];
  if(option=="--checkpoint")checkpoint=value;else if(option=="--resume")resume=value;else if(option=="--stop-after")stop_after=std::stoi(value);else throw std::invalid_argument("Unknown driver option");}
 Runtime runtime;DriverData data=ReadDriverInputFile(argv[1]);ContextOwner owner;require(owner.context,"Context allocation failed");auto& state=native_state(owner.context);DriverCheckpoint saved;
 int steps=int(std::ceil(data.tmax/data.dt));std::ofstream output;FortranArray<FixedString<20>,1> headers,units;
 if(resume.empty()) {char message[4096];require(aa_host_airfoil(owner.context,data.airfoil.c_str(),message,sizeof(message))<4,message);Init_AAmodule(state,data,native_airfoils(owner.context));}
 else {load_checkpoint(resume,saved);state=saved.state;require(state.step==0||std::abs(state.last_time/state.step-data.dt)<1e-12,"Restart driver DT changed");}
 driver_channels(state,headers,units);require(headers.size()>1,"AeroAcoustics module is not printing any outputs");
 if(data.binary){saved.storage.resize(int(headers.size())-1,steps);saved.storage.fill(-9999.9);
  if(!resume.empty()){DriverCheckpoint prior;load_checkpoint(resume,prior);for(int i=1;i<=std::min(state.step,steps);++i)for(int j=1;j<=saved.storage.shape[0];++j)saved.storage(j,i)=prior.storage(j,i);}}
 if(resume.empty())Dvr_InitializeOutputs(data,headers,units,output);else if(data.text){output.open(data.root+".out",std::ios::app);require(bool(output),"Cannot append driver output");}
 int written=state.step;
 DriverTextFormatter formatter(data.text?data.format:"");
 std::vector<double> row;
 if (data.binary || data.text) row.reserve(headers.size()-1);
 for(int step=state.step+1;step<=steps&&step<=stop_after;++step){double time=step*data.dt;SetInputsForAA(state,data);AA_CalcOutput(state,time);Dvr_WriteOutputs(data,time,step,state,output,saved.storage,formatter,row);AA_UpdateStates(state,time,step);written=step;}
 if(!checkpoint.empty()){saved.state=state;save_checkpoint(checkpoint,saved);}
 Dvr_EndOutput(data,written,headers,units,output,saved.storage);AA_End(state);std::cout<<"AeroAcoustics C++ driver completed "<<written<<" steps\n";return 0;
}
} // namespace openfast::aeroacoustics
int main(int argc,char** argv) {try{return openfast::aeroacoustics::driver_main(argc,argv);}catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}}

// SPDX-License-Identifier: Apache-2.0
#include "AeroAcousticsNative.hpp"
#include "SmallKernels.hpp"
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
namespace openfast::aeroacoustics {
namespace {
constexpr double pi=3.141592653589793238462643383279502884;
struct Records {
 std::ifstream input;std::string path;std::vector<std::string> consumed;size_t line_number=0;
 explicit Records(const std::string& name):input(name),path(name) {if(!input)throw std::runtime_error("Cannot open input file: "+name);}
 std::string line() {std::string text;if(!std::getline(input,text))throw std::runtime_error(path+": unexpected end at line "+std::to_string(line_number+1));++line_number;if(!text.empty()&&text.back()=='\r')text.pop_back();consumed.push_back(text);return text;}
 void skip(int n=1) {while(n--)line();}
 std::string token() {
  std::string text=line();size_t first=text.find_first_not_of(" \t");if(first==std::string::npos)throw std::runtime_error(path+": empty value");
  if(text[first]=='\''||text[first]=='\"') {char quote=text[first];std::string value;
   for(size_t i=first+1;i<text.size();++i){if(text[i]==quote){if(i+1<text.size()&&text[i+1]==quote){value+=quote;++i;}else return value;}else value+=text[i];}
   throw std::runtime_error("Unterminated input string");}
  size_t end=text.find_first_of(" \t,",first);return text.substr(first,end-first);
 }
 static double number(std::string token) {
  for(auto& c:token)if(c=='D'||c=='d')c='e';size_t count=0;double x=std::stod(token,&count);
  if(count!=token.size()||!std::isfinite(x))throw std::runtime_error("Invalid numeric input: "+token);return x;
 }
 double real() {return number(token());}
 int integer() {double x=real();if(std::floor(x)!=x||x<INT32_MIN||x>INT32_MAX)throw std::runtime_error("Invalid integer input");return int(x);}
 bool logical() {auto text=token();for(auto& c:text)c=char(std::toupper(static_cast<unsigned char>(c)));if(text=="TRUE"||text=="T"||text==".TRUE.")return true;if(text=="FALSE"||text=="F"||text==".FALSE.")return false;throw std::runtime_error("Invalid logical input");}
 std::vector<double> array(int n) {
  auto text=line();for(auto& c:text)if(c==',')c=' ';std::istringstream stream(text);std::vector<double> out;
  for(int i=0;i<n;++i){std::string part;if(!(stream>>part))throw std::runtime_error("Truncated input array");out.push_back(number(part));}return out;
 }
};
void check(bool condition,const std::string& message) {if(!condition)throw std::invalid_argument(message);}
std::string relative_to(const std::filesystem::path& base,const std::string& filename) {
 auto path=std::filesystem::path(filename);return (path.is_absolute()?path:base/path).lexically_normal().string();
}
double normalized_degrees(double value) {double a=value*pi/180.;a=std::fmod(a+pi,2.*pi);if(a<0.)a+=2.*pi;return (a-pi)*180./pi;}
void read_bl(const std::vector<AirfoilMetadata>& af,AA_InputFile& data,std::ofstream* echo) {
 for(size_t airfoil=0;airfoil<af.size();++airfoil) {
  Records file(af[airfoil].bl_file);file.skip(2);int nr=file.integer(),na=file.integer();
  check(nr>0&&na>0,"ReListBL and aoaListBL must be positive numbers.");
  if(airfoil==0) {
   for(auto* field:{&data.pres_dispthick,&data.suct_dispthick,&data.pres_blthick,&data.suct_blthick,&data.pres_cf,&data.suct_cf,&data.pres_edgevelrat,&data.suct_edgevelrat})field->resize(na,nr,int(af.size()));
   data.aoalistbl.resize(na);data.relistbl.resize(nr);
  }else check(data.pres_dispthick.shape[0]==na&&data.pres_dispthick.shape[1]==nr,"All aeroacoustics airfoils must have the same number of angles of attack and reynolds numbers");
  for(int re=1;re<=nr;++re) {
   double reynolds=file.real()*1.e6;
   if(airfoil==0){data.relistbl(re)=reynolds;if(re>1)check(reynolds>data.relistbl(re-1),"BL Reynolds Numbers must be entered in increasing order.");}
   else if(nr>1)check(equal_real(data.relistbl(re),reynolds),"All BL tables must have the same Reynolds Numbers.");
   file.skip(2);
   for(int aoa=1;aoa<=na;++aoa) {
    auto row=file.array(9);row[0]=normalized_degrees(row[0]);
    if(airfoil==0&&re==1){data.aoalistbl(aoa)=row[0];if(aoa>1)check(row[0]>data.aoalistbl(aoa-1),"BL angles must be entered in increasing order.");}
    else check(equal_real(data.aoalistbl(aoa),row[0]),"All BL tables must have the same angles of attack.");
    int a=int(airfoil)+1;data.suct_edgevelrat(aoa,re,a)=row[1];data.pres_edgevelrat(aoa,re,a)=row[2];
    data.suct_dispthick(aoa,re,a)=row[3];data.pres_dispthick(aoa,re,a)=row[4];data.suct_blthick(aoa,re,a)=row[5];data.pres_blthick(aoa,re,a)=row[6];
    data.suct_cf(aoa,re,a)=row[7];data.pres_cf(aoa,re,a)=row[8];
   }
  }
  if(data.iblunt==1){file.skip(2);data.bladeprops(int(airfoil)+1).teangle=file.real();data.bladeprops(int(airfoil)+1).tethick=file.real();}
  if(echo)for(const auto& text:file.consumed)*echo<<text<<'\n';
 }
}
std::string freq_text(double value) {std::ostringstream out;out<<value;return out.str();}
template<size_t N> void uniform(FortranArray<FixedString<N>,1>& values,const std::string& text) {for(auto& v:values.values)v=text;}
template<size_t N> void header(std::ostream& out,const FortranArray<FixedString<N>,1>& fields,const char* prefix) {
 out<<prefix;for(const auto& field:fields.values)out<<'\t'<<std::string(field.bytes.data(),N);out<<'\n';
}
std::string scientific(double value) {
 char buffer[64];std::snprintf(buffer,sizeof(buffer),"%.6E",value);
 std::string text=buffer;auto pos=text.find('E');if(pos!=std::string::npos&&text.size()-pos==4)text.insert(pos+2,"0");
 if(text.size()<15)text.insert(0,15-text.size(),' ');return text;
}
void output_line(std::ostream& file,double time,const FortranArray<double,1>& values) {
 char buffer[128];int n=std::snprintf(buffer,sizeof(buffer),"%15.4f",time);
 if(n<0||size_t(n)>=sizeof(buffer))throw std::runtime_error("Acoustic time field overflow");
 std::string row(buffer,size_t(n));row.reserve((values.size()+1)*16);
 for(auto value:values.values){row+='\t';row+=scientific(value);}row+='\n';
 file.write(row.data(),std::streamsize(row.size()));
}
}
AA_InputFile ReadInputFiles(const std::string& path,const std::vector<AirfoilMetadata>& af,double interval,const std::string& root) {
 Records file(path);AA_InputFile d;file.skip();d.ftitle=file.line();file.skip();bool echo=file.logical();
 auto dt=file.token();std::string upper=dt;for(auto& c:upper)c=char(std::toupper(static_cast<unsigned char>(c)));
 d.dt_aa=upper=="DEFAULT"?interval:Records::number(dt);
 check(interval>0.&&equal_real(d.dt_aa,std::round(d.dt_aa/interval)*interval),"The Aeroacoustics input DT_AA must be a multiple of DTAero.");
 d.aastart=file.real();d.aa_bl_prcntge=file.integer();file.skip();
 d.iinflow=file.integer();d.ticalcmeth=file.integer();d.ti=file.real();d.avgv=file.real();d.lturb=file.real();
 d.iturb=file.integer();d.x_blmethod=file.integer();d.itrip=file.integer();d.ilam=file.integer();d.itip=file.integer();d.round=file.logical();d.alprat=file.real();d.iblunt=file.integer();
 file.skip();auto observer=relative_to(std::filesystem::path(path).parent_path(),file.token());Records locations(observer);
 d.nrobsloc=locations.integer();check(d.nrobsloc>0,"NrObsLoc must be a positive number");locations.skip();d.obsxyz.resize(3,d.nrobsloc);
 for(int i=1;i<=d.nrobsloc;++i){auto row=locations.array(3);std::copy_n(row.data(),3,&d.obsxyz(1,i));}
 file.skip();d.aweightflag=file.logical();d.nroutfile=file.integer();check(d.nroutfile>=1&&d.nroutfile<=4,"NrOutFile must be a value between 1 and 4.");
 auto base=file.token(),caps=base;for(auto& c:caps)c=char(std::toupper(static_cast<unsigned char>(c)));
 if(caps.rfind("DEFAULT",0)==0)base=root;else base=relative_to(std::filesystem::path(root).parent_path(),base);
 for(int i=d.nroutfile;i>=1;--i)d.aaoutfile(i)=base+std::to_string(i)+".out";
 std::ofstream echo_file;if(echo) {echo_file.open(root+".ech");check(bool(echo_file),"Cannot create echo output");echo_file<<"AeroAcoustics input echo\n";for(const auto& line:file.consumed)echo_file<<line<<'\n';for(const auto& line:locations.consumed)echo_file<<line<<'\n';}
 d.bladeprops.resize(int(af.size()));if(d.iturb==2||d.x_blmethod==2||d.iblunt==1)read_bl(af,d,echo?&echo_file:nullptr);
 return d;
}
void ValidateInputData(const AA_InputFile& d,int blades) {
 check(blades>=1&&blades<=3,"Number of blades must be between 1 and 3.");check(d.dt_aa>0.,"DT_AA must be greater than zero.");
 check(d.iblunt==0||d.iblunt==1,"IBLUNT must be 0 or 1.");check(d.ilam==0||d.ilam==1,"ILAM must be 0 or 1.");check(d.itip==0||d.itip==1,"ITIP must be 0 or 1.");
 check(d.itrip>=0&&d.itrip<=2,"ITRIP must be 0, 1 or 2.");check(d.iturb>=0&&d.iturb<=2,"ITURB must be 0, 1 or 2.");
 check(d.iinflow>=0&&d.iinflow<=3,"IInflow must be 0, 1, 2 or 3.");check(d.ticalcmeth==1||d.ticalcmeth==2,"TICalcMeth must be 1 or 2.");
 check(d.x_blmethod==1||d.x_blmethod==2,"X_BLMethod must be 1 or 2.");check(d.nrobsloc>0,"Number of Observer Locations should be greater than zero");
 check(d.nroutfile>=1&&d.nroutfile<=4,"NrOutFile must be 1, 2, 3 or 4.");check(d.aa_bl_prcntge>=0&&d.aa_bl_prcntge<=100,"AA_Bl_Prcntge must be between 0 and 100%.");
}
void AA_SetInitOut(NativeState& s) {
 auto& p=s.p;auto& h=s.initout;h.writeoutputhdr.resize(p.numoutsall(1));h.writeoutputunt.resize(p.numoutsall(1));
 for(int o=1;o<=p.nrobsloc;++o){h.writeoutputhdr(o)="Obs"+std::to_string(o);h.writeoutputunt(o)="OASPL";}
 if(p.nroutfile>1){h.writeoutputhdrforpe.resize(p.numoutsall(2));h.writeoutputuntforpe.resize(p.numoutsall(2));int index=0;
  for(int o=1;o<=p.nrobsloc;++o)for(double f:p.freqlist.values)h.writeoutputhdrforpe(++index)="Obs"+std::to_string(o)+"_Freq"+freq_text(f);
  uniform(h.writeoutputuntforpe,p.aweightflag?"SPL_A":"SPL");}
 if(p.nroutfile>2){h.writeoutputhdrsep.resize(p.numoutsall(3));h.writeoutputuntsep.resize(p.numoutsall(3));int index=0;
  for(int o=1;o<=p.nrobsloc;++o)for(double f:p.freqlist.values)for(int m=1;m<=7;++m)h.writeoutputhdrsep(++index)="Obs"+std::to_string(o)+"_Freq"+freq_text(f)+"_Type"+std::to_string(m);
  uniform(h.writeoutputuntsep,p.aweightflag?"SPL_A":"SPL");}
 if(p.nroutfile>3){h.writeoutputhdrnodes.resize(p.numoutsall(4));h.writeoutputuntnodes.resize(p.numoutsall(4));int index=0;
  for(int b=1;b<=p.numblades;++b)for(int n=1;n<=p.numblnds;++n)for(int o=1;o<=p.nrobsloc;++o) {
   std::ostringstream prefix;prefix<<"AB"<<b<<"N"<<std::setw(3)<<std::setfill('0')<<n;h.writeoutputhdrnodes(++index)=prefix.str()+"Obs"+std::to_string(o);
  }uniform(h.writeoutputuntnodes,"SPL");}
}
void AA_InitializeOutputFile(NativeState& s) {
 auto& p=s.p;auto& h=s.initout;p.unoutfile.fill(-1);
 for(int i=1;i<=p.nroutfile;++i) {
  std::ofstream file(p.outputfiles(i).str());check(bool(file),"Cannot create acoustic output: "+p.outputfiles(i).str());
  file<<"\nPredictions were generated using AA AeroAcoustics Kokkos C++\n\nNumber of observers      :"<<p.nrobsloc;
  if(i==2||i==3)file<<";  Number of frequencies    :"<<p.freqlist.size();
  if(i==3)file<<"; 1-LBL 2-TBLPres 3-TBLSuc 4-Sep  5-BLUNT 6-TIP 7-Inflow";
  if(i==4)file<<";  Number of blades         :"<<p.numblades<<";     Number of nodes per blade:"<<p.numblnds;
  file<<"\nDescription from AA input file, line2: "<<p.ftitle.str()<<"\n\n";
  if(i==1){header(file,h.writeoutputhdr,"     Time           ");header(file,h.writeoutputunt,"      (s)           ");}
  if(i==2){header(file,h.writeoutputhdrforpe,"     Time           ");header(file,h.writeoutputuntforpe,"      (s)           ");}
  if(i==3){header(file,h.writeoutputhdrsep,"     Time           ");header(file,h.writeoutputuntsep,"      (s)           ");}
  if(i==4){header(file,h.writeoutputhdrnodes,"     Time           ");header(file,h.writeoutputuntnodes,"      (s)           ");}
  p.unoutfile(i)=i;
 }
}
void AA_WriteOutputLine(const NativeState& s,double time) {
 const FortranArray<double,1>* arrays[4]={&s.y.writeoutput,&s.y.writeoutputforpe,&s.y.writeoutputsep,&s.y.writeoutputnodes};
 for(int i=1;i<=s.p.nroutfile;++i) {
  check(s.p.unoutfile(i)>0,"Acoustic output is closed");
  std::ofstream file(s.p.outputfiles(i).str(),std::ios::app);check(bool(file),"Cannot append acoustic output");output_line(file,time,*arrays[i-1]);
 }
}
} // namespace openfast::aeroacoustics

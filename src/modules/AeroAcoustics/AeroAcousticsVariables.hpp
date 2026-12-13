// SPDX-License-Identifier: Apache-2.0
#ifndef OPENFAST_AA_VARIABLES_HPP
#define OPENFAST_AA_VARIABLES_HPP
#include <AeroAcousticsTypes.hpp>
namespace openfast::aeroacoustics {
struct NativeVariable {int number,first,last,lower,upper,j=1,k=1,m=1;};
inline FixedString<32> AA_InputFieldName(int number) {
 switch(number){case AA_u_RotGtoL:return std::string("u%RotGtoL");case AA_u_AeroCent_G:return std::string("u%AeroCent_G");
  case AA_u_Vrel:return std::string("u%Vrel");case AA_u_AoANoise:return std::string("u%AoANoise");case AA_u_Inflow:return std::string("u%Inflow");default:return std::string("Unknown Field");}
}
inline FixedString<32> AA_OutputFieldName(int number) {
 switch(number){case AA_y_WriteOutputForPE:return std::string("y%WriteOutputForPE");case AA_y_WriteOutput:return std::string("y%WriteOutput");
  case AA_y_WriteOutputSep:return std::string("y%WriteOutputSep");case AA_y_WriteOutputNodes:return std::string("y%WriteOutputNodes");default:return std::string("Unknown Field");}
}
inline void* AA_InputMeshPointer(const AA_InputType&,int) {return nullptr;}
inline void* AA_OutputMeshPointer(const AA_OutputType&,int) {return nullptr;}
template<class U> inline decltype(auto) variable_input(U& u,const NativeVariable& v,int i) {
 switch(v.number){case AA_u_RotGtoL:return u.rotgtol(i,v.j,v.k,v.m);case AA_u_AeroCent_G:return u.aerocent_g(i,v.j,v.k);
  case AA_u_Vrel:return u.vrel(i,v.j);case AA_u_AoANoise:return u.aoanoise(i,v.j);case AA_u_Inflow:return u.inflow(i,v.j,v.k);default:throw std::out_of_range("Unknown input variable");}
}
template<class Y> inline decltype(auto) variable_output(Y& y,const NativeVariable& v,int i) {
 switch(v.number){case AA_y_WriteOutputForPE:return y.writeoutputforpe(i);case AA_y_WriteOutput:return y.writeoutput(i);
  case AA_y_WriteOutputSep:return y.writeoutputsep(i);case AA_y_WriteOutputNodes:return y.writeoutputnodes(i);default:throw std::out_of_range("Unknown output variable");}
}
inline void variable_extent(const NativeVariable& v,const std::vector<double>& values) {
 if(v.first<1||v.last<v.first-1||size_t(v.last)>values.size())throw std::out_of_range("Variable output extent");
}
inline void AA_VarPackInput(const NativeVariable& v,const AA_InputType& u,std::vector<double>& values) {
 variable_extent(v,values);bool known=v.number>=AA_u_RotGtoL&&v.number<=AA_u_Inflow;
 if(known&&v.last-v.first!=v.upper-v.lower)throw std::invalid_argument("Input slice shape mismatch");
 for(int j=v.first;j<=v.last;++j)values[j-1]=known?variable_input(u,v,v.lower+j-v.first):0.;
}
inline void AA_VarUnpackInput(const NativeVariable& v,const std::vector<double>& values,AA_InputType& u) {
 variable_extent(v,values);if(v.number<AA_u_RotGtoL||v.number>AA_u_Inflow)return;
 if(v.last-v.first!=v.upper-v.lower)throw std::invalid_argument("Input slice shape mismatch");
 for(int j=v.first;j<=v.last;++j)variable_input(u,v,v.lower+j-v.first)=values[j-1];
}
inline void AA_VarPackOutput(const NativeVariable& v,const AA_OutputType& y,std::vector<double>& values) {
 variable_extent(v,values);bool known=v.number>=AA_y_WriteOutputForPE&&v.number<=AA_y_WriteOutputNodes;
 if(known&&v.last-v.first!=v.upper-v.lower)throw std::invalid_argument("Output slice shape mismatch");
 for(int j=v.first;j<=v.last;++j)values[j-1]=known?variable_output(y,v,v.lower+j-v.first):0.;
}
inline void AA_VarUnpackOutput(const NativeVariable& v,const std::vector<double>& values,AA_OutputType& y) {
 variable_extent(v,values);if(v.number<AA_y_WriteOutputForPE||v.number>AA_y_WriteOutputNodes)return;
 if(v.last-v.first!=v.upper-v.lower)throw std::invalid_argument("Output slice shape mismatch");
 for(int j=v.first;j<=v.last;++j)variable_output(y,v,v.lower+j-v.first)=values[j-1];
}
inline void AA_VarsPackInput(const std::vector<NativeVariable>& vars,const AA_InputType& u,std::vector<double>& values){for(const auto& v:vars)AA_VarPackInput(v,u,values);}
inline void AA_VarsUnpackInput(const std::vector<NativeVariable>& vars,const std::vector<double>& values,AA_InputType& u){for(const auto& v:vars)AA_VarUnpackInput(v,values,u);}
inline void AA_VarsPackOutput(const std::vector<NativeVariable>& vars,const AA_OutputType& y,std::vector<double>& values){for(const auto& v:vars)AA_VarPackOutput(v,y,values);}
inline void AA_VarsUnpackOutput(const std::vector<NativeVariable>& vars,const std::vector<double>& values,AA_OutputType& y){for(const auto& v:vars)AA_VarUnpackOutput(v,values,y);}
} // namespace openfast::aeroacoustics
#endif

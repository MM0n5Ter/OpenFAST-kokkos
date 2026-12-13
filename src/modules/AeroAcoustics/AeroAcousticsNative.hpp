// SPDX-License-Identifier: Apache-2.0
#ifndef OPENFAST_AA_NATIVE_HPP
#define OPENFAST_AA_NATIVE_HPP
#include "AeroAcousticsArchive.hpp"
#include <filesystem>
namespace openfast::aeroacoustics {
// The original private diagnostic contains comments only and has no effects.
inline void Aero_Tests() {}
struct AirfoilMetadata {
 std::vector<double> x,y;std::string bl_file;double stall_radians=0.;int tables=1,coordinate_count=-1;
};
struct NativeState {
 AA_InitInputType init;AA_InitOutputType initout;AA_InputFile input_file;
 AA_InputType u;AA_ParameterType p;AA_DiscreteStateType xd;
 AA_OtherStateType other;AA_OutputType y;AA_MiscVarType m;
 double last_time=0.;int32_t step=0;
 template<class V> void visit(V&& v) {
  v("init",init);v("initout",initout);v("input_file",input_file);v("u",u);v("p",p);
  v("xd",xd);v("other",other);v("y",y);v("m",m);v("last_time",last_time);v("step",step);
 }
 template<class V> void visit(V&& v) const {
  v("init",init);v("initout",initout);v("input_file",input_file);v("u",u);v("p",p);
  v("xd",xd);v("other",other);v("y",y);v("m",m);v("last_time",last_time);v("step",step);
 }
};
AA_InputFile ReadInputFiles(const std::string& path,const std::vector<AirfoilMetadata>& airfoils,double interval,const std::string& root);
void ValidateInputData(const AA_InputFile& data,int blades);
void AA_SetInitOut(NativeState& state);
void AA_InitializeOutputFile(NativeState& state);
void AA_WriteOutputLine(const NativeState& state,double time);
void SetParameters(NativeState& state,const std::vector<AirfoilMetadata>& airfoils);
void Init_u(NativeState& state);void Init_y(NativeState& state);
void Init_MiscVars(NativeState& state);void Init_states(NativeState& state);
void AA_Init(NativeState& state,const std::vector<AirfoilMetadata>& airfoils,double interval);
void Calc_LE_Location_Array(NativeState& state);void CalcObserve(NativeState& state);
void BL_Param_Interp(NativeState& state,double velocity,double alpha,double chord,int airfoil);
void CalcAeroAcousticsOutput(NativeState& state);void Calc_WriteOutput(NativeState& state);
void AA_UpdateStates(NativeState& state,double time,int step);
void AA_CalcOutput(NativeState& state,double time,bool write_files=true);
void AA_End(NativeState& state);
NativeState& native_state(void* context);
const std::vector<AirfoilMetadata>& native_airfoils(void* context);
} // namespace openfast::aeroacoustics
#endif

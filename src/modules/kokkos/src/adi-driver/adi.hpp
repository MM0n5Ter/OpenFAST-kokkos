// Unit adi-driver S1: C API of AeroDyn_Inflow.f90 in C++ (adi.cpp, tests/adi-driver/unit.md).
// Every `void*` is the address of a Fortran object (ofk_handle). errMsg is a Fortran character
// variable of lmsg characters, blank padded. uh is an array of nu handles of ADI_InputType (u(:)).
#ifndef OFK_ADI_HPP
#define OFK_ADI_HPP
#ifdef __cplusplus
extern "C" {
#endif
int ofk_adi_enabled(void);  // 0 when OFK_ADI=fortran: the pin's Fortran bodies
void ofk_adi_Init(void* InitInp, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                  double* interval, void* InitOut, int* errStat, char* errMsg, int lmsg);
void ofk_adi_ReInit(void* p, void* x, void* xd, void* z, void* o, void* m, double* interval, int* errStat,
                    char* errMsg, int lmsg);
void ofk_adi_End(void* const* uh, int nu, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                 int* errStat, char* errMsg, int lmsg);
void ofk_adi_UpdateStates(double t, int n, void* const* uh, int nu, const double* utimes, int nt, void* p, void* x,
                          void* xd, void* z, void* o, void* m, int* errStat, char* errMsg, int lmsg);
void ofk_adi_CalcOutput(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                        int* errStat, char* errMsg, int lmsg);
void ofk_adi_Init_MeshMap(void* FED, void* p, void* uAD, int* errStat, char* errMsg, int lmsg);
void ofk_adi_Set_Inputs(void* u, void* FED, int* errStat, char* errMsg, int lmsg);
#ifdef __cplusplus
}
#endif
#endif

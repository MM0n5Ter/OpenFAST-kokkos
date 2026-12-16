// Unit ad-glue: C API of the per-step glue of AeroDyn.f90 (ad_glue.cpp, tests/ad-glue/unit.md).
// Every `void*` is the address of a Fortran object (ofk_handle). errMsg is a Fortran character
// variable of lmsg characters, blank padded. needWrite: -1 when the optional argument is absent.
#ifndef OFK_AD_GLUE_HPP
#define OFK_AD_GLUE_HPP
#ifdef __cplusplus
extern "C" {
#endif
int ofk_adg_enabled(void);      // 0 when OFK_ADG=fortran: the pin's Fortran glue
int ofk_adg_adw_enabled(void);  // 0 when OFK_ADW=fortran (unit ad-wind)
void ofk_adg_AD_CalcOutput(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                           int needWrite, int* errStat, char* errMsg, int lmsg);
void ofk_adg_RotCalcOutput(double t, void* u, void* RotInflow, void* GSInflow, void* p, void* pAD, void* x, void* xd,
                           void* z, void* o, void* y, void* m, void* mAD, int iRot, int needWrite, int* errStat,
                           char* errMsg, int lmsg);
void ofk_adg_RotWriteOutputs(double t, void* u, void* RotInflow, void* p, void* pAD, void* x, void* xd, void* z,
                             void* o, void* y, void* m, void* mAD, int iRot, int* errStat, char* errMsg, int lmsg);
void ofk_adg_SetInputs(double t, void* p, void* pAD, void* u, void* RotInflow, void* GSInflow, void* m, int indx,
                       int* errStat, char* errMsg, int lmsg);
void ofk_adg_AD_CalcConstrStateResidual(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* m,
                                        void* zres, int* errStat, char* errMsg, int lmsg);
void ofk_adg_RotCalcConstrStateResidual(double t, void* u, void* RotInflow, void* GSInflow, void* p, void* pAD,
                                        void* x, void* xd, void* z, void* o, void* m, void* zres, int* errStat,
                                        char* errMsg, int lmsg);
void ofk_adg_RotCalcContStateDeriv(double t, void* u, void* RotInflow, void* GSInflow, void* p, void* pAD, void* x,
                                   void* xd, void* z, void* o, void* m, void* dxdt, int* errStat, char* errMsg,
                                   int lmsg);
#ifdef __cplusplus
}
#endif
#endif

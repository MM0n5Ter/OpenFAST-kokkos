// Unit olaf-rest, sub-unit S1 fvw-step-glue: C API of the per-step glue of FVW.f90 in plain C++ (fvw_glue.cpp,
// tests/olaf-rest/unit.md). Every `void*` is the address of a Fortran object (ofk_handle). u1/AF1 are the first
// elements of the contiguous arrays u(:) and AFInfo(:) (nU, nAF elements); utimes has nUt elements. errMsg is a
// Fortran character variable of lmsg characters, blank padded.
#ifndef OFK_FVW_GLUE_HPP
#define OFK_FVW_GLUE_HPP
#ifdef __cplusplus
extern "C" {
#endif
int ofk_fvwg_enabled(void);  // 0 when OFK_FVWG=fortran: the pin's Fortran glue
void ofk_fvwg_UpdateStates(double t, int n, void* u1, int nU, const double* utimes, int nUt, void* p, void* x, void* xd,
                           void* z, void* o, void* AF1, int nAF, void* m, int* errStat, char* errMsg, int lmsg);
void ofk_fvwg_CalcConstrStateResidual(double t, void* u, void* p, void* x, void* xd, void* zg, void* o, void* m,
                                      void* zout, void* AF1, int nAF, int iLabel, int* errStat, char* errMsg,
                                      int lmsg);
void ofk_fvwg_CalcOutput(double t, void* u, void* p, void* x, void* xd, void* z, void* o, void* y, void* m,
                         int* errStat, char* errMsg, int lmsg);
#ifdef __cplusplus
}
#endif
#endif

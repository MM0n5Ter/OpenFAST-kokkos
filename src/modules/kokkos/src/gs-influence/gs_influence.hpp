// Unit gs-influence (aerodyn-step S3): C API of the general-support-structure (GS) influence on the blade inflow
// (AeroDyn GSInfl) and of the GS drag loads (ADGS_CalcOutput). Card: tests/gs-influence/unit.md.
//
// Member tables, flattened by the Fortran shim per call (content-checked against the handle's copy, A7):
//   memOff(nMem+1): 0-based start of member m's slots; member m has memOff[m+1]-memOff[m] = NElements+1 slots;
//   nodeIdx(slots) = Members(m)%NodeIndx (1-based GSMotion node), R/Cd/TI(slots) = Members(m)%R/Cd/TI.
// GS node arrays (3,nNodes): gsPos = GSMotion%Position, gsDisp = TranslationDisp (double in both builds),
// gsInflow = GSInflow%InflowVel, gsVel = TranslationVel.
// consts = [the literal 0.1 as the caller compiles it, TwoPi, PiBy2].
//
// ofk_gs_infl_*: pts(3,nPts) = blade node Position + TranslationDisp in (k, j) order; inflow(3,nPts) ACCUMULATES
//   the GS disturbance (the pin's add into m%DisturbedInflow); clr(nPts) = m%GSClrnc; *firstStrike = 0, or the
//   1-based index of the first point (in point order) with a GS strike: there clr is the partial minimum and
//   inflow is not written; points after it are computed but the caller must not use them (the pin returns).
//   Returns 0; -2 for tables the pin cannot run (a member with < 2 nodes, a node index outside 1..nNodes);
//   -1 on an internal error.
// ofk_gs_load_*: force(3,nLoad) ACCUMULATES the drag loads (the caller zeroes Force and Moment first, as the
//   pin does). Returns 0, -2 (node index outside 1..min(nNodes,nLoad)), -1.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

int ofk_gs_enabled(void);

int ofk_gs_infl_r8(const void* key, int nNodes, int nMem, const int* memOff, const int* nodeIdx, const double* R,
                   const double* Cd, const double* TI, const double* gsPos, const double* gsDisp,
                   const double* gsInflow, const double* gsVel, int gsPotent, int gsShadow, const double* consts,
                   int nPts, const double* pts, double* inflow, double* clr, int* firstStrike);
int ofk_gs_infl_r4(const void* key, int nNodes, int nMem, const int* memOff, const int* nodeIdx, const float* R,
                   const float* Cd, const float* TI, const float* gsPos, const double* gsDisp, const float* gsInflow,
                   const float* gsVel, int gsPotent, int gsShadow, const float* consts, int nPts, const float* pts,
                   float* inflow, float* clr, int* firstStrike);

int ofk_gs_load_r8(const void* key, int nNodes, int nMem, const int* memOff, const int* nodeIdx, const double* R,
                   const double* Cd, const double* TI, const double* gsPos, const double* gsDisp,
                   const double* gsInflow, const double* gsVel, double density, int nLoad, double* force);
int ofk_gs_load_r4(const void* key, int nNodes, int nMem, const int* memOff, const int* nodeIdx, const float* R,
                   const float* Cd, const float* TI, const float* gsPos, const double* gsDisp, const float* gsInflow,
                   const float* gsVel, float density, int nLoad, float* force);

void ofk_gs_free(const void* key);

// test hooks: mode (0 strict, 1 fast, <0 environment), parMin (point x member-slot pairs from which the host
// parallel_for is used; 0 = always; <0 environment), nMin (device path from this many points; 0 off; <0 env)
void ofk_gs_set_variant(int mode, long long parMin, long long nMin);
int ofk_gs_stats(const void* key, int rk, long long* nAlloc, long long* nRefresh, long long* nCalls,
                 long long* nDevice);

#ifdef __cplusplus
}
#endif

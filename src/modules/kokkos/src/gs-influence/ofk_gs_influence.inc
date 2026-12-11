! Unit gs-influence: Fortran interfaces of the C API (gs_influence.hpp). An interface block to #include in the
! specification part of a module that has
!    use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
! (the AeroDyn.f90 overlay in the shim phase, and tests/gs-influence/gs_shim_l0.f90). The include directory is
! ofk_kernels' public one, so `#include "gs-influence/ofk_gs_influence.inc"` works in every target that links
! ofk_kernels. Explicit-shape (*) dummies: the compiler packs non-contiguous actuals and copies inout ones back.
   interface
      integer(c_int) function ofk_gs_enabled() bind(C, name='ofk_gs_enabled')
         import :: c_int
      end function ofk_gs_enabled
      integer(c_int) function ofk_gs_infl_r8(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow, &
            gsVel, gsPotent, gsShadow, consts, nPts, pts, inflow, clr, firstStrike) bind(C, name='ofk_gs_infl_r8')
         import :: c_int, c_double
         type(*),        intent(in)    :: key              ! the GSParameterType (p_AD%GS)
         integer(c_int), value         :: nNodes, nMem, gsPotent, gsShadow, nPts
         integer(c_int), intent(in)    :: memOff(*), nodeIdx(*)
         real(c_double), intent(in)    :: R(*), Cd(*), TI(*)
         real(c_double), intent(in)    :: gsPos(3,*), gsDisp(3,*), gsInflow(3,*), gsVel(3,*), consts(3), pts(3,*)
         real(c_double), intent(inout) :: inflow(3,*)
         real(c_double), intent(out)   :: clr(*)
         integer(c_int), intent(out)   :: firstStrike
      end function ofk_gs_infl_r8
      integer(c_int) function ofk_gs_infl_r4(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow, &
            gsVel, gsPotent, gsShadow, consts, nPts, pts, inflow, clr, firstStrike) bind(C, name='ofk_gs_infl_r4')
         import :: c_int, c_float, c_double
         type(*),        intent(in)    :: key
         integer(c_int), value         :: nNodes, nMem, gsPotent, gsShadow, nPts
         integer(c_int), intent(in)    :: memOff(*), nodeIdx(*)
         real(c_float),  intent(in)    :: R(*), Cd(*), TI(*)
         real(c_float),  intent(in)    :: gsPos(3,*)
         real(c_double), intent(in)    :: gsDisp(3,*)
         real(c_float),  intent(in)    :: gsInflow(3,*), gsVel(3,*), consts(3), pts(3,*)
         real(c_float),  intent(inout) :: inflow(3,*)
         real(c_float),  intent(out)   :: clr(*)
         integer(c_int), intent(out)   :: firstStrike
      end function ofk_gs_infl_r4
      integer(c_int) function ofk_gs_load_r8(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow, &
            gsVel, density, nLoad, force) bind(C, name='ofk_gs_load_r8')
         import :: c_int, c_double
         type(*),        intent(in)    :: key
         integer(c_int), value         :: nNodes, nMem, nLoad
         integer(c_int), intent(in)    :: memOff(*), nodeIdx(*)
         real(c_double), intent(in)    :: R(*), Cd(*), TI(*)
         real(c_double), intent(in)    :: gsPos(3,*), gsDisp(3,*), gsInflow(3,*), gsVel(3,*)
         real(c_double), value         :: density
         real(c_double), intent(inout) :: force(3,*)
      end function ofk_gs_load_r8
      integer(c_int) function ofk_gs_load_r4(key, nNodes, nMem, memOff, nodeIdx, R, Cd, TI, gsPos, gsDisp, gsInflow, &
            gsVel, density, nLoad, force) bind(C, name='ofk_gs_load_r4')
         import :: c_int, c_float, c_double
         type(*),        intent(in)    :: key
         integer(c_int), value         :: nNodes, nMem, nLoad
         integer(c_int), intent(in)    :: memOff(*), nodeIdx(*)
         real(c_float),  intent(in)    :: R(*), Cd(*), TI(*)
         real(c_float),  intent(in)    :: gsPos(3,*)
         real(c_double), intent(in)    :: gsDisp(3,*)
         real(c_float),  intent(in)    :: gsInflow(3,*), gsVel(3,*)
         real(c_float),  value         :: density
         real(c_float),  intent(inout) :: force(3,*)
      end function ofk_gs_load_r4
      subroutine ofk_gs_free(key) bind(C, name='ofk_gs_free')
         type(*), intent(in) :: key
      end subroutine ofk_gs_free
      subroutine ofk_gs_set_variant(mode, parMin, nMin) bind(C, name='ofk_gs_set_variant')
         import :: c_int, c_long_long
         integer(c_int),       value :: mode
         integer(c_long_long), value :: parMin, nMin
      end subroutine ofk_gs_set_variant
      integer(c_int) function ofk_gs_stats(key, rk, nAlloc, nRefresh, nCalls, nDevice) bind(C, name='ofk_gs_stats')
         import :: c_int, c_long_long
         type(*),              intent(in)  :: key
         integer(c_int),       value       :: rk
         integer(c_long_long), intent(out) :: nAlloc, nRefresh, nCalls, nDevice
      end function ofk_gs_stats
   end interface

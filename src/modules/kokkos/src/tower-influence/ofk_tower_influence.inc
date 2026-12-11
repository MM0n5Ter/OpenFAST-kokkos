! Unit tower-influence: Fortran interfaces of the C API (tower_influence.hpp). An interface block to
! #include in the specification part of a module that has
!    use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
! (the AeroDyn.f90 overlay in the shim phase, and tests/tower-influence/twr_shim_l0.f90). The include
! directory is ofk_kernels' public one, so `#include "tower-influence/ofk_tower_influence.inc"` works in
! every target that links ofk_kernels. Explicit-shape (*) dummies: the compiler packs non-contiguous
! actuals (sections, Orientation(3,:,:)) and copies inout ones back.
   interface
      integer(c_int) function ofk_twr_enabled() bind(C, name='ofk_twr_enabled')
         import :: c_int
      end function ofk_twr_enabled
      integer(c_int) function ofk_twr_infl_r8(key, nTwr, nElem, elemNodes, twrPos, twrDisp, twrOri3, twrInflow, &
            twrVel, twrDiam, twrCd, twrTI, twrPotent, twrShadow, consts, nPts, pts, inflow, clr) bind(C, name='ofk_twr_infl_r8')
         import :: c_int, c_double
         type(*),        intent(in)            :: key              ! the instance's RotParameterType
         integer(c_int), value                 :: nTwr, nElem, twrPotent, twrShadow, nPts
         integer(c_int), intent(in)            :: elemNodes(2,*)
         real(c_double), intent(in)            :: twrPos(3,*), twrDisp(3,*), twrOri3(3,*), twrInflow(3,*), twrVel(3,*)
         real(c_double), intent(in)            :: twrDiam(*), twrCd(*), twrTI(*), consts(3), pts(3,*)
         real(c_double), intent(inout)         :: inflow(3,*)
         real(c_double), intent(out), optional :: clr(*)
      end function ofk_twr_infl_r8
      integer(c_int) function ofk_twr_infl_r4(key, nTwr, nElem, elemNodes, twrPos, twrDisp, twrOri3, twrInflow, &
            twrVel, twrDiam, twrCd, twrTI, twrPotent, twrShadow, consts, nPts, pts, inflow, clr) bind(C, name='ofk_twr_infl_r4')
         import :: c_int, c_float, c_double
         type(*),        intent(in)            :: key
         integer(c_int), value                 :: nTwr, nElem, twrPotent, twrShadow, nPts
         integer(c_int), intent(in)            :: elemNodes(2,*)
         real(c_float),  intent(in)            :: twrPos(3,*)
         real(c_double), intent(in)            :: twrDisp(3,*), twrOri3(3,*)
         real(c_float),  intent(in)            :: twrInflow(3,*), twrVel(3,*)
         real(c_float),  intent(in)            :: twrDiam(*), twrCd(*), twrTI(*), consts(3), pts(3,*)
         real(c_float),  intent(inout)         :: inflow(3,*)
         real(c_float),  intent(out), optional :: clr(*)
      end function ofk_twr_infl_r4
      subroutine ofk_twr_skew_r8(n, inflow, xhat) bind(C, name='ofk_twr_skew_r8')
         import :: c_int, c_double
         integer(c_int), value         :: n
         real(c_double), intent(inout) :: inflow(3,*)
         real(c_double), intent(in)    :: xhat(3)
      end subroutine ofk_twr_skew_r8
      subroutine ofk_twr_skew_r4(n, inflow, xhat) bind(C, name='ofk_twr_skew_r4')
         import :: c_int, c_float, c_double
         integer(c_int), value         :: n
         real(c_float),  intent(inout) :: inflow(3,*)
         real(c_double), intent(in)    :: xhat(3)
      end subroutine ofk_twr_skew_r4
      subroutine ofk_twr_free(key) bind(C, name='ofk_twr_free')
         type(*), intent(in) :: key
      end subroutine ofk_twr_free
      subroutine ofk_twr_set_variant(mode, parMin, nMin) bind(C, name='ofk_twr_set_variant')
         import :: c_int, c_long_long
         integer(c_int),       value :: mode
         integer(c_long_long), value :: parMin, nMin
      end subroutine ofk_twr_set_variant
      integer(c_int) function ofk_twr_stats(key, rk, nAlloc, nRefresh, nCalls, nDevice) bind(C, name='ofk_twr_stats')
         import :: c_int, c_long_long
         type(*),              intent(in)  :: key
         integer(c_int),       value       :: rk
         integer(c_long_long), intent(out) :: nAlloc, nRefresh, nCalls, nDevice
      end function ofk_twr_stats
   end interface

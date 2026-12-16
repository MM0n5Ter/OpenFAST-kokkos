! Unit ad-glue: Fortran interfaces of the C API (ad_glue.hpp). An interface block to #include in the specification
! part of module AeroDyn (the overlay): `#include "ad-glue/ofk_ad_glue.inc"`. Needs c_int, c_double, c_ptr, c_char.
! Handles are ofk_handle(x) (AeroDyn_Views). errMsg is the routine's own ErrMsg, lmsg = len(ErrMsg).
   interface
      integer(c_int) function ofk_adg_enabled() bind(C, name='ofk_adg_enabled')
         import :: c_int
      end function ofk_adg_enabled
      subroutine ofk_adg_AD_CalcOutput(t, u, p, x, xd, z, o, y, m, needWrite, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adg_AD_CalcOutput')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, p, x, xd, z, o, y, m
         integer(c_int), value :: needWrite, lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adg_AD_CalcOutput
      subroutine ofk_adg_RotCalcOutput(t, u, RotInflow, GSInflow, p, pAD, x, xd, z, o, y, m, mAD, iRot, needWrite, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adg_RotCalcOutput')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, RotInflow, GSInflow, p, pAD, x, xd, z, o, y, m, mAD
         integer(c_int), value :: iRot, needWrite, lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adg_RotCalcOutput
      subroutine ofk_adg_RotWriteOutputs(t, u, RotInflow, p, pAD, x, xd, z, o, y, m, mAD, iRot, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adg_RotWriteOutputs')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, RotInflow, p, pAD, x, xd, z, o, y, m, mAD
         integer(c_int), value :: iRot, lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adg_RotWriteOutputs
      subroutine ofk_adg_SetInputs(t, p, pAD, u, RotInflow, GSInflow, m, indx, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adg_SetInputs')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: p, pAD, u, RotInflow, GSInflow, m
         integer(c_int), value :: indx, lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adg_SetInputs
      subroutine ofk_adg_AD_CalcConstrStateResidual(t, u, p, x, xd, z, o, m, zres, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adg_AD_CalcConstrStateResidual')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, p, x, xd, z, o, m, zres
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adg_AD_CalcConstrStateResidual
      subroutine ofk_adg_RotCalcConstrStateResidual(t, u, RotInflow, GSInflow, p, pAD, x, xd, z, o, m, zres, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adg_RotCalcConstrStateResidual')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, RotInflow, GSInflow, p, pAD, x, xd, z, o, m, zres
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adg_RotCalcConstrStateResidual
      subroutine ofk_adg_RotCalcContStateDeriv(t, u, RotInflow, GSInflow, p, pAD, x, xd, z, o, m, dxdt, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adg_RotCalcContStateDeriv')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, RotInflow, GSInflow, p, pAD, x, xd, z, o, m, dxdt
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adg_RotCalcContStateDeriv
   end interface

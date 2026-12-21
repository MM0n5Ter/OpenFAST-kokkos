! Unit adi-driver S1: Fortran interfaces of the C API (adi.hpp). An interface block to #include in the specification part
! of module AeroDyn_Inflow (the overlay): `#include "adi-driver/ofk_adi.inc"`. Handles are ofk_handle(x) (type views);
! errMsg is the routine's own errMsg, lmsg = len(errMsg). Arrays of inputs (u(:)) are passed as arrays of handles.
   interface
      integer(c_int) function ofk_adi_enabled() bind(C, name='ofk_adi_enabled')
         import :: c_int
      end function ofk_adi_enabled
      subroutine ofk_adi_Init(InitInp, u, p, x, xd, z, o, y, m, interval, InitOut, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adi_Init')
         import :: c_int, c_double, c_ptr, c_char
         type(c_ptr), value :: InitInp, u, p, x, xd, z, o, y, m, InitOut
         real(c_double), intent(inout) :: interval
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adi_Init
      subroutine ofk_adi_ReInit(p, x, xd, z, o, m, interval, errStat, errMsg, lmsg) bind(C, name='ofk_adi_ReInit')
         import :: c_int, c_double, c_ptr, c_char
         type(c_ptr), value :: p, x, xd, z, o, m
         real(c_double), intent(inout) :: interval
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adi_ReInit
      subroutine ofk_adi_End(uh, nu, p, x, xd, z, o, y, m, errStat, errMsg, lmsg) bind(C, name='ofk_adi_End')
         import :: c_int, c_ptr, c_char
         type(c_ptr), intent(in) :: uh(*)
         integer(c_int), value :: nu, lmsg
         type(c_ptr), value :: p, x, xd, z, o, y, m
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adi_End
      subroutine ofk_adi_UpdateStates(t, n, uh, nu, utimes, nt, p, x, xd, z, o, m, errStat, errMsg, lmsg) &
            bind(C, name='ofk_adi_UpdateStates')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         integer(c_int), value :: n, nu, nt, lmsg
         type(c_ptr), intent(in) :: uh(*)
         real(c_double), intent(in) :: utimes(*)
         type(c_ptr), value :: p, x, xd, z, o, m
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adi_UpdateStates
      subroutine ofk_adi_CalcOutput(t, u, p, x, xd, z, o, y, m, errStat, errMsg, lmsg) bind(C, name='ofk_adi_CalcOutput')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, p, x, xd, z, o, y, m
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adi_CalcOutput
      subroutine ofk_adi_Init_MeshMap(FED, p, uAD, errStat, errMsg, lmsg) bind(C, name='ofk_adi_Init_MeshMap')
         import :: c_int, c_ptr, c_char
         type(c_ptr), value :: FED, p, uAD
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adi_Init_MeshMap
      subroutine ofk_adi_Set_Inputs(u, FED, errStat, errMsg, lmsg) bind(C, name='ofk_adi_Set_Inputs')
         import :: c_int, c_ptr, c_char
         type(c_ptr), value :: u, FED
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_adi_Set_Inputs
   end interface
   type, bind(C) :: ofk_adi_consts_t   ! struct Consts in adi.cpp
      integer(c_int) :: ErrID_None, ErrID_Fatal, AbortErrLev, ErrMsgLen, MHK_FixedBottom, MHK_Floating
   end type ofk_adi_consts_t
   type :: ofk_adi_uad_t               ! the automatic array u_AD(size(utimes)) of ADI_UpdateStates, owned by Fortran
      type(AD_InputType), allocatable :: a(:)
   end type ofk_adi_uad_t

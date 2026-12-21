! Unit olaf-rest, sub-unit S1 fvw-step-glue: Fortran interfaces of the C API (olaf-rest/fvw_glue.hpp). #include in the
! specification part of module FVW (the overlay), inside #ifdef OPENFAST_KOKKOS. Needs iso_c_binding. Handles are
! ofk_handle(x) (FVW_Views; AFInfo(1) through AirfoilInfo_Views). errMsg is the routine's own ErrMsg, lmsg = len(ErrMsg).
   interface
      integer(c_int) function ofk_fvwg_enabled() bind(C, name='ofk_fvwg_enabled')
         import :: c_int
      end function ofk_fvwg_enabled
      subroutine ofk_fvwg_UpdateStates(t, n, u1, nU, utimes, nUt, p, x, xd, z, o, AF1, nAF, m, errStat, errMsg, lmsg) &
            bind(C, name='ofk_fvwg_UpdateStates')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         integer(c_int), value :: n, nU, nUt, nAF, lmsg
         real(c_double), intent(in) :: utimes(*)
         type(c_ptr), value :: u1, p, x, xd, z, o, AF1, m
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_fvwg_UpdateStates
      subroutine ofk_fvwg_CalcConstrStateResidual(t, u, p, x, xd, zg, o, m, zout, AF1, nAF, iLabel, errStat, errMsg, lmsg) &
            bind(C, name='ofk_fvwg_CalcConstrStateResidual')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, p, x, xd, zg, o, m, zout, AF1
         integer(c_int), value :: nAF, iLabel, lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_fvwg_CalcConstrStateResidual
      subroutine ofk_fvwg_CalcOutput(t, u, p, x, xd, z, o, y, m, errStat, errMsg, lmsg) bind(C, name='ofk_fvwg_CalcOutput')
         import :: c_int, c_double, c_ptr, c_char
         real(c_double), value :: t
         type(c_ptr), value :: u, p, x, xd, z, o, y, m
         integer(c_int), value :: lmsg
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_fvwg_CalcOutput
   end interface
   type, bind(C) :: ofk_fvwg_consts_t   ! struct Consts in fvw_glue.cpp
      integer(c_int) :: ErrID_None, ErrID_Fatal, AbortErrLev, ErrMsgLen, idEuler1, idRK4, idCircPrescribed
   end type ofk_fvwg_consts_t

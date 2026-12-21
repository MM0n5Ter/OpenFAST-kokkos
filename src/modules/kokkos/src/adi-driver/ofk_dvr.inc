! Unit adi-driver S4 (dvr-step): Fortran interfaces of the C++ bodies in dvr_step.cpp. #include in the specification
! part of module AeroDyn_Driver_Subs (the overlay). Handles are ofk_handle(x) (type views); errMsg is the routine's
! own errMsg, lmsg = len(errMsg). OFK_ADI=fortran selects the pin's Fortran bodies (same switch as S1).
   interface
      integer(c_int) function ofk_dvr_enabled() bind(C, name='ofk_adi_enabled')
         import :: c_int
      end function ofk_dvr_enabled
      subroutine ofk_dvr_TimeStep(nt, dvr, ADI, FED, SeaSt, errStat, errMsg, lmsg) bind(C, name='ofk_dvr_TimeStep')
         import :: c_int, c_ptr, c_char
         integer(c_int), value :: nt, lmsg
         type(c_ptr), value :: dvr, ADI, FED, SeaSt
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_dvr_TimeStep
      subroutine ofk_dvr_Set_Mesh_Motion(nt, dvr, ADI, FED, errStat, errMsg, lmsg) bind(C, name='ofk_dvr_Set_Mesh_Motion')
         import :: c_int, c_ptr, c_char
         integer(c_int), value :: nt, lmsg
         type(c_ptr), value :: dvr, ADI, FED
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_dvr_Set_Mesh_Motion
      subroutine ofk_dvr_Shift_ADI_Inputs(nt, dvr, ADI, errStat, errMsg, lmsg) bind(C, name='ofk_dvr_Shift_ADI_Inputs')
         import :: c_int, c_ptr, c_char
         integer(c_int), value :: nt, lmsg
         type(c_ptr), value :: dvr, ADI
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_dvr_Shift_ADI_Inputs
      subroutine ofk_dvr_CalcOutputDriver(dvr, y_ADI, FED, errStat, errMsg, lmsg) bind(C, name='ofk_dvr_CalcOutputDriver')
         import :: c_int, c_ptr, c_char
         integer(c_int), value :: lmsg
         type(c_ptr), value :: dvr, y_ADI, FED
         integer(c_int), intent(inout) :: errStat
         character(kind=c_char), intent(inout) :: errMsg(*)
      end subroutine ofk_dvr_CalcOutputDriver
   end interface
   type, bind(C) :: ofk_dvr_consts_t
      integer(c_int) :: ErrID_None, ErrID_Fatal, AbortErrLev, ErrMsgLen, numInp
      integer(c_int) :: idAnalysisTimeD, idBaseMotionGeneral, idBaseMotionSine
      integer(c_int) :: idNacMotionConstant, idNacMotionVariable
      integer(c_int) :: idHubMotionConstant, idHubMotionVariable, idHubMotionUserFunction, idHubMotionStateTS
      integer(c_int) :: idBldMotionConstant, idBldMotionVariable
   end type ofk_dvr_consts_t

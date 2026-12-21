! Unit adi-driver S4 (dvr-step): bind(C) thunks the C++ bodies (dvr_step.cpp) call. #include before `end module` of
! module AeroDyn_Driver_Subs (the overlay). Each thunk makes exactly the pin's call; (errStat, errMsg) is the body's
! errStat2/errMsg2, errMsg a buffer of ErrMsgLen characters written only when errStat /= ErrID_None.

subroutine ofk_dvr_putmsg(msg, c)
   character(*), intent(in) :: msg
   character(kind=c_char), intent(inout) :: c(*)
   integer :: i
   do i = 1, len(msg)
      c(i) = msg(i:i)
   end do
end subroutine ofk_dvr_putmsg

function ofk_dvr_seast_loc(x) result(p)
   type(SeaState_Data), target, intent(in) :: x
   type(c_ptr) :: p
   p = c_loc(x)
end function ofk_dvr_seast_loc

subroutine ofk_dvr_cb_consts(c, R2D_, D2R_, RPS2RPM_) bind(C, name='ofk_dvr_cb_consts')
   type(ofk_dvr_consts_t), intent(out) :: c
   real(ReKi), intent(out) :: R2D_, D2R_, RPS2RPM_
   call ofk_views_anchor_AeroDyn_Driver()   ! keeps the view modules in the link (notes/types-views.md, rule 8)
   c%ErrID_None = ErrID_None
   c%ErrID_Fatal = ErrID_Fatal
   c%AbortErrLev = AbortErrLev
   c%ErrMsgLen = ErrMsgLen
   c%numInp = numInp
   c%idAnalysisTimeD = idAnalysisTimeD
   c%idBaseMotionGeneral = idBaseMotionGeneral
   c%idBaseMotionSine = idBaseMotionSine
   c%idNacMotionConstant = idNacMotionConstant
   c%idNacMotionVariable = idNacMotionVariable
   c%idHubMotionConstant = idHubMotionConstant
   c%idHubMotionVariable = idHubMotionVariable
   c%idHubMotionUserFunction = idHubMotionUserFunction
   c%idHubMotionStateTS = idHubMotionStateTS
   c%idBldMotionConstant = idBldMotionConstant
   c%idBldMotionVariable = idBldMotionVariable
   R2D_ = R2D
   D2R_ = D2R
   RPS2RPM_ = RPS2RPM
end subroutine ofk_dvr_cb_consts

! call interpTimeValue(<array>, time, <iLast>, values) for
!    which 0: dvr%timeSeries, dvr%iTimeSeries; 1: wt%motion, wt%iMotion; 2: wt%nac%motion, wt%nac%iMotion;
!    3: wt%hub%motion, wt%hub%iMotion; 4: wt%bld(iB)%motion, wt%bld(iB)%iMotion   (wt = dvr%WT(iWT))
subroutine ofk_dvr_cb_interp(dvr_h, which, iWT, iB, time, values, n) bind(C, name='ofk_dvr_cb_interp')
   type(c_ptr), value :: dvr_h
   integer(c_int), value :: which, iWT, iB, n
   real(c_double), value :: time
   real(ReKi), intent(out) :: values(n)
   type(Dvr_SimData), pointer :: dvr
   real(DbKi) :: t
   call c_f_pointer(dvr_h, dvr)
   t = time
   select case (which)
   case (0)
      call interpTimeValue(dvr%timeSeries, t, dvr%iTimeSeries, values)
   case (1)
      call interpTimeValue(dvr%WT(iWT)%motion, t, dvr%WT(iWT)%iMotion, values)
   case (2)
      call interpTimeValue(dvr%WT(iWT)%nac%motion, t, dvr%WT(iWT)%nac%iMotion, values)
   case (3)
      call interpTimeValue(dvr%WT(iWT)%hub%motion, t, dvr%WT(iWT)%hub%iMotion, values)
   case default
      call interpTimeValue(dvr%WT(iWT)%bld(iB)%motion, t, dvr%WT(iWT)%bld(iB)%iMotion, values)
   end select
end subroutine ofk_dvr_cb_interp

! Set_Mesh_Motion :760-764 (the wind at this time; FlowField is not on a view)
subroutine ofk_dvr_cb_set_wind(ADI_h, HWindSpeed, PLexp) bind(C, name='ofk_dvr_cb_set_wind')
   type(c_ptr), value :: ADI_h
   real(ReKi), value :: HWindSpeed, PLexp
   type(ADI_Data), pointer :: ADI
   call c_f_pointer(ADI_h, ADI)
   ADI%m%IW%HWindSpeed = HWindSpeed
   ADI%m%IW%PLexp      = PLexp
   ADI%m%IW%p%FlowField%Uniform%VelH = HWindSpeed
   ADI%m%IW%p%FlowField%Uniform%ShrV = PLexp
end subroutine ofk_dvr_cb_set_wind

! M = EulerConstruct(theta) with theta of kind ReKi (wt%orientationInit, :789) or R8Ki (:791-915)
subroutine ofk_dvr_cb_euler_construct_reki(theta, M) bind(C, name='ofk_dvr_cb_euler_construct_reki')
   real(ReKi), intent(in) :: theta(3)
   real(c_double), intent(out) :: M(3,3)
   real(R8Ki) :: o(3,3)
   o = EulerConstruct(theta)
   M = o
end subroutine ofk_dvr_cb_euler_construct_reki
subroutine ofk_dvr_cb_euler_construct_r8(theta, M) bind(C, name='ofk_dvr_cb_euler_construct_r8')
   real(c_double), intent(in) :: theta(3)
   real(c_double), intent(out) :: M(3,3)
   real(R8Ki) :: th(3), o(3,3)
   th = theta
   o = EulerConstruct(th)
   M = o
end subroutine ofk_dvr_cb_euler_construct_r8
! rotations = EulerExtract(M) with M of kind R8Ki (Dvr_CalcOutputDriver :1680)
subroutine ofk_dvr_cb_euler_extract(M, theta) bind(C, name='ofk_dvr_cb_euler_extract')
   real(c_double), intent(in) :: M(3,3)
   real(c_double), intent(out) :: theta(3)
   real(R8Ki) :: o(3,3)
   o = M
   theta = EulerExtract(o)
end subroutine ofk_dvr_cb_euler_extract

subroutine ofk_dvr_cb_Transfer_P2P(src_h, dst_h, map_h, errStat, errMsg) bind(C, name='ofk_dvr_cb_Transfer_P2P')
   type(c_ptr), value :: src_h, dst_h, map_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(MeshType), pointer :: src, dst
   type(MeshMapType), pointer :: map
   character(ErrMsgLen) :: msg
   call c_f_pointer(src_h, src); call c_f_pointer(dst_h, dst); call c_f_pointer(map_h, map)
   call Transfer_Point_to_Point(src, dst, map, errStat, msg)
   if (errStat /= ErrID_None) call ofk_dvr_putmsg(msg, errMsg)
end subroutine ofk_dvr_cb_Transfer_P2P

! call userHubMotion(nt, iWT, dvr, ADI, FED, wt%userSwapArray, wt%hub%azimuth, wt%hub%rotSpeed, wt%hub%rotAcc, ...)
subroutine ofk_dvr_cb_userHubMotion(nt, iWT, dvr_h, ADI_h, FED_h, errStat, errMsg) bind(C, name='ofk_dvr_cb_userHubMotion')
   integer(c_int), value :: nt, iWT
   type(c_ptr), value :: dvr_h, ADI_h, FED_h
   integer(c_int), intent(inout) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(Dvr_SimData), pointer :: dvr
   type(ADI_Data), pointer :: ADI
   type(FED_Data), pointer :: FED
   character(ErrMsgLen) :: msg
   integer(IntKi) :: n, i
   call c_f_pointer(dvr_h, dvr); call c_f_pointer(ADI_h, ADI); call c_f_pointer(FED_h, FED)
   n = nt; i = iWT
   do n = 1, ErrMsgLen
      msg(n:n) = errMsg(n)
   end do
   n = nt
   call userHubMotion(n, i, dvr, ADI, FED, dvr%WT(i)%userSwapArray, dvr%WT(i)%hub%azimuth, dvr%WT(i)%hub%rotSpeed, &
                      dvr%WT(i)%hub%rotAcc, errStat, msg)
   call ofk_dvr_putmsg(msg, errMsg)
end subroutine ofk_dvr_cb_userHubMotion

! The pin's `print*,'...'; STOP` (Set_Mesh_Motion :885-886, :910-911)
subroutine ofk_dvr_cb_stop(where) bind(C, name='ofk_dvr_cb_stop')
   integer(c_int), value :: where
   if (where == 1) then
      print*,'Unknown hun motion type, should never happen'
   else
      print*,'Unknown blade motion type, should never happen'
   end if
   STOP
end subroutine ofk_dvr_cb_stop

! call AD_CopyInput(ADI%u(j)%AD, ADI%u(j+1)%AD, MESH_UPDATECOPY, errStat2, ErrMsg2)   (Shift_ADI_Inputs :954)
subroutine ofk_dvr_cb_AD_CopyInput(ADI_h, j, errStat, errMsg) bind(C, name='ofk_dvr_cb_AD_CopyInput')
   type(c_ptr), value :: ADI_h
   integer(c_int), value :: j
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_Data), pointer :: ADI
   character(ErrMsgLen) :: msg
   call c_f_pointer(ADI_h, ADI)
   call AD_CopyInput(ADI%u(j)%AD, ADI%u(j+1)%AD, MESH_UPDATECOPY, errStat, msg)
   if (errStat /= ErrID_None) call ofk_dvr_putmsg(msg, errMsg)
end subroutine ofk_dvr_cb_AD_CopyInput

! call Set_Inputs_For_ADI(ADI%u(1), FED, errStat2, errMsg2)   (Dvr_TimeStep :333)
subroutine ofk_dvr_cb_Set_Inputs(ADI_h, FED_h, errStat, errMsg) bind(C, name='ofk_dvr_cb_Set_Inputs')
   type(c_ptr), value :: ADI_h, FED_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_Data), pointer :: ADI
   type(FED_Data), pointer :: FED
   character(ErrMsgLen) :: msg
   call c_f_pointer(ADI_h, ADI); call c_f_pointer(FED_h, FED)
   call Set_Inputs_For_ADI(ADI%u(1), FED, errStat, msg)
   if (errStat /= ErrID_None) call ofk_dvr_putmsg(msg, errMsg)
end subroutine ofk_dvr_cb_Set_Inputs

! call ADI_CalcOutput(time, ADI%u(2), ADI%p, ADI%x(1), ADI%xd(1), ADI%z(1), ADI%OtherState(1), ADI%y, ADI%m, ...)  (:338)
subroutine ofk_dvr_cb_ADI_CalcOutput(time, ADI_h, errStat, errMsg) bind(C, name='ofk_dvr_cb_ADI_CalcOutput')
   real(c_double), value :: time
   type(c_ptr), value :: ADI_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_Data), pointer :: ADI
   character(ErrMsgLen) :: msg
   real(DbKi) :: t
   call c_f_pointer(ADI_h, ADI)
   t = time
   call ADI_CalcOutput(t, ADI%u(2), ADI%p, ADI%x(1), ADI%xd(1), ADI%z(1), ADI%OtherState(1), ADI%y, ADI%m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_dvr_putmsg(msg, errMsg)
end subroutine ofk_dvr_cb_ADI_CalcOutput

! call SeaSt_CalcOutput(time, SeaSt%u, SeaSt%p, ..., errStat2, errMsg2)   (:341)
subroutine ofk_dvr_cb_SeaSt_CalcOutput(time, SeaSt_h, errStat, errMsg) bind(C, name='ofk_dvr_cb_SeaSt_CalcOutput')
   real(c_double), value :: time
   type(c_ptr), value :: SeaSt_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(SeaState_Data), pointer :: SeaSt
   character(ErrMsgLen) :: msg
   real(DbKi) :: t
   call c_f_pointer(SeaSt_h, SeaSt)
   t = time
   call SeaSt_CalcOutput(t, SeaSt%u, SeaSt%p, SeaSt%x, SeaSt%xd, SeaSt%z, SeaSt%OtherState, SeaSt%y, SeaSt%m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_dvr_putmsg(msg, errMsg)
end subroutine ofk_dvr_cb_SeaSt_CalcOutput

! call Dvr_WriteOutputs(nt, time, dvr, dvr%out, ADI%y, SeaSt, errStat2, errMsg2)   (:344)
subroutine ofk_dvr_cb_WriteOutputs(nt, time, dvr_h, ADI_h, SeaSt_h, errStat, errMsg) bind(C, name='ofk_dvr_cb_WriteOutputs')
   integer(c_int), value :: nt
   real(c_double), value :: time
   type(c_ptr), value :: dvr_h, ADI_h, SeaSt_h
   integer(c_int), intent(inout) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(Dvr_SimData), pointer :: dvr
   type(ADI_Data), pointer :: ADI
   type(SeaState_Data), pointer :: SeaSt
   character(ErrMsgLen) :: msg
   integer(IntKi) :: n
   real(DbKi) :: t
   call c_f_pointer(dvr_h, dvr); call c_f_pointer(ADI_h, ADI); call c_f_pointer(SeaSt_h, SeaSt)
   n = nt; t = time
   call Dvr_WriteOutputs(n, t, dvr, dvr%out, ADI%y, SeaSt, errStat, msg)
   if (errStat /= ErrID_None) call ofk_dvr_putmsg(msg, errMsg)
end subroutine ofk_dvr_cb_WriteOutputs

! kind 1: call WrVTK_Surfaces(time, ADI, FED, dvr%out, n); 2: call WrVTK_Lines(time, ADI, FED, dvr%out, n)   (:355-360)
subroutine ofk_dvr_cb_WrVTK(kind, time, ADI_h, FED_h, dvr_h, n) bind(C, name='ofk_dvr_cb_WrVTK')
   integer(c_int), value :: kind, n
   real(c_double), value :: time
   type(c_ptr), value :: ADI_h, FED_h, dvr_h
   type(Dvr_SimData), pointer :: dvr
   type(ADI_Data), pointer :: ADI
   type(FED_Data), pointer :: FED
   integer(IntKi) :: cnt
   real(DbKi) :: t
   call c_f_pointer(dvr_h, dvr); call c_f_pointer(ADI_h, ADI); call c_f_pointer(FED_h, FED)
   cnt = n; t = time
   if (kind == 1) then
      call WrVTK_Surfaces(t, ADI, FED, dvr%out, cnt)
   else
      call WrVTK_Lines(t, ADI, FED, dvr%out, cnt)
   end if
end subroutine ofk_dvr_cb_WrVTK

! call ADI_UpdateStates(time, n, ADI%u(:), ADI%inputTimes, ADI%p, ADI%x(1), ADI%xd(1), ADI%z(1), ADI%OtherState(1),
!                       ADI%m, errStat2, errMsg2)   (:365)
subroutine ofk_dvr_cb_ADI_UpdateStates(time, n, ADI_h, errStat, errMsg) bind(C, name='ofk_dvr_cb_ADI_UpdateStates')
   real(c_double), value :: time
   integer(c_int), value :: n
   type(c_ptr), value :: ADI_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_Data), pointer :: ADI
   character(ErrMsgLen) :: msg
   real(DbKi) :: t
   integer(IntKi) :: nn
   call c_f_pointer(ADI_h, ADI)
   t = time; nn = n
   call ADI_UpdateStates(t, nn, ADI%u(:), ADI%inputTimes, ADI%p, ADI%x(1), ADI%xd(1), ADI%z(1), ADI%OtherState(1), &
                         ADI%m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_dvr_putmsg(msg, errMsg)
end subroutine ofk_dvr_cb_ADI_UpdateStates

! Unit adi-driver S1: the Fortran routines the C++ (adi.cpp) calls back. #include in the contains part of module
! AeroDyn_Inflow (the overlay), inside #ifdef OPENFAST_KOKKOS. Each thunk turns the addresses it gets into Fortran
! pointers (c_f_pointer) and makes the pin's call with the pin's arguments; none has logic of its own.
! Messages: errMsg is a buffer of ErrMsgLen characters, written only when errStat /= ErrID_None (the callers' errMsg2 is
! character(ErrMsgLen)); the *_End/Destroy thunks of ADI_End pass the caller's own (errStat, errMsg) of length lmsg
! through, in and out, as the pin does.
subroutine ofk_adi_putmsg(msg, c)
   character(*), intent(in) :: msg
   character(kind=c_char), intent(inout) :: c(*)
   integer :: i
   do i = 1, len(msg)
      c(i) = msg(i:i)
   end do
end subroutine ofk_adi_putmsg
subroutine ofk_adi_getmsg(c, msg)
   character(kind=c_char), intent(in) :: c(*)
   character(*), intent(out) :: msg
   integer :: i
   do i = 1, len(msg)
      msg(i:i) = c(i)
   end do
end subroutine ofk_adi_getmsg
subroutine ofk_adi_cb_consts(c, tenPct, myNaN_) bind(C, name='ofk_adi_cb_consts')
   type(ofk_adi_consts_t), intent(out) :: c
   real(ReKi), intent(out) :: tenPct, myNaN_
   call ofk_views_anchor_AeroDyn_Inflow()   ! keeps the view modules in the link (notes/types-views.md, rule 8)
   c%ErrID_None = ErrID_None
   c%ErrID_Fatal = ErrID_Fatal
   c%AbortErrLev = AbortErrLev
   c%ErrMsgLen = ErrMsgLen
   c%MHK_FixedBottom = MHK_FixedBottom
   c%MHK_Floating = MHK_Floating
   tenPct = 0.1      ! the default-kind literal of Init_MeshMap_For_ADI (pin :571): double only under -fdefault-real-8
   myNaN_ = myNaN
end subroutine ofk_adi_cb_consts
! ---- ADI_Init
subroutine ofk_adi_cb_NWTC_Init() bind(C, name='ofk_adi_cb_NWTC_Init')
   call NWTC_Init( EchoLibVer=.FALSE. )
end subroutine ofk_adi_cb_NWTC_Init
subroutine ofk_adi_cb_DispNVD() bind(C, name='ofk_adi_cb_DispNVD')
   call DispNVD( ADI_Ver )
end subroutine ofk_adi_cb_DispNVD
subroutine ofk_adi_cb_InitOut_clear(io_h) bind(C, name='ofk_adi_cb_InitOut_clear')
   type(c_ptr), value :: io_h
   type(ADI_InitOutputType), pointer :: InitOut
   call c_f_pointer(io_h, InitOut)
   if (allocated(InitOut%WriteOutputHdr)) deallocate(InitOut%WriteOutputHdr)
   if (allocated(InitOut%WriteOutputUnt)) deallocate(InitOut%WriteOutputUnt)
end subroutine ofk_adi_cb_InitOut_clear
type(c_ptr) function ofk_adi_cb_new_InitOut_IW() result(h) bind(C, name='ofk_adi_cb_new_InitOut_IW')
   type(InflowWind_InitOutputType), pointer :: a
   allocate(a)
   h = c_loc(a)
end function ofk_adi_cb_new_InitOut_IW
subroutine ofk_adi_cb_free_InitOut_IW(h) bind(C, name='ofk_adi_cb_free_InitOut_IW')
   type(c_ptr), value :: h
   type(InflowWind_InitOutputType), pointer :: a
   call c_f_pointer(h, a)
   deallocate(a)
end subroutine ofk_adi_cb_free_InitOut_IW
type(c_ptr) function ofk_adi_cb_new_InitOut_AD() result(h) bind(C, name='ofk_adi_cb_new_InitOut_AD')
   type(AD_InitOutputType), pointer :: a
   allocate(a)
   h = c_loc(a)
end function ofk_adi_cb_new_InitOut_AD
subroutine ofk_adi_cb_free_InitOut_AD(h) bind(C, name='ofk_adi_cb_free_InitOut_AD')
   type(c_ptr), value :: h
   type(AD_InitOutputType), pointer :: a
   call c_f_pointer(h, a)
   deallocate(a)
end subroutine ofk_adi_cb_free_InitOut_AD
subroutine ofk_adi_cb_InitInflowWind(ii_h, u_h, o_h, m_h, dt, iow_h, errStat, errMsg) bind(C, name='ofk_adi_cb_InitInflowWind')
   type(c_ptr), value :: ii_h, u_h, o_h, m_h, iow_h
   real(c_double), intent(inout) :: dt
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_InitInputType), pointer :: InitInp
   type(ADI_InputType), pointer :: u
   type(ADI_OtherStateType), pointer :: OtherState
   type(ADI_MiscVarType), pointer :: m
   type(InflowWind_InitOutputType), pointer :: InitOut_IW
   character(ErrMsgLen) :: msg
   call c_f_pointer(ii_h, InitInp); call c_f_pointer(u_h, u); call c_f_pointer(o_h, OtherState)
   call c_f_pointer(m_h, m); call c_f_pointer(iow_h, InitOut_IW)
   call ADI_InitInflowWind(InitInp%RootName, InitInp%IW_InitInp, u%AD, OtherState%AD, m%IW, dt, InitOut_IW, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_InitInflowWind
subroutine ofk_adi_cb_concat_IW(io_h, iow_h, errStat, errMsg) bind(C, name='ofk_adi_cb_concat_IW')
   type(c_ptr), value :: io_h, iow_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_InitOutputType), pointer :: InitOut
   type(InflowWind_InitOutputType), pointer :: InitOut_IW
   character(ErrMsgLen) :: msg
   call c_f_pointer(io_h, InitOut); call c_f_pointer(iow_h, InitOut_IW)
   call concatOutputHeaders(InitOut%WriteOutputHdr, InitOut%WriteOutputUnt, InitOut_IW%WriteOutputHdr, InitOut_IW%WriteOutputUnt, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_concat_IW
subroutine ofk_adi_cb_concat_AD(io_h, ioa_h, errStat, errMsg) bind(C, name='ofk_adi_cb_concat_AD')
   type(c_ptr), value :: io_h, ioa_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_InitOutputType), pointer :: InitOut
   type(AD_InitOutputType), pointer :: InitOut_AD
   character(ErrMsgLen) :: msg
   call c_f_pointer(io_h, InitOut); call c_f_pointer(ioa_h, InitOut_AD)
   call concatOutputHeaders(InitOut%WriteOutputHdr, InitOut%WriteOutputUnt, InitOut_AD%rotors(1)%WriteOutputHdr, InitOut_AD%rotors(1)%WriteOutputUnt, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_concat_AD
!> InitInp%AD%FlowField => InitOut_IW%FlowField (fromInitInp = 0) or => InitInp%FlowField (1)
subroutine ofk_adi_cb_link_FlowField(ii_h, iow_h, fromInitInp) bind(C, name='ofk_adi_cb_link_FlowField')
   type(c_ptr), value :: ii_h, iow_h
   integer(c_int), value :: fromInitInp
   type(ADI_InitInputType), pointer :: InitInp
   type(InflowWind_InitOutputType), pointer :: InitOut_IW
   call c_f_pointer(ii_h, InitInp); call c_f_pointer(iow_h, InitOut_IW)
   if (fromInitInp == 0) then
      InitInp%AD%FlowField => InitOut_IW%FlowField
   else
      InitInp%AD%FlowField => InitInp%FlowField
   end if
end subroutine ofk_adi_cb_link_FlowField
subroutine ofk_adi_cb_AD_Init(ii_h, u_h, p_h, x_h, xd_h, z_h, o_h, y_h, m_h, dt, ioa_h, errStat, errMsg) bind(C, name='ofk_adi_cb_AD_Init')
   type(c_ptr), value :: ii_h, u_h, p_h, x_h, xd_h, z_h, o_h, y_h, m_h, ioa_h
   real(c_double), intent(inout) :: dt
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_InitInputType), pointer :: InitInp
   type(ADI_InputType), pointer :: u
   type(ADI_ParameterType), pointer :: p
   type(ADI_ContinuousStateType), pointer :: x
   type(ADI_DiscreteStateType), pointer :: xd
   type(ADI_ConstraintStateType), pointer :: z
   type(ADI_OtherStateType), pointer :: OtherState
   type(ADI_OutputType), pointer :: y
   type(ADI_MiscVarType), pointer :: m
   type(AD_InitOutputType), pointer :: InitOut_AD
   character(ErrMsgLen) :: msg
   call c_f_pointer(ii_h, InitInp); call c_f_pointer(u_h, u); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x)
   call c_f_pointer(xd_h, xd); call c_f_pointer(z_h, z); call c_f_pointer(o_h, OtherState); call c_f_pointer(y_h, y)
   call c_f_pointer(m_h, m); call c_f_pointer(ioa_h, InitOut_AD)
   call AD_Init(InitInp%AD, u%AD, p%AD, x%AD, xd%AD, z%AD, OtherState%AD, y%AD, m%AD, dt, InitOut_AD, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AD_Init
subroutine ofk_adi_cb_copy_Ver(io_h, ioa_h) bind(C, name='ofk_adi_cb_copy_Ver')
   type(c_ptr), value :: io_h, ioa_h
   type(ADI_InitOutputType), pointer :: InitOut
   type(AD_InitOutputType), pointer :: InitOut_AD
   call c_f_pointer(io_h, InitOut); call c_f_pointer(ioa_h, InitOut_AD)
   InitOut%Ver = InitOut_AD%ver
end subroutine ofk_adi_cb_copy_Ver
integer(c_int) function ofk_adi_cb_IW_NumOuts(m_h) result(n) bind(C, name='ofk_adi_cb_IW_NumOuts')
   type(c_ptr), value :: m_h
   type(ADI_MiscVarType), pointer :: m
   call c_f_pointer(m_h, m)
   n = m%IW%p%NumOuts
end function ofk_adi_cb_IW_NumOuts
!> m%IW%y%WriteOutput: its first element (null when empty or unallocated) and its size
type(c_ptr) function ofk_adi_cb_IW_WriteOutput(m_h, n) result(h) bind(C, name='ofk_adi_cb_IW_WriteOutput')
   type(c_ptr), value :: m_h
   integer(c_int), intent(out) :: n
   type(ADI_MiscVarType), pointer :: m
   call c_f_pointer(m_h, m)
   h = c_null_ptr
   n = 0
   if (.not. allocated(m%IW%y%WriteOutput)) return
   n = size(m%IW%y%WriteOutput)
   if (n > 0) h = c_loc(m%IW%y%WriteOutput(1))
end function ofk_adi_cb_IW_WriteOutput
subroutine ofk_adi_cb_AllocAry_WriteOutput(y_h, n, errStat, errMsg) bind(C, name='ofk_adi_cb_AllocAry_WriteOutput')
   type(c_ptr), value :: y_h
   integer(c_int), value :: n
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_OutputType), pointer :: y
   character(ErrMsgLen) :: msg
   call c_f_pointer(y_h, y)
   call AllocAry(y%WriteOutput, n, 'WriteOutput', errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AllocAry_WriteOutput
subroutine ofk_adi_cb_AllocAry_IW_WriteOutput(y_h, m_h, errStat, errMsg) bind(C, name='ofk_adi_cb_AllocAry_IW_WriteOutput')
   type(c_ptr), value :: y_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_OutputType), pointer :: y
   type(ADI_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(y_h, y); call c_f_pointer(m_h, m)
   call AllocAry(y%IW_WriteOutput, size(m%IW%y%WriteOutput),'IW_WriteOutput', errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AllocAry_IW_WriteOutput
subroutine ofk_adi_cb_AllocAry_HHVel(y_h, n1, n2, errStat, errMsg) bind(C, name='ofk_adi_cb_AllocAry_HHVel')
   type(c_ptr), value :: y_h
   integer(c_int), value :: n1, n2
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_OutputType), pointer :: y
   character(ErrMsgLen) :: msg
   call c_f_pointer(y_h, y)
   call AllocAry(y%HHVel, n1, n2, 'HHVel', errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AllocAry_HHVel
subroutine ofk_adi_cb_SetVTKSurface(ioa_h, u_h, m_h, errStat, errMsg) bind(C, name='ofk_adi_cb_SetVTKSurface')
   type(c_ptr), value :: ioa_h, u_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(AD_InitOutputType), pointer :: InitOut_AD
   type(ADI_InputType), pointer :: u
   type(ADI_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(ioa_h, InitOut_AD); call c_f_pointer(u_h, u); call c_f_pointer(m_h, m)
   call AD_SetVTKSurface(InitOut_AD, u%AD, m%VTK_Surfaces, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_SetVTKSurface
!> cleanup() of ADI_Init (pin :132-136); its errStat2/errMsg2 are not read afterwards
subroutine ofk_adi_cb_Init_cleanup(ii_h, ioa_h, iow_h) bind(C, name='ofk_adi_cb_Init_cleanup')
   type(c_ptr), value :: ii_h, ioa_h, iow_h
   type(ADI_InitInputType), pointer :: InitInp
   type(AD_InitOutputType), pointer :: InitOut_AD
   type(InflowWind_InitOutputType), pointer :: InitOut_IW
   integer(IntKi) :: errStat2
   character(ErrMsgLen) :: errMsg2
   call c_f_pointer(ii_h, InitInp); call c_f_pointer(ioa_h, InitOut_AD); call c_f_pointer(iow_h, InitOut_IW)
   call AD_DestroyInitInput (InitInp%AD, errStat2, errMsg2)
   call AD_DestroyInitOutput(InitOut_AD, errStat2, errMsg2)
   call InflowWind_DestroyInitOutput(InitOut_IW, errStat2, errMsg2)
end subroutine ofk_adi_cb_Init_cleanup
! ---- ADI_ReInit
subroutine ofk_adi_cb_AD_ReInit(p_h, x_h, xd_h, z_h, o_h, m_h, dt, errStat, errMsg) bind(C, name='ofk_adi_cb_AD_ReInit')
   type(c_ptr), value :: p_h, x_h, xd_h, z_h, o_h, m_h
   real(c_double), intent(inout) :: dt
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_ParameterType), pointer :: p
   type(ADI_ContinuousStateType), pointer :: x
   type(ADI_DiscreteStateType), pointer :: xd
   type(ADI_ConstraintStateType), pointer :: z
   type(ADI_OtherStateType), pointer :: OtherState
   type(ADI_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd); call c_f_pointer(z_h, z)
   call c_f_pointer(o_h, OtherState); call c_f_pointer(m_h, m)
   call AD_ReInit(p%AD, x%AD, xd%AD, z%AD, OtherState%AD, m%AD, dt, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AD_ReInit
! ---- ADI_End: (errStat, errMsg) are the caller's, in and out, length lmsg
subroutine ofk_adi_cb_AD_End(u_h, p_h, x_h, xd_h, z_h, o_h, y_h, m_h, errStat, errMsg, lmsg) bind(C, name='ofk_adi_cb_AD_End')
   type(c_ptr), value :: u_h, p_h, x_h, xd_h, z_h, o_h, y_h, m_h
   integer(c_int), intent(inout) :: errStat
   integer(c_int), value :: lmsg
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_InputType), pointer :: u
   type(ADI_ParameterType), pointer :: p
   type(ADI_ContinuousStateType), pointer :: x
   type(ADI_DiscreteStateType), pointer :: xd
   type(ADI_ConstraintStateType), pointer :: z
   type(ADI_OtherStateType), pointer :: OtherState
   type(ADI_OutputType), pointer :: y
   type(ADI_MiscVarType), pointer :: m
   character(len=lmsg) :: msg
   call c_f_pointer(u_h, u); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd)
   call c_f_pointer(z_h, z); call c_f_pointer(o_h, OtherState); call c_f_pointer(y_h, y); call c_f_pointer(m_h, m)
   call ofk_adi_getmsg(errMsg, msg)
   call AD_End(u%AD, p%AD, x%AD, xd%AD, z%AD, OtherState%AD, y%AD, m%AD, errStat, msg)
   call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AD_End
subroutine ofk_adi_cb_InflowWind_End(m_h, errStat, errMsg, lmsg) bind(C, name='ofk_adi_cb_InflowWind_End')
   type(c_ptr), value :: m_h
   integer(c_int), intent(inout) :: errStat
   integer(c_int), value :: lmsg
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_MiscVarType), pointer :: m
   character(len=lmsg) :: msg
   call c_f_pointer(m_h, m)
   call ofk_adi_getmsg(errMsg, msg)
   call InflowWind_End(m%IW%u, m%IW%p, m%IW%x, m%IW%xd, m%IW%z, m%IW%OtherSt, m%IW%y, m%IW%m, errStat, msg)
   call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_InflowWind_End
!> ADI_Destroy<kind>(h): 1 Input, 2 Param, 3 ContState, 4 DiscState, 5 ConstrState, 6 OtherState, 7 Misc, 8 Output
subroutine ofk_adi_cb_Destroy(kind, h, errStat, errMsg, lmsg) bind(C, name='ofk_adi_cb_Destroy')
   integer(c_int), value :: kind, lmsg
   type(c_ptr), value :: h
   integer(c_int), intent(inout) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_InputType), pointer :: u
   type(ADI_ParameterType), pointer :: p
   type(ADI_ContinuousStateType), pointer :: x
   type(ADI_DiscreteStateType), pointer :: xd
   type(ADI_ConstraintStateType), pointer :: z
   type(ADI_OtherStateType), pointer :: OtherState
   type(ADI_MiscVarType), pointer :: m
   type(ADI_OutputType), pointer :: y
   character(len=lmsg) :: msg
   call ofk_adi_getmsg(errMsg, msg)
   select case (kind)
   case (1); call c_f_pointer(h, u);          call ADI_DestroyInput( u, errStat, msg )
   case (2); call c_f_pointer(h, p);          call ADI_DestroyParam( p, errStat, msg )
   case (3); call c_f_pointer(h, x);          call ADI_DestroyContState(   x,           errStat, msg )
   case (4); call c_f_pointer(h, xd);         call ADI_DestroyDiscState(   xd,          errStat, msg )
   case (5); call c_f_pointer(h, z);          call ADI_DestroyConstrState( z,           errStat, msg )
   case (6); call c_f_pointer(h, OtherState); call ADI_DestroyOtherState(  OtherState,  errStat, msg )
   case (7); call c_f_pointer(h, m);          call ADI_DestroyMisc(        m,           errStat, msg )
   case (8); call c_f_pointer(h, y);          call ADI_DestroyOutput( y, errStat, msg )
   end select
   call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_Destroy
! ---- ADI_UpdateStates
!> u_AD(n) as the pin's automatic array (default-initialised); elem(i) = address of u_AD(i)
type(c_ptr) function ofk_adi_cb_new_uAD(n, elem) result(h) bind(C, name='ofk_adi_cb_new_uAD')
   integer(c_int), value :: n
   type(c_ptr), intent(out) :: elem(*)
   type(ofk_adi_uad_t), pointer :: c
   integer :: i
   allocate(c)
   allocate(c%a(n))
   do i = 1, n
      elem(i) = c_loc(c%a(i))
   end do
   h = c_loc(c)
end function ofk_adi_cb_new_uAD
subroutine ofk_adi_cb_free_uAD(h) bind(C, name='ofk_adi_cb_free_uAD')
   type(c_ptr), value :: h
   type(ofk_adi_uad_t), pointer :: c
   call c_f_pointer(h, c)
   deallocate(c)
end subroutine ofk_adi_cb_free_uAD
!> AD_CopyInput(u(it)%AD, u_AD(it), MESH_NEWCOPY)
subroutine ofk_adi_cb_AD_CopyInput(uadi_h, uad_h, errStat, errMsg) bind(C, name='ofk_adi_cb_AD_CopyInput')
   type(c_ptr), value :: uadi_h, uad_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_InputType), pointer :: u
   type(AD_InputType), pointer :: u_AD
   character(ErrMsgLen) :: msg
   call c_f_pointer(uadi_h, u); call c_f_pointer(uad_h, u_AD)
   call AD_CopyInput(u%AD, u_AD, MESH_NEWCOPY, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AD_CopyInput
subroutine ofk_adi_cb_AD_UpdateStates(t, n, c_h, utimes, nt, p_h, x_h, xd_h, z_h, o_h, m_h, errStat, errMsg) &
      bind(C, name='ofk_adi_cb_AD_UpdateStates')
   real(c_double), value :: t
   integer(c_int), value :: n, nt
   type(c_ptr), value :: c_h, p_h, x_h, xd_h, z_h, o_h, m_h
   real(c_double), intent(in) :: utimes(nt)
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ofk_adi_uad_t), pointer :: c
   type(ADI_ParameterType), pointer :: p
   type(ADI_ContinuousStateType), pointer :: x
   type(ADI_DiscreteStateType), pointer :: xd
   type(ADI_ConstraintStateType), pointer :: z
   type(ADI_OtherStateType), pointer :: OtherState
   type(ADI_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(c_h, c); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd)
   call c_f_pointer(z_h, z); call c_f_pointer(o_h, OtherState); call c_f_pointer(m_h, m)
   call AD_UpdateStates(t, n, c%a(:), utimes(:), p%AD, x%AD, xd%AD, z%AD, OtherState%AD, m%AD, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AD_UpdateStates
subroutine ofk_adi_cb_AD_DestroyInput(uad_h, errStat, errMsg) bind(C, name='ofk_adi_cb_AD_DestroyInput')
   type(c_ptr), value :: uad_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(AD_InputType), pointer :: u_AD
   character(ErrMsgLen) :: msg
   call c_f_pointer(uad_h, u_AD)
   call AD_DestroyInput(u_AD, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AD_DestroyInput
! ---- ADI_CalcOutput
subroutine ofk_adi_cb_InflowWind_CalcOutput(t, m_h, errStat, errMsg) bind(C, name='ofk_adi_cb_InflowWind_CalcOutput')
   real(c_double), value :: t
   type(c_ptr), value :: m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(m_h, m)
   call InflowWind_CalcOutput(t, m%IW%u, m%IW%p, m%IW%x, m%IW%xd, m%IW%z,  &
                              m%IW%OtherSt, m%IW%y, m%IW%m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_InflowWind_CalcOutput
subroutine ofk_adi_cb_AD_CalcOutput(t, u_h, p_h, x_h, xd_h, z_h, o_h, y_h, m_h, errStat, errMsg) bind(C, name='ofk_adi_cb_AD_CalcOutput')
   real(c_double), value :: t
   type(c_ptr), value :: u_h, p_h, x_h, xd_h, z_h, o_h, y_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(ADI_InputType), pointer :: u
   type(ADI_ParameterType), pointer :: p
   type(ADI_ContinuousStateType), pointer :: x
   type(ADI_DiscreteStateType), pointer :: xd
   type(ADI_ConstraintStateType), pointer :: z
   type(ADI_OtherStateType), pointer :: OtherState
   type(ADI_OutputType), pointer :: y
   type(ADI_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(u_h, u); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd)
   call c_f_pointer(z_h, z); call c_f_pointer(o_h, OtherState); call c_f_pointer(y_h, y); call c_f_pointer(m_h, m)
   call AD_CalcOutput(t, u%AD, p%AD, x%AD, xd%AD, z%AD, OtherState%AD, y%AD, m%AD, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_AD_CalcOutput
! ---- Init_MeshMap_For_ADI, Set_Inputs_For_ADI (MeshType and MeshMapType handles)
subroutine ofk_adi_cb_MeshMapCreate(src_h, dst_h, map_h, errStat, errMsg) bind(C, name='ofk_adi_cb_MeshMapCreate')
   type(c_ptr), value :: src_h, dst_h, map_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(MeshType), pointer :: src, dst
   type(MeshMapType), pointer :: map
   character(ErrMsgLen) :: msg
   call c_f_pointer(src_h, src); call c_f_pointer(dst_h, dst); call c_f_pointer(map_h, map)
   call MeshMapCreate(src, dst, map, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_MeshMapCreate
!> allocate(y_ED%ED_P_2_AD_P_R(y_ED%numBlades)) (which = 1) or y_ED%AD_P_2_AD_L_B (2), unguarded as in the pin
subroutine ofk_adi_cb_alloc_maps(y_h, which) bind(C, name='ofk_adi_cb_alloc_maps')
   type(c_ptr), value :: y_h
   integer(c_int), value :: which
   type(RotFED), pointer :: y_ED
   call c_f_pointer(y_h, y_ED)
   if (which == 1) then
      allocate(y_ED%ED_P_2_AD_P_R(y_ED%numBlades))
   else
      allocate(y_ED%AD_P_2_AD_L_B(y_ED%numBlades))
   end if
end subroutine ofk_adi_cb_alloc_maps
!> the two "elastic blades" stops (where = 1: Init_MeshMap_For_ADI, 2: Set_Inputs_For_ADI)
subroutine ofk_adi_cb_stop(where) bind(C, name='ofk_adi_cb_stop')
   integer(c_int), value :: where
   if (where == 1) then
      print*,'>>> Init_MeshMap_For_ADI, TODO coupling with elastic blades'
      STOP
   else
      print*,'>>> Set_Inputs_For_ADI: TODO Elastic Blades'
      STOP
   end if
end subroutine ofk_adi_cb_stop
real(ReKi) function ofk_adi_cb_TwoNorm(v) result(r) bind(C, name='ofk_adi_cb_TwoNorm')
   real(ReKi), intent(in) :: v(3)
   r = TwoNorm(v)
end function ofk_adi_cb_TwoNorm
!> trim(num2lstr(x)) for a ReKi (isInt = 0) or an integer (isInt /= 0); buf has 64 characters
subroutine ofk_adi_cb_Num2LStr(x, i, isInt, buf, n) bind(C, name='ofk_adi_cb_Num2LStr')
   real(ReKi), value :: x
   integer(c_int), value :: i, isInt
   character(kind=c_char), intent(inout) :: buf(64)
   integer(c_int), intent(out) :: n
   character(64) :: s
   if (isInt /= 0) then
      s = trim(num2lstr(i))
   else
      s = trim(num2lstr(x))
   end if
   n = len_trim(s)
   call ofk_adi_putmsg(s, buf)
end subroutine ofk_adi_cb_Num2LStr
subroutine ofk_adi_cb_Eye(orientation, errStat, errMsg) bind(C, name='ofk_adi_cb_Eye')
   real(R8Ki), intent(inout) :: orientation(3,3)
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   character(ErrMsgLen) :: msg
   call Eye(orientation, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_Eye
subroutine ofk_adi_cb_CreateInputPointMesh(mesh_h, pos, orientation, errStat, errMsg) bind(C, name='ofk_adi_cb_CreateInputPointMesh')
   type(c_ptr), value :: mesh_h
   real(ReKi), intent(in) :: pos(3)
   real(R8Ki), intent(in) :: orientation(3,3)
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(MeshType), pointer :: mesh
   character(ErrMsgLen) :: msg
   call c_f_pointer(mesh_h, mesh)
   call CreateInputPointMesh(mesh, pos, orientation, errStat, msg, hasMotion=.True., hasLoads=.False.)
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_CreateInputPointMesh
!> Transfer_Point_to_Point (line2 = 0) or Transfer_Point_to_Line2 (line2 /= 0)
subroutine ofk_adi_cb_Transfer(line2, src_h, dst_h, map_h, errStat, errMsg) bind(C, name='ofk_adi_cb_Transfer')
   integer(c_int), value :: line2
   type(c_ptr), value :: src_h, dst_h, map_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(*)
   type(MeshType), pointer :: src, dst
   type(MeshMapType), pointer :: map
   character(ErrMsgLen) :: msg
   call c_f_pointer(src_h, src); call c_f_pointer(dst_h, dst); call c_f_pointer(map_h, map)
   if (line2 == 0) then
      call Transfer_Point_to_Point(src, dst, map, errStat, msg)
   else
      call Transfer_Point_to_Line2(src, dst, map, errStat, msg)
   end if
   if (errStat /= ErrID_None) call ofk_adi_putmsg(msg, errMsg)
end subroutine ofk_adi_cb_Transfer

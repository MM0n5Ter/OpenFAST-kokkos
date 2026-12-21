! Unit olaf-rest, sub-unit S1 fvw-step-glue: the Fortran routines the C++ glue (olaf-rest/fvw_glue.cpp) calls back.
! #include in the contains part of module FVW (the overlay), inside #ifdef OPENFAST_KOKKOS. Each thunk turns the
! addresses it gets into Fortran pointers (c_f_pointer) and makes the pin's call with the pin's arguments (pin FVW.f90
! line in the comment). errMsg (ErrMsgLen characters) is written only when errStat /= ErrID_None, except in
! ofk_fvwg_cb_FakeGroundEffect. u1/af1 are the first elements of contiguous arrays (the shim checks is_contiguous).
subroutine ofk_fvwg_cb_consts(c) bind(C, name='ofk_fvwg_cb_consts')
   type(ofk_fvwg_consts_t), intent(out) :: c
   call ofk_views_anchor_FVW()   ! keeps the view modules in the link (notes/types-views.md, rule 8)
   c%ErrID_None = ErrID_None
   c%ErrID_Fatal = ErrID_Fatal
   c%AbortErrLev = AbortErrLev
   c%ErrMsgLen = ErrMsgLen
   c%idEuler1 = idEuler1
   c%idRK4 = idRK4
   c%idCircPrescribed = idCircPrescribed
end subroutine ofk_fvwg_cb_consts
subroutine ofk_fvwg_putmsg(msg, c)
   character(ErrMsgLen), intent(in) :: msg
   character(kind=c_char), intent(inout) :: c(ErrMsgLen)
   integer :: i
   do i = 1, ErrMsgLen
      c(i) = msg(i:i)
   end do
end subroutine ofk_fvwg_putmsg
subroutine ofk_fvwg_cb_wrscr(s, n) bind(C, name='ofk_fvwg_cb_wrscr')
   integer(c_int), value :: n
   character(kind=c_char), intent(in) :: s(n)
   character(len=n) :: str
   integer :: i
   do i = 1, n
      str(i:i) = s(i)
   end do
   call WrScr(str)
end subroutine ofk_fvwg_cb_wrscr
!> The locals uInterp and z_guess of FVW_UpdateStates (pin :582, :585), default-initialised like the pin's locals.
subroutine ofk_fvwg_cb_new_locals(ui_h, zg_h) bind(C, name='ofk_fvwg_cb_new_locals')
   type(c_ptr), intent(out) :: ui_h, zg_h
   type(FVW_InputType), pointer :: ui
   type(FVW_ConstraintStateType), pointer :: zg
   allocate(ui, zg)
   ui_h = c_loc(ui)
   zg_h = c_loc(zg)
end subroutine ofk_fvwg_cb_new_locals
!> CleanUp (pin :784-788): errors not trapped, as in the pin.
subroutine ofk_fvwg_cb_del_locals(ui_h, zg_h) bind(C, name='ofk_fvwg_cb_del_locals')
   type(c_ptr), value :: ui_h, zg_h
   type(FVW_InputType), pointer :: ui
   type(FVW_ConstraintStateType), pointer :: zg
   integer(IntKi) :: ErrStat2
   character(ErrMsgLen) :: ErrMsg2
   call c_f_pointer(ui_h, ui)
   call c_f_pointer(zg_h, zg)
   call FVW_DestroyConstrState(zg, ErrStat2, ErrMsg2)
   call FVW_DestroyInput(ui, ErrStat2, ErrMsg2)
   deallocate(ui, zg)
end subroutine ofk_fvwg_cb_del_locals
subroutine ofk_fvwg_cb_CopyInput(u1_h, nU, ui_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_CopyInput')   ! pin :629
   type(c_ptr), value :: u1_h, ui_h
   integer(c_int), value :: nU
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_InputType), pointer :: u(:), ui
   character(ErrMsgLen) :: msg
   call c_f_pointer(u1_h, u, [nU])
   call c_f_pointer(ui_h, ui)
   call FVW_CopyInput(u(2), ui, MESH_NEWCOPY, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_CopyInput
subroutine ofk_fvwg_cb_ExtrapInterp(u1_h, nUt, utimes, ui_h, t, errStat, errMsg) bind(C, name='ofk_fvwg_cb_ExtrapInterp')   ! pin :630, :710
   type(c_ptr), value :: u1_h, ui_h
   integer(c_int), value :: nUt
   real(c_double), intent(in) :: utimes(nUt)
   real(c_double), value :: t
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_InputType), pointer :: u(:), ui
   character(ErrMsgLen) :: msg
   call c_f_pointer(u1_h, u, [nUt])
   call c_f_pointer(ui_h, ui)
   call FVW_Input_ExtrapInterp(u(1:nUt), utimes(:), ui, t, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_ExtrapInterp
subroutine ofk_fvwg_cb_Wings_Panelling(u_h, p_h, m_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_Wings_Panelling')   ! pin :631, :711, :1447
   type(c_ptr), value :: u_h, p_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_InputType), pointer :: u
   type(FVW_ParameterType), pointer :: p
   type(FVW_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(u_h, u)
   call c_f_pointer(p_h, p)
   call c_f_pointer(m_h, m)
   call Wings_Panelling(u%WingsMesh, p, m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_Wings_Panelling
subroutine ofk_fvwg_cb_Map_LL_NW(p_h, m_h, z_h, x_h, ShedScale, errStat, errMsg) bind(C, name='ofk_fvwg_cb_Map_LL_NW')
   type(c_ptr), value :: p_h, m_h, z_h, x_h
   real(ReKi), value :: ShedScale
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_MiscVarType), pointer :: m
   type(FVW_ConstraintStateType), pointer :: z
   type(FVW_ContinuousStateType), pointer :: x
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p)
   call c_f_pointer(m_h, m)
   call c_f_pointer(z_h, z)
   call c_f_pointer(x_h, x)
   call Map_LL_NW(p, m, z, x, ShedScale, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_Map_LL_NW
subroutine ofk_fvwg_cb_Map_NW_FW(p_h, m_h, z_h, x_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_Map_NW_FW')
   type(c_ptr), value :: p_h, m_h, z_h, x_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_MiscVarType), pointer :: m
   type(FVW_ConstraintStateType), pointer :: z
   type(FVW_ContinuousStateType), pointer :: x
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p)
   call c_f_pointer(m_h, m)
   call c_f_pointer(z_h, z)
   call c_f_pointer(x_h, x)
   call Map_NW_FW(p, m, z, x, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_Map_NW_FW
!> Both pin call sites (:1457, :1749) pass p%InductionAtCP and iDepthStart = 1.
subroutine ofk_fvwg_cb_LiftingLineInducedVelocities(p_h, x_h, m_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_LiftingLineInducedVelocities')
   type(c_ptr), value :: p_h, x_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p)
   call c_f_pointer(x_h, x)
   call c_f_pointer(m_h, m)
   call LiftingLineInducedVelocities(p, x, p%InductionAtCP, 1, m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_LiftingLineInducedVelocities
subroutine ofk_fvwg_cb_AlphaVrel_Generic(M_ag, Vstr, Vind, Vwnd, KinVisc, Chord, Vrel, alpha, Re) bind(C, name='ofk_fvwg_cb_AlphaVrel_Generic')   ! pin :1770
   real(R8Ki), intent(in) :: M_ag(3,3)
   real(ReKi), intent(in) :: Vstr(3), Vind(3), Vwnd(3), KinVisc, Chord
   real(ReKi), intent(out) :: Vrel, alpha, Re
   call AlphaVrel_Generic(M_ag, Vstr, Vind, Vwnd, KinVisc, Chord, Vrel, alpha, Re)
end subroutine ofk_fvwg_cb_AlphaVrel_Generic
subroutine ofk_fvwg_cb_DistributeRequestedWind_NWFW(u1_h, p_h, m_h) bind(C, name='ofk_fvwg_cb_DistributeRequestedWind_NWFW')   ! pin :645
   type(c_ptr), value :: u1_h, p_h, m_h
   type(FVW_InputType), pointer :: u1
   type(FVW_ParameterType), pointer :: p
   type(FVW_MiscVarType), pointer :: m
   call c_f_pointer(u1_h, u1)
   call c_f_pointer(p_h, p)
   call c_f_pointer(m_h, m)
   call DistributeRequestedWind_NWFW(u1%V_wind, p, m)
end subroutine ofk_fvwg_cb_DistributeRequestedWind_NWFW
!> pin :649, :680: the status of the copy is not checked.
subroutine ofk_fvwg_cb_CopyContState(src_h, dst_h) bind(C, name='ofk_fvwg_cb_CopyContState')
   type(c_ptr), value :: src_h, dst_h
   type(FVW_ContinuousStateType), pointer :: src, dst
   integer(IntKi) :: ErrStat2
   character(ErrMsgLen) :: ErrMsg2
   call c_f_pointer(src_h, src)
   call c_f_pointer(dst_h, dst)
   call FVW_CopyContState(src, dst, 0, ErrStat2, ErrMsg2)
end subroutine ofk_fvwg_cb_CopyContState
subroutine ofk_fvwg_cb_Euler1(t, ui_h, p_h, x_h, xd_h, z_h, o_h, m_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_Euler1')   ! pin :653
   real(c_double), value :: t
   type(c_ptr), value :: ui_h, p_h, x_h, xd_h, z_h, o_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_InputType), pointer :: ui
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_DiscreteStateType), pointer :: xd
   type(FVW_ConstraintStateType), pointer :: z
   type(FVW_OtherStateType), pointer :: o
   type(FVW_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(ui_h, ui); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd)
   call c_f_pointer(z_h, z); call c_f_pointer(o_h, o); call c_f_pointer(m_h, m)
   call FVW_Euler1(t, ui, p, x, xd, z, o, m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_Euler1
subroutine ofk_fvwg_cb_RK4(t, u1_h, nU, utimes, nUt, p_h, x_h, xd_h, z_h, o_h, m_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_RK4')   ! pin :655
   real(c_double), value :: t
   type(c_ptr), value :: u1_h, p_h, x_h, xd_h, z_h, o_h, m_h
   integer(c_int), value :: nU, nUt
   real(c_double), intent(in) :: utimes(nUt)
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_InputType), pointer :: u(:)
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_DiscreteStateType), pointer :: xd
   type(FVW_ConstraintStateType), pointer :: z
   type(FVW_OtherStateType), pointer :: o
   type(FVW_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(u1_h, u, [nU]); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd)
   call c_f_pointer(z_h, z); call c_f_pointer(o_h, o); call c_f_pointer(m_h, m)
   call FVW_RK4(t, u, utimes, p, x, xd, z, o, m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_RK4
subroutine ofk_fvwg_cb_PropagateWake(p_h, m_h, z_h, x_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_PropagateWake')   ! pin :668, :675
   type(c_ptr), value :: p_h, m_h, z_h, x_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_MiscVarType), pointer :: m
   type(FVW_ConstraintStateType), pointer :: z
   type(FVW_ContinuousStateType), pointer :: x
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p); call c_f_pointer(m_h, m); call c_f_pointer(z_h, z); call c_f_pointer(x_h, x)
   call PropagateWake(p, m, z, x, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_PropagateWake
!> pin :706: t is t+DTaero; the two states and times as the pin's array constructors.
subroutine ofk_fvwg_cb_ContStates_Interp(t, p_h, x_h, m_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_ContStates_Interp')
   real(c_double), value :: t
   type(c_ptr), value :: p_h, x_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(m_h, m)
   call FVW_ContStates_Interp(t, (/m%x1, m%x2/), (/m%t1, m%t2/), p, x, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_ContStates_Interp
!> pin :723-726: allocate(z_guess%W(p%nWings)); z_guess%W(iW)%Gamma_LL = z%W(iW)%Gamma_LL (allocation on assignment)
subroutine ofk_fvwg_cb_zguess_fill(p_h, z_h, zg_h) bind(C, name='ofk_fvwg_cb_zguess_fill')
   type(c_ptr), value :: p_h, z_h, zg_h
   type(FVW_ParameterType), pointer :: p
   type(FVW_ConstraintStateType), pointer :: z, zg
   integer(IntKi) :: iW
   call c_f_pointer(p_h, p); call c_f_pointer(z_h, z); call c_f_pointer(zg_h, zg)
   allocate(zg%W(p%nWings))
   do iW=1,p%nWings
      zg%W(iW)%Gamma_LL = z%W(iW)%Gamma_LL
   enddo
end subroutine ofk_fvwg_cb_zguess_fill
!> pin :727, through the Fortran entry: z_out is intent(out) there (audit G5).
subroutine ofk_fvwg_cb_CalcConstrStateResidual(t, ui_h, p_h, x_h, xd_h, zg_h, o_h, m_h, z_h, af1_h, nAF, iLabel, errStat, errMsg) &
      bind(C, name='ofk_fvwg_cb_CalcConstrStateResidual')
   real(c_double), value :: t
   type(c_ptr), value :: ui_h, p_h, x_h, xd_h, zg_h, o_h, m_h, z_h, af1_h
   integer(c_int), value :: nAF, iLabel
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_InputType), pointer :: ui
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_DiscreteStateType), pointer :: xd
   type(FVW_ConstraintStateType), pointer :: zg, z
   type(FVW_OtherStateType), pointer :: o
   type(FVW_MiscVarType), pointer :: m
   type(AFI_ParameterType), pointer :: AFInfo(:)
   character(ErrMsgLen) :: msg
   call c_f_pointer(ui_h, ui); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd)
   call c_f_pointer(zg_h, zg); call c_f_pointer(o_h, o); call c_f_pointer(m_h, m); call c_f_pointer(z_h, z)
   call c_f_pointer(af1_h, AFInfo, [nAF])
   call FVW_CalcConstrStateResidual(t, ui, p, x, xd, zg, o, m, z, AFInfo, errStat, msg, iLabel)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_CalcConstrStateResidual
!> pin :750: called with FVW_UpdateStates' own pair, which it resets (audit G3): errMsg always written.
subroutine ofk_fvwg_cb_FakeGroundEffect(p_h, x_h, m_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_FakeGroundEffect')
   type(c_ptr), value :: p_h, x_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(m_h, m)
   call FakeGroundEffect(p, x, m, errStat, msg)
   call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_FakeGroundEffect
subroutine ofk_fvwg_cb_SetRequestedWindPoints(p_h, x_h, m_h) bind(C, name='ofk_fvwg_cb_SetRequestedWindPoints')   ! pin :753
   type(c_ptr), value :: p_h, x_h, m_h
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_MiscVarType), pointer :: m
   call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(m_h, m)
   call SetRequestedWindPoints(m%r_wind, x, p, m)
end subroutine ofk_fvwg_cb_SetRequestedWindPoints
!> pin :1810, inside UA_UpdateState_Wrapper's double loop (node i of wing j).
subroutine ofk_fvwg_cb_UA_UpdateStates(i, j, t, n, uTimes, p_h, x_h, xd_h, o_h, m_h, af1_h, nAF, errStat, errMsg) &
      bind(C, name='ofk_fvwg_cb_UA_UpdateStates')
   use UnsteadyAero, only: UA_UpdateStates
   integer(c_int), value :: i, j, n, nAF
   real(c_double), value :: t
   real(c_double), intent(in) :: uTimes(2)
   type(c_ptr), value :: p_h, x_h, xd_h, o_h, m_h, af1_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_DiscreteStateType), pointer :: xd
   type(FVW_OtherStateType), pointer :: OtherState
   type(FVW_MiscVarType), pointer :: m
   type(AFI_ParameterType), pointer :: AFInfo(:)
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd); call c_f_pointer(o_h, OtherState)
   call c_f_pointer(m_h, m); call c_f_pointer(af1_h, AFInfo, [nAF])
   call UA_UpdateStates( i, 1, t, n, m%W(j)%u_UA(i,:), uTimes, m%W(j)%p_UA, x%UA(j), xd%UA(j), OtherState%UA(j), AFInfo(p%W(j)%AFIndx(i,1)), m%W(j)%m_UA, errStat, msg )
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_UA_UpdateStates
!> NodeText of UA_UpdateState_Wrapper (pin :1821-1826): character(25), truncated (audit G19).
subroutine ofk_fvwg_cb_NodeText(i, j, text) bind(C, name='ofk_fvwg_cb_NodeText')
   integer(c_int), value :: i, j
   character(kind=c_char), intent(out) :: text(25)
   character(25) :: NodeText
   integer :: k
   NodeText = '(nd:'//trim(num2lstr(i))//' bld:'//trim(num2lstr(j))//')'
   do k = 1, 25
      text(k) = NodeText(k:k)
   end do
end subroutine ofk_fvwg_cb_NodeText
!> pin :1859, :1863 (node j of wing iW, InputIndex = 2).
subroutine ofk_fvwg_cb_UA_CalcOutput(j, iW, t, p_h, x_h, xd_h, o_h, m_h, af1_h, nAF, errStat, errMsg) bind(C, name='ofk_fvwg_cb_UA_CalcOutput')
   use UnsteadyAero, only: UA_CalcOutput
   integer(c_int), value :: j, iW, nAF
   real(c_double), value :: t
   type(c_ptr), value :: p_h, x_h, xd_h, o_h, m_h, af1_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_DiscreteStateType), pointer :: xd
   type(FVW_OtherStateType), pointer :: OtherState
   type(FVW_MiscVarType), pointer :: m
   type(AFI_ParameterType), pointer :: AFInfo(:)
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(xd_h, xd); call c_f_pointer(o_h, OtherState)
   call c_f_pointer(m_h, m); call c_f_pointer(af1_h, AFInfo, [nAF])
   call UA_CalcOutput(j, 1, t, m%W(iW)%u_UA(j,2), m%W(iW)%p_UA, x%UA(iW), xd%UA(iW), OtherState%UA(iW), AFInfo(p%W(iW)%AFindx(j,1)), m%W(iW)%y_UA, m%W(iW)%m_UA, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_UA_CalcOutput
subroutine ofk_fvwg_cb_DistributeRequestedWind_LL(u_h, p_h, m_h) bind(C, name='ofk_fvwg_cb_DistributeRequestedWind_LL')   ! pin :1378
   type(c_ptr), value :: u_h, p_h, m_h
   type(FVW_InputType), pointer :: u
   type(FVW_ParameterType), pointer :: p
   type(FVW_MiscVarType), pointer :: m
   call c_f_pointer(u_h, u); call c_f_pointer(p_h, p); call c_f_pointer(m_h, m)
   call DistributeRequestedWind_LL(u%V_wind, p, m)
end subroutine ofk_fvwg_cb_DistributeRequestedWind_LL
!> pin :1384-1386: allocate(z_out%W(p%nWings)); AllocAry(Gamma_LL, nSpan) (its status is not checked)
subroutine ofk_fvwg_cb_alloc_zout(p_h, z_h) bind(C, name='ofk_fvwg_cb_alloc_zout')
   type(c_ptr), value :: p_h, z_h
   type(FVW_ParameterType), pointer :: p
   type(FVW_ConstraintStateType), pointer :: z_out
   integer(IntKi) :: iW, ErrStat2
   character(ErrMsgLen) :: ErrMsg2
   call c_f_pointer(p_h, p); call c_f_pointer(z_h, z_out)
   allocate(z_out%W(p%nWings))
   do iW= 1,p%nWings
      call AllocAry( z_out%W(iW)%Gamma_LL,  p%W(iW)%nSpan, 'Lifting line Circulation', ErrStat2, ErrMsg2);
   enddo
end subroutine ofk_fvwg_cb_alloc_zout
subroutine ofk_fvwg_cb_Wings_ComputeCirculation(t, z_h, zg_h, p_h, x_h, m_h, af1_h, nAF, iLabel, errStat, errMsg) &
      bind(C, name='ofk_fvwg_cb_Wings_ComputeCirculation')   ! pin :1390
   real(c_double), value :: t
   type(c_ptr), value :: z_h, zg_h, p_h, x_h, m_h, af1_h
   integer(c_int), value :: nAF, iLabel
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ConstraintStateType), pointer :: z, zg
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_MiscVarType), pointer :: m
   type(AFI_ParameterType), pointer :: AFInfo(:)
   character(ErrMsgLen) :: msg
   call c_f_pointer(z_h, z); call c_f_pointer(zg_h, zg); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x)
   call c_f_pointer(m_h, m); call c_f_pointer(af1_h, AFInfo, [nAF])
   call Wings_ComputeCirculation(t, z, zg, p, x, m, AFInfo, errStat, msg, iLabel)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_Wings_ComputeCirculation
subroutine ofk_fvwg_cb_srcPnl_ExtVelocities_OnPanels(u_h, p_h, x_h, m_h, errStat, errMsg) &
      bind(C, name='ofk_fvwg_cb_srcPnl_ExtVelocities_OnPanels')   ! pin :1403
   type(c_ptr), value :: u_h, p_h, x_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_InputType), pointer :: u
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(u_h, u); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(m_h, m)
   call srcPnl_ExtVelocities_OnPanels(u, p, x, m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_srcPnl_ExtVelocities_OnPanels
subroutine ofk_fvwg_cb_sigma_alloc(p_h, z_h) bind(C, name='ofk_fvwg_cb_sigma_alloc')   ! pin :1408
   type(c_ptr), value :: p_h, z_h
   type(FVW_ParameterType), pointer :: p
   type(FVW_ConstraintStateType), pointer :: z_out
   call c_f_pointer(p_h, p); call c_f_pointer(z_h, z_out)
   if (.not.allocated(z_out%SrcPnl%Sigma)) allocate(z_out%SrcPnl%Sigma(p%SrcPnl%n))
end subroutine ofk_fvwg_cb_sigma_alloc
subroutine ofk_fvwg_cb_srcPnl_solve(p_h, m_h, z_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_srcPnl_solve')   ! pin :1410
   type(c_ptr), value :: p_h, m_h, z_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_ParameterType), pointer :: p
   type(FVW_MiscVarType), pointer :: m
   type(FVW_ConstraintStateType), pointer :: z_out
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p); call c_f_pointer(m_h, m); call c_f_pointer(z_h, z_out)
   call srcPnl_solve(p%SrcPnl, m%SrcPnl, z_out%SrcPnl, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_srcPnl_solve
subroutine ofk_fvwg_cb_sigma_from_rhs(m_h, z_h) bind(C, name='ofk_fvwg_cb_sigma_from_rhs')   ! pin :1412 (allocation on assignment)
   type(c_ptr), value :: m_h, z_h
   type(FVW_MiscVarType), pointer :: m
   type(FVW_ConstraintStateType), pointer :: z_out
   call c_f_pointer(m_h, m); call c_f_pointer(z_h, z_out)
   z_out%SrcPnl%Sigma = m%SrcPnl%RHS
end subroutine ofk_fvwg_cb_sigma_from_rhs
subroutine ofk_fvwg_cb_srcPnl_calcOutput(p_h, m_h, z_h) bind(C, name='ofk_fvwg_cb_srcPnl_calcOutput')   ! pin :1514
   type(c_ptr), value :: p_h, m_h, z_h
   type(FVW_ParameterType), pointer :: p
   type(FVW_MiscVarType), pointer :: m
   type(FVW_ConstraintStateType), pointer :: z
   call c_f_pointer(p_h, p); call c_f_pointer(m_h, m); call c_f_pointer(z_h, z)
   call srcPnl_calcOutput(p%SrcPnl, m%SrcPnl, z%SrcPnl, p%AirDens)
end subroutine ofk_fvwg_cb_srcPnl_calcOutput
!> The milestone notices of FVW_CalcOutput (pin :1519-1534). The three `save` flags stay here, in Fortran (audit G1):
!! shared by every instance of the process, as the pin's.
subroutine ofk_fvwg_cb_notices(t, iStepFVW, p_h) bind(C, name='ofk_fvwg_cb_notices')
   real(c_double), value :: t
   integer(c_int), value :: iStepFVW
   type(c_ptr), value :: p_h
   type(FVW_ParameterType), pointer :: p
   logical, save :: FirstNotice_FreeNearWake = .true.
   logical, save :: FirstNotice_NearWake = .true.
   logical, save :: FirstNotice_FullWake = .true.
   integer(IntKi) :: nP
   call c_f_pointer(p_h, p)
   if (FirstNotice_FullWake .and. iStepFVW == p%nNWMax+p%nFWMax) then
      nP = CountCPs(p, p%nNWMax, p%nFWMax)
      call WrScr(NewLine//'[INFO] OLAF wake is at full extent - '//trim(num2lstr(t))//'s, '//trim(num2lstr(nP))//' points.')
      FirstNotice_FullWake     = .false.
      FirstNotice_NearWake     = .false.
      FirstNotice_FreeNearWake = .false.
   elseif (FirstNotice_NearWake .and. iStepFVW == p%nNWMax) then  ! implies p%nFWMax > 0
      nP = CountCPs(p, p%nNWMax,  0_IntKi)
      call WrScr(NewLine//'[INFO] OLAF near wake is at full extent - '//trim(num2lstr(t))//'s, '//trim(num2lstr(nP))//' points.')
      FirstNotice_NearWake     = .false.
      FirstNotice_FreeNearWake = .false.
   elseif (FirstNotice_FreeNearWake .and. iStepFVW == p%nNWFree) then ! implies p%nNWFree<p%nNWMax
      nP = CountCPs(p, p%nNWFree, 0_IntKi)
      call WrScr(NewLine//'[INFO] OLAF free near wake is at full extent - '//trim(num2lstr(t))//'s, '//trim(num2lstr(nP))//' points.')
      FirstNotice_FreeNearWake = .false.
   end if
end subroutine ofk_fvwg_cb_notices
subroutine ofk_fvwg_cb_WriteVTKOutputs(t, VTKstep, u_h, p_h, x_h, z_h, m_h, errStat, errMsg) bind(C, name='ofk_fvwg_cb_WriteVTKOutputs')   ! pin :1539, :1541
   real(c_double), value :: t
   integer(c_int), value :: VTKstep
   type(c_ptr), value :: u_h, p_h, x_h, z_h, m_h
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   type(FVW_InputType), pointer :: u
   type(FVW_ParameterType), pointer :: p
   type(FVW_ContinuousStateType), pointer :: x
   type(FVW_ConstraintStateType), pointer :: z
   type(FVW_MiscVarType), pointer :: m
   character(ErrMsgLen) :: msg
   call c_f_pointer(u_h, u); call c_f_pointer(p_h, p); call c_f_pointer(x_h, x); call c_f_pointer(z_h, z)
   call c_f_pointer(m_h, m)
   call WriteVTKOutputs(t, .False., VTKstep, u, p, x, z, m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_fvwg_putmsg(msg, errMsg)
end subroutine ofk_fvwg_cb_WriteVTKOutputs

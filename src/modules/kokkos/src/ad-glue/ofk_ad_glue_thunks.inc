! Unit ad-glue: the Fortran routines the C++ glue (ad_glue.cpp) calls back. #include in the contains part of module
! AeroDyn (the overlay), inside #ifdef OPENFAST_KOKKOS. Each thunk turns the addresses it gets into Fortran pointers
! (c_f_pointer) and makes the pin's call with the pin's arguments. errMsg is written only when errStat /= ErrID_None.
! Dummy names: u, p, m, o, x, xd, y are the AD_* types; ru, rp, rm, ry, rx, rxd, ro the Rot* types; b*, a*, f* the BEMT,
! AeroAcoustics and FVW types.
!> Parameters and module variables the glue tests against.
subroutine ofk_adg_cb_consts(c) bind(C, name='ofk_adg_cb_consts')
   type(ofk_adg_consts_t), intent(out) :: c
   call ofk_views_anchor_AeroDyn()   ! keeps the view modules in the link (notes/types-views.md, rule 8)
   c%ErrID_None = ErrID_None
   c%AbortErrLev = AbortErrLev
   c%ErrMsgLen = ErrMsgLen
   c%WakeMod_FVW = WakeMod_FVW
   c%TwrAero_none = TwrAero_none
   c%GSAero_none = GSAero_none
   c%MHK_None = MHK_None
end subroutine ofk_adg_cb_consts
subroutine ofk_adg_putmsg(msg, c)
   character(ErrMsgLen), intent(in) :: msg
   character(kind=c_char), intent(inout) :: c(ErrMsgLen)
   integer :: i
   do i = 1, ErrMsgLen
      c(i) = msg(i:i)
   end do
end subroutine ofk_adg_putmsg
integer(c_int) function ofk_adg_cb_adw_wake_sliceable(p_h) result(ok) bind(C, name='ofk_adg_cb_adw_wake_sliceable')
   type(c_ptr), value :: p_h
   type(AD_ParameterType), pointer :: p
   call c_f_pointer(p_h, p)
   ok = merge(1_c_int, 0_c_int, ofk_adw_wake_sliceable(p))
end function ofk_adg_cb_adw_wake_sliceable
!> x_hat_disk and one blade's m%R_li(:,:,:,k), as RotWriteOutputs passes them.
subroutine ofk_adg_cb_MeshOrientation_Rel2Hub(Mesh1_h, HubMotion_h, x_hat_disk, R) bind(C, name='ofk_adg_cb_MeshOrientation_Rel2Hub')
   type(c_ptr), value :: Mesh1_h, HubMotion_h
   real(R8Ki), intent(in) :: x_hat_disk(3)
   real(R8Ki), intent(inout) :: R(3,3,*)
   type(MeshType), pointer :: Mesh1, HubMotion
   call c_f_pointer(Mesh1_h, Mesh1)
   call c_f_pointer(HubMotion_h, HubMotion)
   call Calculate_MeshOrientation_Rel2Hub(Mesh1, HubMotion, x_hat_disk, R(:,:,1:Mesh1%NNodes))
end subroutine ofk_adg_cb_MeshOrientation_Rel2Hub
subroutine ofk_adg_cb_AD_CalcWind(t, u_h, FlowField_h, p_h, m_h, o_h, Inflow_h, skipWake, errStat, errMsg) bind(C, name='ofk_adg_cb_AD_CalcWind')
   type(c_ptr), value :: u_h, p_h, m_h, o_h, Inflow_h
   real(c_double), value :: t
   type(AD_InputType), pointer :: u
   type(AD_ParameterType), pointer :: p
   type(AD_MiscVarType), pointer :: m
   type(AD_OtherStateType), pointer :: o
   type(AD_InflowType), pointer :: Inflow
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   integer(c_int), value :: skipWake
   type(c_ptr), value :: FlowField_h
   type(FlowFieldType), pointer :: FlowField
   call c_f_pointer(u_h, u)
   call c_f_pointer(p_h, p)
   call c_f_pointer(m_h, m)
   call c_f_pointer(o_h, o)
   call c_f_pointer(Inflow_h, Inflow)
   FlowField => null()
   if (c_associated(FlowField_h)) call c_f_pointer(FlowField_h, FlowField)
   if (skipWake /= 0) then
      call AD_CalcWind(t, u, FlowField, p, m, o, Inflow, errStat, msg, ofkSkipWake=.true.)
   else
      call AD_CalcWind(t, u, FlowField, p, m, o, Inflow, errStat, msg)
   end if
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_AD_CalcWind
subroutine ofk_adg_cb_adw_wake_read(t, p_h, m_h, o_h, Inflow_h, errStat, errMsg) bind(C, name='ofk_adg_cb_adw_wake_read')
   type(c_ptr), value :: p_h, m_h, o_h, Inflow_h
   real(c_double), value :: t
   type(AD_ParameterType), pointer :: p
   type(AD_MiscVarType), pointer :: m
   type(AD_OtherStateType), pointer :: o
   type(AD_InflowType), pointer :: Inflow
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p)
   call c_f_pointer(m_h, m)
   call c_f_pointer(o_h, o)
   call c_f_pointer(Inflow_h, Inflow)
   call ofk_adw_wake_read(t, p, m, o, Inflow, 'CO', errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_adw_wake_read
subroutine ofk_adg_cb_SetInputsForFVW(p_h, u_h, tIndx, m_h, lendVwind, errStat, errMsg) bind(C, name='ofk_adg_cb_SetInputsForFVW')
   type(c_ptr), value :: p_h, u_h, m_h
   type(AD_ParameterType), pointer :: p
   type(AD_InputType), pointer :: u
   type(AD_MiscVarType), pointer :: m
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   integer(c_int), value :: tIndx, lendVwind
   real(ReKi), allocatable :: ofkV(:,:)
   call c_f_pointer(p_h, p)
   call c_f_pointer(u_h, u)
   call c_f_pointer(m_h, m)
   if (lendVwind /= 0) then
      ! unit ad-wind (a): V_wind is lent out, so SetInputsForFVW skips its copy + tower block (`allocated` test)
      call move_alloc(m%FVW_u(tIndx)%V_wind, ofkV)
      call SetInputsForFVW(p, u, tIndx, m, errStat, msg)
      call move_alloc(ofkV, m%FVW_u(tIndx)%V_wind)
   else
      call SetInputsForFVW(p, u, tIndx, m, errStat, msg)
   end if
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_SetInputsForFVW
subroutine ofk_adg_cb_adw_vwind_co(t, p_h, u_h, m_h, errStat, errMsg) bind(C, name='ofk_adg_cb_adw_vwind_co')
   type(c_ptr), value :: p_h, u_h, m_h
   real(c_double), value :: t
   type(AD_ParameterType), pointer :: p
   type(AD_InputType), pointer :: u
   type(AD_MiscVarType), pointer :: m
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(p_h, p)
   call c_f_pointer(u_h, u)
   call c_f_pointer(m_h, m)
   call ofk_adw_vwind_co(t, p, u, m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_adw_vwind_co
subroutine ofk_adg_cb_adw_dump_co(t, p_h, m_h) bind(C, name='ofk_adg_cb_adw_dump_co')
   type(c_ptr), value :: p_h, m_h
   real(c_double), value :: t
   type(AD_ParameterType), pointer :: p
   type(AD_MiscVarType), pointer :: m
   call c_f_pointer(p_h, p)
   call c_f_pointer(m_h, m)
   call ofk_adw_dump_co(t, p, m)
end subroutine ofk_adg_cb_adw_dump_co
subroutine ofk_adg_cb_FVW_CalcOutput(t, fu_h, fp_h, fx_h, fxd_h, fz_h, fo_h, fy_h, fm_h, errStat, errMsg) bind(C, name='ofk_adg_cb_FVW_CalcOutput')
   type(c_ptr), value :: fu_h, fp_h, fx_h, fxd_h, fz_h, fo_h, fy_h, fm_h
   real(c_double), value :: t
   type(FVW_InputType), pointer :: fu
   type(FVW_ParameterType), pointer :: fp
   type(FVW_ContinuousStateType), pointer :: fx
   type(FVW_DiscreteStateType), pointer :: fxd
   type(FVW_ConstraintStateType), pointer :: fz
   type(FVW_OtherStateType), pointer :: fo
   type(FVW_OutputType), pointer :: fy
   type(FVW_MiscVarType), pointer :: fm
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(fu_h, fu)
   call c_f_pointer(fp_h, fp)
   call c_f_pointer(fx_h, fx)
   call c_f_pointer(fxd_h, fxd)
   call c_f_pointer(fz_h, fz)
   call c_f_pointer(fo_h, fo)
   call c_f_pointer(fy_h, fy)
   call c_f_pointer(fm_h, fm)
   call FVW_CalcOutput(t, fu, fp, fx, fxd, fz, fo, fy, fm, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_FVW_CalcOutput
subroutine ofk_adg_cb_SetOutputsFromFVW(t, u_h, p_h, o_h, x_h, xd_h, m_h, y_h, errStat, errMsg) bind(C, name='ofk_adg_cb_SetOutputsFromFVW')
   type(c_ptr), value :: u_h, p_h, o_h, x_h, xd_h, m_h, y_h
   real(c_double), value :: t
   type(AD_InputType), pointer :: u
   type(AD_ParameterType), pointer :: p
   type(AD_OtherStateType), pointer :: o
   type(AD_ContinuousStateType), pointer :: x
   type(AD_DiscreteStateType), pointer :: xd
   type(AD_MiscVarType), pointer :: m
   type(AD_OutputType), pointer :: y
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(u_h, u)
   call c_f_pointer(p_h, p)
   call c_f_pointer(o_h, o)
   call c_f_pointer(x_h, x)
   call c_f_pointer(xd_h, xd)
   call c_f_pointer(m_h, m)
   call c_f_pointer(y_h, y)
   call SetOutputsFromFVW(t, u, p, o, x, xd, m, y, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_SetOutputsFromFVW
subroutine ofk_adg_cb_RotCavtCrit(u_h, p_h, m_h, errStat, errMsg) bind(C, name='ofk_adg_cb_RotCavtCrit')
   type(c_ptr), value :: u_h, p_h, m_h
   type(AD_InputType), pointer :: u
   type(AD_ParameterType), pointer :: p
   type(AD_MiscVarType), pointer :: m
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(u_h, u)
   call c_f_pointer(p_h, p)
   call c_f_pointer(m_h, m)
   call RotCavtCrit(u, p, m, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_RotCavtCrit
subroutine ofk_adg_cb_SetDisturbedInflow(rp_h, p_h, ru_h, RotInflow_h, GSInflow_h, rm_h, errStat, errMsg) bind(C, name='ofk_adg_cb_SetDisturbedInflow')
   type(c_ptr), value :: rp_h, p_h, ru_h, RotInflow_h, GSInflow_h, rm_h
   type(RotParameterType), pointer :: rp
   type(AD_ParameterType), pointer :: p
   type(RotInputType), pointer :: ru
   type(RotInflowType), pointer :: RotInflow
   type(ElemInflowType), pointer :: GSInflow
   type(RotMiscVarType), pointer :: rm
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(p_h, p)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(RotInflow_h, RotInflow)
   call c_f_pointer(GSInflow_h, GSInflow)
   call c_f_pointer(rm_h, rm)
   call SetDisturbedInflow(rp, p, ru, RotInflow, GSInflow, rm, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_SetDisturbedInflow
subroutine ofk_adg_cb_SetSectAvgInflow(t, rp_h, p_h, ru_h, RotInflow_h, rm_h, errStat, errMsg) bind(C, name='ofk_adg_cb_SetSectAvgInflow')
   type(c_ptr), value :: rp_h, p_h, ru_h, RotInflow_h, rm_h
   real(c_double), value :: t
   type(RotParameterType), pointer :: rp
   type(AD_ParameterType), pointer :: p
   type(RotInputType), pointer :: ru
   type(RotInflowType), pointer :: RotInflow
   type(RotMiscVarType), pointer :: rm
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(p_h, p)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(RotInflow_h, RotInflow)
   call c_f_pointer(rm_h, rm)
   call SetSectAvgInflow(t, rp, p, ru, RotInflow, rm, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_SetSectAvgInflow
subroutine ofk_adg_cb_SetInputsForBEMT(rp_h, p_h, ru_h, RotInflow_h, rm_h, indx, errStat, errMsg) bind(C, name='ofk_adg_cb_SetInputsForBEMT')
   type(c_ptr), value :: rp_h, p_h, ru_h, RotInflow_h, rm_h
   type(RotParameterType), pointer :: rp
   type(AD_ParameterType), pointer :: p
   type(RotInputType), pointer :: ru
   type(RotInflowType), pointer :: RotInflow
   type(RotMiscVarType), pointer :: rm
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   integer(c_int), value :: indx
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(p_h, p)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(RotInflow_h, RotInflow)
   call c_f_pointer(rm_h, rm)
   call SetInputsForBEMT(rp, p, ru, RotInflow, rm, indx, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_SetInputsForBEMT
subroutine ofk_adg_cb_BEMT_CalcOutput(t, bu_h, bp_h, bx_h, bxd_h, bz_h, bo_h, p_h, by_h, bm_h, errStat, errMsg) bind(C, name='ofk_adg_cb_BEMT_CalcOutput')
   type(c_ptr), value :: bu_h, bp_h, bx_h, bxd_h, bz_h, bo_h, p_h, by_h, bm_h
   real(c_double), value :: t
   type(BEMT_InputType), pointer :: bu
   type(BEMT_ParameterType), pointer :: bp
   type(BEMT_ContinuousStateType), pointer :: bx
   type(BEMT_DiscreteStateType), pointer :: bxd
   type(BEMT_ConstraintStateType), pointer :: bz
   type(BEMT_OtherStateType), pointer :: bo
   type(AD_ParameterType), pointer :: p
   type(BEMT_OutputType), pointer :: by
   type(BEMT_MiscVarType), pointer :: bm
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(bu_h, bu)
   call c_f_pointer(bp_h, bp)
   call c_f_pointer(bx_h, bx)
   call c_f_pointer(bxd_h, bxd)
   call c_f_pointer(bz_h, bz)
   call c_f_pointer(bo_h, bo)
   call c_f_pointer(p_h, p)
   call c_f_pointer(by_h, by)
   call c_f_pointer(bm_h, bm)
   call BEMT_CalcOutput(t, bu, bp, bx, bxd, bz, bo, p%AFI, by, bm, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_BEMT_CalcOutput
subroutine ofk_adg_cb_SetOutputsFromBEMT(rp_h, ru_h, rm_h, ry_h) bind(C, name='ofk_adg_cb_SetOutputsFromBEMT')
   type(c_ptr), value :: rp_h, ru_h, rm_h, ry_h
   type(RotParameterType), pointer :: rp
   type(RotInputType), pointer :: ru
   type(RotMiscVarType), pointer :: rm
   type(RotOutputType), pointer :: ry
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(ry_h, ry)
   call SetOutputsFromBEMT(rp, ru, rm, ry)
end subroutine ofk_adg_cb_SetOutputsFromBEMT
subroutine ofk_adg_cb_SetInputsForAA(rp_h, ru_h, RotInflow_h, rm_h, errStat, errMsg) bind(C, name='ofk_adg_cb_SetInputsForAA')
   type(c_ptr), value :: rp_h, ru_h, RotInflow_h, rm_h
   type(RotParameterType), pointer :: rp
   type(RotInputType), pointer :: ru
   type(RotInflowType), pointer :: RotInflow
   type(RotMiscVarType), pointer :: rm
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(RotInflow_h, RotInflow)
   call c_f_pointer(rm_h, rm)
   call SetInputsForAA(rp, ru, RotInflow, rm, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_SetInputsForAA
subroutine ofk_adg_cb_AA_CalcOutput(t, au_h, ap_h, axd_h, ao_h, ay_h, am_h, errStat, errMsg) bind(C, name='ofk_adg_cb_AA_CalcOutput')
   type(c_ptr), value :: au_h, ap_h, axd_h, ao_h, ay_h, am_h
   real(c_double), value :: t
   type(AA_InputType), pointer :: au
   type(AA_ParameterType), pointer :: ap
   type(AA_DiscreteStateType), pointer :: axd
   type(AA_OtherStateType), pointer :: ao
   type(AA_OutputType), pointer :: ay
   type(AA_MiscVarType), pointer :: am
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(au_h, au)
   call c_f_pointer(ap_h, ap)
   call c_f_pointer(axd_h, axd)
   call c_f_pointer(ao_h, ao)
   call c_f_pointer(ay_h, ay)
   call c_f_pointer(am_h, am)
   call AA_CalcOutput(t, au, ap, axd, ao, ay, am, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_AA_CalcOutput
subroutine ofk_adg_cb_ADTwr_CalcOutput(rp_h, ru_h, RotInflow_h, rm_h, ry_h, errStat, errMsg) bind(C, name='ofk_adg_cb_ADTwr_CalcOutput')
   type(c_ptr), value :: rp_h, ru_h, RotInflow_h, rm_h, ry_h
   type(RotParameterType), pointer :: rp
   type(RotInputType), pointer :: ru
   type(RotInflowType), pointer :: RotInflow
   type(RotMiscVarType), pointer :: rm
   type(RotOutputType), pointer :: ry
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(RotInflow_h, RotInflow)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(ry_h, ry)
   call ADTwr_CalcOutput(rp, ru, RotInflow, rm, ry, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_ADTwr_CalcOutput
subroutine ofk_adg_cb_ADGS_CalcOutput(pGS_h, ru_h, GSInflow_h, rm_h, ry_h, errStat, errMsg) bind(C, name='ofk_adg_cb_ADGS_CalcOutput')
   type(c_ptr), value :: pGS_h, ru_h, GSInflow_h, rm_h, ry_h
   type(GSParameterType), pointer :: pGS
   type(RotInputType), pointer :: ru
   type(ElemInflowType), pointer :: GSInflow
   type(RotMiscVarType), pointer :: rm
   type(RotOutputType), pointer :: ry
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(pGS_h, pGS)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(GSInflow_h, GSInflow)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(ry_h, ry)
   call ADGS_CalcOutput(pGS, ru, GSInflow, rm, ry, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_ADGS_CalcOutput
subroutine ofk_adg_cb_RotCalcBuoyantLoads(ru_h, rp_h, rm_h, ry_h, errStat, errMsg) bind(C, name='ofk_adg_cb_RotCalcBuoyantLoads')
   type(c_ptr), value :: ru_h, rp_h, rm_h, ry_h
   type(RotInputType), pointer :: ru
   type(RotParameterType), pointer :: rp
   type(RotMiscVarType), pointer :: rm
   type(RotOutputType), pointer :: ry
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(ry_h, ry)
   call RotCalcBuoyantLoads(ru, rp, rm, ry, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_RotCalcBuoyantLoads
subroutine ofk_adg_cb_RotCalcNacelleDrag(ru_h, rp_h, rm_h, ry_h, RotInflow_h, errStat, errMsg) bind(C, name='ofk_adg_cb_RotCalcNacelleDrag')
   type(c_ptr), value :: ru_h, rp_h, rm_h, ry_h, RotInflow_h
   type(RotInputType), pointer :: ru
   type(RotParameterType), pointer :: rp
   type(RotMiscVarType), pointer :: rm
   type(RotOutputType), pointer :: ry
   type(RotInflowType), pointer :: RotInflow
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(ry_h, ry)
   call c_f_pointer(RotInflow_h, RotInflow)
   call RotCalcNacelleDrag(ru, rp, rm, ry, RotInflow, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_RotCalcNacelleDrag
subroutine ofk_adg_cb_RotCalcAddedMassInertiaLoads(ru_h, rp_h, rm_h, ry_h, RotInflow_h, errStat, errMsg) bind(C, name='ofk_adg_cb_RotCalcAddedMassInertiaLoads')
   type(c_ptr), value :: ru_h, rp_h, rm_h, ry_h, RotInflow_h
   type(RotInputType), pointer :: ru
   type(RotParameterType), pointer :: rp
   type(RotMiscVarType), pointer :: rm
   type(RotOutputType), pointer :: ry
   type(RotInflowType), pointer :: RotInflow
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(ry_h, ry)
   call c_f_pointer(RotInflow_h, RotInflow)
   call RotCalcAddedMassInertiaLoads(ru, rp, rm, ry, RotInflow, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_RotCalcAddedMassInertiaLoads
subroutine ofk_adg_cb_TFin_CalcOutput(rp_h, p_h, ru_h, RotInflow_h, rm_h, ry_h, errStat, errMsg) bind(C, name='ofk_adg_cb_TFin_CalcOutput')
   type(c_ptr), value :: rp_h, p_h, ru_h, RotInflow_h, rm_h, ry_h
   type(RotParameterType), pointer :: rp
   type(AD_ParameterType), pointer :: p
   type(RotInputType), pointer :: ru
   type(RotInflowType), pointer :: RotInflow
   type(RotMiscVarType), pointer :: rm
   type(RotOutputType), pointer :: ry
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(p_h, p)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(RotInflow_h, RotInflow)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(ry_h, ry)
   call TFin_CalcOutput(rp, p, ru, RotInflow, rm, ry, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_TFin_CalcOutput
subroutine ofk_adg_cb_Calc_WriteOutput(rp_h, p_h, ru_h, RotInflow_h, rx_h, rm_h, m_h, ry_h, ro_h, rxd_h, indx, iRot, errStat, errMsg) bind(C, name='ofk_adg_cb_Calc_WriteOutput')
   type(c_ptr), value :: rp_h, p_h, ru_h, RotInflow_h, rx_h, rm_h, m_h, ry_h, ro_h, rxd_h
   type(RotParameterType), pointer :: rp
   type(AD_ParameterType), pointer :: p
   type(RotInputType), pointer :: ru
   type(RotInflowType), pointer :: RotInflow
   type(RotContinuousStateType), pointer :: rx
   type(RotMiscVarType), pointer :: rm
   type(AD_MiscVarType), pointer :: m
   type(RotOutputType), pointer :: ry
   type(RotOtherStateType), pointer :: ro
   type(RotDiscreteStateType), pointer :: rxd
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   integer(c_int), value :: indx, iRot
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(p_h, p)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(RotInflow_h, RotInflow)
   call c_f_pointer(rx_h, rx)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(m_h, m)
   call c_f_pointer(ry_h, ry)
   call c_f_pointer(ro_h, ro)
   call c_f_pointer(rxd_h, rxd)
   call Calc_WriteOutput(rp, p, ru, RotInflow, rx, rm, m, ry, ro, rxd, indx, iRot, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_Calc_WriteOutput
subroutine ofk_adg_cb_Calc_WriteAllBldNdOutput(rp_h, p_h, ru_h, rm_h, m_h, rx_h, ry_h, ro_h, RotInflow_h, indx, iRot, errStat, errMsg) bind(C, name='ofk_adg_cb_Calc_WriteAllBldNdOutput')
   type(c_ptr), value :: rp_h, p_h, ru_h, rm_h, m_h, rx_h, ry_h, ro_h, RotInflow_h
   type(RotParameterType), pointer :: rp
   type(AD_ParameterType), pointer :: p
   type(RotInputType), pointer :: ru
   type(RotMiscVarType), pointer :: rm
   type(AD_MiscVarType), pointer :: m
   type(RotContinuousStateType), pointer :: rx
   type(RotOutputType), pointer :: ry
   type(RotOtherStateType), pointer :: ro
   type(RotInflowType), pointer :: RotInflow
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   integer(c_int), value :: indx, iRot
   call c_f_pointer(rp_h, rp)
   call c_f_pointer(p_h, p)
   call c_f_pointer(ru_h, ru)
   call c_f_pointer(rm_h, rm)
   call c_f_pointer(m_h, m)
   call c_f_pointer(rx_h, rx)
   call c_f_pointer(ry_h, ry)
   call c_f_pointer(ro_h, ro)
   call c_f_pointer(RotInflow_h, RotInflow)
   call Calc_WriteAllBldNdOutput(rp, p, ru, rm, m, rx, ry, ro, RotInflow, indx, iRot, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_Calc_WriteAllBldNdOutput
subroutine ofk_adg_cb_CopyRotConstraintState(zsrc_h, zdst_h, errStat, errMsg) bind(C, name='ofk_adg_cb_CopyRotConstraintState')
   type(c_ptr), value :: zsrc_h, zdst_h
   type(RotConstraintStateType), pointer :: zsrc
   type(RotConstraintStateType), pointer :: zdst
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(zsrc_h, zsrc)
   call c_f_pointer(zdst_h, zdst)
   call AD_CopyRotConstraintStateType(zsrc, zdst, MESH_NEWCOPY, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_CopyRotConstraintState
subroutine ofk_adg_cb_BEMT_CalcConstrStateResidual(t, bu_h, bp_h, bx_h, bxd_h, bz_h, bo_h, bm_h, bzres_h, p_h, errStat, errMsg) bind(C, name='ofk_adg_cb_BEMT_CalcConstrStateResidual')
   type(c_ptr), value :: bu_h, bp_h, bx_h, bxd_h, bz_h, bo_h, bm_h, bzres_h, p_h
   real(c_double), value :: t
   type(BEMT_InputType), pointer :: bu
   type(BEMT_ParameterType), pointer :: bp
   type(BEMT_ContinuousStateType), pointer :: bx
   type(BEMT_DiscreteStateType), pointer :: bxd
   type(BEMT_ConstraintStateType), pointer :: bz
   type(BEMT_OtherStateType), pointer :: bo
   type(BEMT_MiscVarType), pointer :: bm
   type(BEMT_ConstraintStateType), pointer :: bzres
   type(AD_ParameterType), pointer :: p
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(bu_h, bu)
   call c_f_pointer(bp_h, bp)
   call c_f_pointer(bx_h, bx)
   call c_f_pointer(bxd_h, bxd)
   call c_f_pointer(bz_h, bz)
   call c_f_pointer(bo_h, bo)
   call c_f_pointer(bm_h, bm)
   call c_f_pointer(bzres_h, bzres)
   call c_f_pointer(p_h, p)
   call BEMT_CalcConstrStateResidual(t, bu, bp, bx, bxd, bz, bo, bm, bzres, p%AFI, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_BEMT_CalcConstrStateResidual
subroutine ofk_adg_cb_BEMT_CalcContStateDeriv(t, bu_h, bp_h, bx_h, bxd_h, bz_h, bo_h, bm_h, bdxdt_h, p_h, errStat, errMsg) bind(C, name='ofk_adg_cb_BEMT_CalcContStateDeriv')
   type(c_ptr), value :: bu_h, bp_h, bx_h, bxd_h, bz_h, bo_h, bm_h, bdxdt_h, p_h
   real(c_double), value :: t
   type(BEMT_InputType), pointer :: bu
   type(BEMT_ParameterType), pointer :: bp
   type(BEMT_ContinuousStateType), pointer :: bx
   type(BEMT_DiscreteStateType), pointer :: bxd
   type(BEMT_ConstraintStateType), pointer :: bz
   type(BEMT_OtherStateType), pointer :: bo
   type(BEMT_MiscVarType), pointer :: bm
   type(BEMT_ContinuousStateType), pointer :: bdxdt
   type(AD_ParameterType), pointer :: p
   integer(c_int), intent(out) :: errStat
   character(kind=c_char), intent(inout) :: errMsg(ErrMsgLen)
   character(ErrMsgLen) :: msg
   call c_f_pointer(bu_h, bu)
   call c_f_pointer(bp_h, bp)
   call c_f_pointer(bx_h, bx)
   call c_f_pointer(bxd_h, bxd)
   call c_f_pointer(bz_h, bz)
   call c_f_pointer(bo_h, bo)
   call c_f_pointer(bm_h, bm)
   call c_f_pointer(bdxdt_h, bdxdt)
   call c_f_pointer(p_h, p)
   call BEMT_CalcContStateDeriv(t, bu, bp, bx, bxd, bz, bo, bm, bdxdt, p%AFI, errStat, msg)
   if (errStat /= ErrID_None) call ofk_adg_putmsg(msg, errMsg)
end subroutine ofk_adg_cb_BEMT_CalcContStateDeriv

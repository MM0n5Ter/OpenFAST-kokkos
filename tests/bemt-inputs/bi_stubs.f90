! Unit bemt-inputs, L0: stand-ins for the callees of SetSectAvgInflow that are other units or modules
! (IfW_FlowField_GetVelAcc, WaveField_GetWaveVelAcc_AD, TwrInflArray), with the pin's interfaces. All three
! are POINTWISE (each output column depends on its own input column only), which is the property the
! batched shim relies on (F-A5). They count calls and points, and fail on request (xFail, twr_fail).
module bi_stubs
   use NWTC_Library
   use ad_bi_types
   implicit none
   integer :: n_ifw_calls = 0, n_ifw_pts = 0, n_twr_calls = 0, n_twr_pts = 0
   logical :: twr_fail = .false.
contains
subroutine IfW_FlowField_GetVelAcc(FF, IStart, Time, PositionXYZ, VelocityUVW, AccelUVW, ErrStat, ErrMsg, BoxExceedAllow, PosOffset)
   type(FlowFieldType), intent(in)           :: FF
   integer(IntKi), intent(in)                :: IStart
   real(DbKi), intent(in)                    :: Time
   real(ReKi), intent(in)                    :: PositionXYZ(:, :)
   real(ReKi), intent(inout)                 :: VelocityUVW(:, :)
   real(ReKi), allocatable, intent(inout)    :: AccelUVW(:, :)
   integer(IntKi), intent(out)               :: ErrStat
   character(*), intent(out)                 :: ErrMsg
   logical, optional, intent(in)             :: BoxExceedAllow
   real(ReKi), optional, intent(in)          :: PosOffset(3)
   integer :: i
   real(ReKi) :: z
   ErrStat = ErrID_None; ErrMsg = ''
   n_ifw_calls = n_ifw_calls + 1; n_ifw_pts = n_ifw_pts + size(PositionXYZ, 2)
   if (allocated(AccelUVW)) then
      ErrStat = ErrID_Fatal; ErrMsg = 'stub IfW: AccelUVW allocated'; return
   end if
   do i = 1, size(PositionXYZ, 2)
      if (PositionXYZ(1, i) > FF%xFail) then
         ErrStat = ErrID_Fatal; ErrMsg = 'stub IfW: point outside the grid'; return
      end if
      if (PositionXYZ(1, i) > FF%xWarn .and. ErrStat == ErrID_None) then
         ErrStat = ErrID_Warn; ErrMsg = 'stub IfW: point beyond the warning plane'
      end if
      if (FF%FieldType == Ext_FieldType_stub) then   ! External field: values by index IStart + i - 1, not position
         VelocityUVW(:, i) = [FF%U0 + 0.01_ReKi * real(IStart + i - 1, ReKi), 0.0_ReKi, 0.0_ReKi]
         cycle
      end if
      z = PositionXYZ(3, i)
      if (present(PosOffset)) z = z + PosOffset(3)
      VelocityUVW(1, i) = FF%U0 * (1.0_ReKi + 0.1_ReKi * sin(0.05_ReKi * z + 0.3_ReKi * real(Time, ReKi))) &
                          + 0.01_ReKi * PositionXYZ(2, i)
      VelocityUVW(2, i) = 0.2_ReKi * cos(0.07_ReKi * PositionXYZ(2, i)) + 0.001_ReKi * real(IStart, ReKi)
      VelocityUVW(3, i) = 0.05_ReKi * PositionXYZ(1, i) / (1.0_ReKi + abs(z))
   end do
end subroutine
SUBROUTINE WaveField_GetWaveVelAcc_AD( WaveField, WaveField_m, StartNode, Time, pos, FV, FA, ErrStat, ErrMsg, BoxExceedAllow )
   type(SeaSt_WaveFieldType),          intent(in   ) :: WaveField
   type(GridInterp_MiscVarType),       intent(inout) :: WaveField_m
   integer(IntKi),                     intent(in   ) :: StartNode
   real(DbKi),                         intent(in   ) :: Time
   real(ReKi),                         intent(in   ) :: pos(:,:)
   real(ReKi),                         intent(  out) :: FV(:,:)
   real(ReKi),       allocatable,      intent(inout) :: FA(:,:)
   integer(IntKi),                     intent(  out) :: ErrStat
   character(*),                       intent(  out) :: ErrMsg
   logical,          optional,         intent(in   ) :: BoxExceedAllow
   integer :: i
   ErrStat = ErrID_None; ErrMsg = ''
   n_ifw_calls = n_ifw_calls + 1; n_ifw_pts = n_ifw_pts + size(pos, 2)
   do i = 1, size(pos, 2)
      if (pos(1, i) > WaveField%xFail) then
         ErrStat = ErrID_Fatal; ErrMsg = 'stub WaveField: point outside'; return
      end if
      FV(1, i) = WaveField%U0 * exp(0.02_ReKi * min(pos(3, i), 0.0_ReKi)) + 0.1_ReKi * sin(real(Time, ReKi))
      FV(2, i) = 0.03_ReKi * pos(2, i)
      FV(3, i) = -0.01_ReKi * pos(1, i)
      WaveField_m%last = pos(:, i)
   end do
END SUBROUTINE
SUBROUTINE TwrInflArray( p, u, RotInflow, m, Positions, Inflow, ErrStat, ErrMsg )
   TYPE(RotParameterType),       INTENT(IN   )  :: p
   TYPE(RotInputType),           INTENT(IN   )  :: u
   type(RotInflowType),          intent(in   )  :: RotInflow
   TYPE(RotMiscVarType),         INTENT(IN   )  :: m
   REAL(ReKi), dimension(:,:),   INTENT(IN   )  :: Positions
   REAL(ReKi), dimension(:,:),   INTENT(INOUT)  :: Inflow
   INTEGER(IntKi),               INTENT(  OUT)  :: ErrStat
   CHARACTER(*),                 INTENT(  OUT)  :: ErrMsg
   integer :: i
   ErrStat = ErrID_None; ErrMsg = ''
   n_twr_calls = n_twr_calls + 1; n_twr_pts = n_twr_pts + size(Positions, 2)
   if (twr_fail) then
      ErrStat = ErrID_Fatal; ErrMsg = 'TwrInflArray:CheckTwrInfl:stub tower failure'; return
   end if
   do i = 1, size(Positions, 2)
      Inflow(1, i) = Inflow(1, i) * (1.0_ReKi - 0.3_ReKi / (1.0_ReKi + Positions(2, i)**2))
      Inflow(2, i) = Inflow(2, i) + 0.05_ReKi * Positions(1, i) / (1.0_ReKi + Positions(2, i)**2)
   end do
END SUBROUTINE
end module bi_stubs

!> L0 stand-in for FVW_Subs::WakeInducedVelocities (units induced-velocities / treecode, not this unit).
!! Writes m%W(iW)%Vind_NW rows 1:nNW+1 and Vind_FW rows 1:nFW+1 as a fixed function of x (so RK4 stages differ),
!! leaves the other rows as they are, and fails on request (stub_fail) to test the callers' error path.
module l0_wc_stub
   use NWTC_Library
   use FVW_Types
   implicit none
   private
   public :: WakeInducedVelocities, stub_fail, stub_calls
   logical :: stub_fail = .false.
   integer :: stub_calls = 0
contains
   subroutine WakeInducedVelocities(p, x, m, ErrStat, ErrMsg)
      type(FVW_ParameterType),       intent(in   ) :: p
      type(FVW_ContinuousStateType), intent(in   ) :: x
      type(FVW_MiscVarType),         intent(inout) :: m
      integer(IntKi),                intent(  out) :: ErrStat
      character(*),                  intent(  out) :: ErrMsg
      integer :: iW, nS
      stub_calls = stub_calls + 1
      ErrStat = ErrID_None
      ErrMsg  = ''
      if (stub_fail) then
         ErrStat = ErrID_Fatal
         ErrMsg  = 'l0 stub: WakeInducedVelocities failed'
         return
      endif
      do iW = 1, p%nWings
         nS = p%W(iW)%nSpan
         m%W(iW)%Vind_NW(:, 1:nS+1, 1:m%nNW+1) = 0.0625_ReKi * x%W(iW)%r_NW(:, 1:nS+1, 1:m%nNW+1) - 0.375_ReKi
         m%W(iW)%Vind_FW(:, 1:2, 1:m%nFW+1)    = 0.03125_ReKi * x%W(iW)%r_FW(:, 1:2, 1:m%nFW+1) + 0.25_ReKi
      enddo
   end subroutine WakeInducedVelocities
end module l0_wc_stub

#!/usr/bin/env python3
"""Apply the S1 second-item POISON instrumentation to a COPY of AeroDyn.f90 (never the repo).
OFK_ADW_POISON letters: A = AD_CalcOutput, after SetInputsForFVW: NaN on m%FVW_u(1)%V_wind and m%Inflow(1)%InflowWakeVel
on LL+NW+FW, panels and the grids not live at t or (iStep+1) DTaero; X = control: NaN on the live grids instead;
B = AD_UpdateStates after the :1977 loop: NaN on m%Inflow(i>=2)%InflowWakeVel on NW+FW and all grids;
Y = control: NaN on m%Inflow(i>=2) LL; Z = control: NaN on m%Inflow(i>=2) source panels."""
import sys
f = sys.argv[1]; s = open(f).read()
def rep(old, new):
    global s
    assert s.count(old) == 1, old
    s = s.replace(old, new)
rep("""      call AD_CalcWind(utimes(i), u(i), p%FLowField, p, m, OtherState, m%Inflow(i), ErrStat2, ErrMsg2)
      if (Failed()) return
   enddo

   if (ofkADW) then""", """      call AD_CalcWind(utimes(i), u(i), p%FLowField, p, m, OtherState, m%Inflow(i), ErrStat2, ErrMsg2)
      if (Failed()) return
   enddo
   call ofkp_poison(p, m, 'US', t, size(u))

   if (ofkADW) then""")
rep("""      call SetInputsForFVW(p, u, 1, m, errStat2, errMsg2)
      if(Failed()) return
         ! Calculate Outputs at time t""", """      call SetInputsForFVW(p, u, 1, m, errStat2, errMsg2)
      if(Failed()) return
      call ofkp_poison(p, m, 'CO', t, 1)
         ! Calculate Outputs at time t""")
rep("""logical function ofk_adw_enabled()""", """subroutine ofkp_poison(p, m, site, t, nU)
   use, intrinsic :: ieee_arithmetic, only: ieee_value, ieee_quiet_nan
   type(AD_ParameterType), intent(in   ) :: p
   type(AD_MiscVarType),   intent(inout) :: m
   character(*),           intent(in   ) :: site
   real(DbKi),             intent(in   ) :: t
   integer(IntKi),         intent(in   ) :: nU
   character(len=16) :: v
   integer           :: lv, st
   integer(IntKi)    :: iLL_end, iWake_end, iGrid, i, nT, nG
   integer(IntKi), allocatable :: gs(:)
   logical           :: live
   real(ReKi)        :: q
   call get_environment_variable('OFK_ADW_POISON', v, lv, st)
   if (st /= 0 .or. lv == 0) return
   if (p%Wake_Mod /= WakeMod_FVW) return
   q = ieee_value(q, ieee_quiet_nan)
   nG = p%FVW%nGridOut
   allocate(gs(nG+1))
   call ofk_ww_slices(p%FVW, m%FVW, iLL_end, iWake_end, gs)
   nT = size(m%FVW%r_wind,2)
   if (site == 'CO') then
      if (index(v(1:lv),'A') > 0) then
         call pz1(1, iWake_end); call pz1(gs(nG+1), nT)
      endif
      do iGrid = 1, nG
         live = ofk_ww_gridLive(p%FVW, m%FVW, iGrid, t) .or. &
                ofk_ww_gridLive(p%FVW, m%FVW, iGrid, real(m%FVW%iStep+1,DbKi)*p%FVW%DTaero)
         if (index(v(1:lv),'A') > 0 .and. .not. live) call pz1(gs(iGrid), gs(iGrid+1)-1)
         if (index(v(1:lv),'X') > 0 .and.       live) call pz1(gs(iGrid), gs(iGrid+1)-1)
      enddo
   else
      do i = 2, nU
         if (.not. allocated(m%Inflow(i)%InflowWakeVel)) cycle
         if (index(v(1:lv),'B') > 0) then
            m%Inflow(i)%InflowWakeVel(:, iLL_end+1:iWake_end) = q
            m%Inflow(i)%InflowWakeVel(:, gs(1):gs(nG+1)-1) = q
         endif
         if (index(v(1:lv),'Y') > 0) m%Inflow(i)%InflowWakeVel(:, 1:iLL_end) = q
         if (index(v(1:lv),'Z') > 0) m%Inflow(i)%InflowWakeVel(:, gs(nG+1):nT) = q
      enddo
   endif
contains
   subroutine pz1(a, b)
      integer(IntKi), intent(in) :: a, b
      if (b < a) return
      if (allocated(m%FVW_u(1)%V_wind)) m%FVW_u(1)%V_wind(:, a:b) = q
      if (allocated(m%Inflow(1)%InflowWakeVel)) m%Inflow(1)%InflowWakeVel(:, a:b) = q
   end subroutine pz1
end subroutine ofkp_poison
logical function ofk_adw_enabled()""")
open(f, 'w').write(s)
print("patched", f)

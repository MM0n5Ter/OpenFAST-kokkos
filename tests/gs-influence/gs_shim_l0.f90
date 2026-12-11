! Unit gs-influence, L0: the PORT side. GSInfl_ofk and ADGS_CalcOutput_ofk are the shim blocks designed for the
! AeroDyn.f90 overlay (tests/gs-influence/unit.md, "Shim design"), written against the reduced registry types
! (same names, kinds and ranks as the pin's) so that L0 runs them unchanged. In the overlay, each block is a new
! private routine of module AeroDyn, called from the top of the pin routine's body behind
!    #ifdef OPENFAST_KOKKOS / if (ofk_gs_enabled() /= 0) then ... return / end if / #endif
! and CheckGSInfl is the overlay's own (the pin's, unchanged); here it is the oracle's copy of it.
module gs_shim_l0
   use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
   use NWTC_Library
   use ad_gs_types
   use AeroDyn_GSInfl_ref, only: CheckGSInfl => CheckGSInfl_ref
   implicit none
   private
   public :: GSInfl_ofk, ADGS_CalcOutput_ofk
   public :: ofk_gs_enabled, ofk_gs_free, ofk_gs_set_variant, ofk_gs_stats
#include "gs-influence/ofk_gs_influence.inc"
#ifdef OPENFAST_DOUBLE_PRECISION
#define OFK_GS_INFL ofk_gs_infl_r8
#define OFK_GS_LOAD ofk_gs_load_r8
#else
#define OFK_GS_INFL ofk_gs_infl_r4
#define OFK_GS_LOAD ofk_gs_load_r4
#endif
contains
!----------------------------------------------------------------------------------------------------------------------------------
!> GSInfl (pin AeroDyn.f90:6605-6738) through ofk_gs_infl: one call for all blade nodes of the rotor.
SUBROUTINE GSInfl_ofk( p, p_GS, u, GSInflow, m, ErrStat, ErrMsg )
   TYPE(RotInputType),           INTENT(IN   )  :: u
   TYPE(RotParameterType),       INTENT(IN   )  :: p
   TYPE(GSParameterType),        INTENT(IN   )  :: p_GS
   TYPE(ElemInflowType),         INTENT(IN   )  :: GSInflow
   type(RotMiscVarType),         intent(inout)  :: m
   INTEGER(IntKi),               INTENT(  OUT)  :: ErrStat
   CHARACTER(*),                 INTENT(  OUT)  :: ErrMsg
   integer(IntKi)                               :: j, k, i, iMem, nPts, nMem, nSlot, rc
   integer(c_int)                               :: iStrike
   real(ReKi)                                   :: consts(3)
   integer(intKi)                               :: ErrStat2
   character(ErrMsgLen)                         :: ErrMsg2
   character(*), parameter                      :: RoutineName = 'GSInfl'

   ErrStat = ErrID_None
   ErrMsg  = ""
   if (.not. p%hasGSMod) return
   if (p%GSPotent == GSPotent_none .and. p%GSShadow == GSShadow_none) return
   call CheckGSInfl( p_GS, u, ErrStat2, ErrMsg2 )
      call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName )
      if (ErrStat >= AbortErrLev) return
   nPts = 0
   do k = 1, p%NumBlades
      nPts = nPts + u%BladeMotion(k)%NNodes
   end do
   if (nPts < 1) return
   nMem  = p_GS%NMembers
   nSlot = 0
   do iMem = 1, nMem
      nSlot = nSlot + p_GS%Members(iMem)%NElements + 1
   end do
   consts(1) = 0.1      ! the Bak offset literal of CalculateGSInfluence (:6780), default kind as there
   consts(2) = TwoPi
   consts(3) = PiBy2
   block
      integer(c_int) :: off(nMem+1), idx(max(nSlot,1))
      real(ReKi)     :: rr(max(nSlot,1)), cd(max(nSlot,1)), ti(max(nSlot,1))
      real(ReKi)     :: pts(3, nPts), infl(3, nPts), clr(nPts)
      call pack_members(p_GS, nMem, off, idx, rr, cd, ti)
      i = 0
      do k = 1, p%NumBlades
         do j = 1, u%BladeMotion(k)%NNodes
            i = i + 1
            pts(:,i)  = u%BladeMotion(k)%Position(:,j) + u%BladeMotion(k)%TranslationDisp(:,j)   ! as :6667
            infl(:,i) = m%DisturbedInflow(:,j,k)
         end do
      end do
      rc = OFK_GS_INFL(p_GS, u%GSMotion%NNodes, nMem, off, idx, rr, cd, ti, u%GSMotion%Position, &
                       u%GSMotion%TranslationDisp, GSInflow%InflowVel, u%GSMotion%TranslationVel, &
                       p%GSPotent, p%GSShadow, consts, nPts, pts, infl, clr, iStrike)
      if (rc /= 0) then
         call SetErrStat(ErrID_Fatal, "ofk_gs_infl failed (code "//trim(num2lstr(rc))//").", ErrStat, ErrMsg, RoutineName )
         return
      end if
      ! write back in the pin's (k, j) order, up to the first GS strike: there GSClrnc holds the minimum over the
      ! members before the striking one and DisturbedInflow is not written (:6676-6683)
      i = 0
      do k = 1, p%NumBlades
         do j = 1, u%BladeMotion(k)%NNodes
            i = i + 1
            m%GSClrnc(j,k) = clr(i)
            if (i == iStrike) then   ! getLocalGSProps (:6877-6882), then GSInfl's fatal error (:6682)
               call WrScr( NewLine//NewLine//"** WARNING: Generalized support structure strike. **  This warning will not be repeated though the condition may persist."//NewLine//NewLine )
               call SetErrStat(ErrID_Fatal, "Generalized support structure strike.", ErrStat, ErrMsg, RoutineName )
               return
            end if
            m%DisturbedInflow(:,j,k) = infl(:,i)
         end do
      end do
   end block
END SUBROUTINE GSInfl_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> ADGS_CalcOutput (pin AeroDyn.f90:5922-5978) through ofk_gs_load.
SUBROUTINE ADGS_CalcOutput_ofk(p, u, GSInflow, m, y, ErrStat, ErrMsg )
   TYPE(RotInputType),           INTENT(IN   )  :: u
   TYPE(ElemInflowType),         INTENT(IN   )  :: GSInflow
   TYPE(GSParameterType),        INTENT(IN   )  :: p
   TYPE(RotMiscVarType),         INTENT(INOUT)  :: m
   TYPE(RotOutputType),          INTENT(INOUT)  :: y
   INTEGER(IntKi),               INTENT(  OUT)  :: ErrStat
   CHARACTER(*),                 INTENT(  OUT)  :: ErrMsg
   integer(IntKi)                               :: iMem, nMem, nSlot, rc
   character(*), parameter                      :: RoutineName = 'ADGS_CalcOutput'

   ErrStat = ErrID_None
   ErrMsg  = ""
   IF (p%GSAero==GSAero_none) RETURN
   y%GSLoad%Force  = 0.0_ReKi
   y%GSLoad%moment = 0.0_ReKi
   nMem = p%NMembers
   if (nMem < 1) return
   nSlot = 0
   do iMem = 1, nMem
      nSlot = nSlot + p%Members(iMem)%NElements + 1
   end do
   block
      integer(c_int) :: off(nMem+1), idx(max(nSlot,1))
      real(ReKi)     :: rr(max(nSlot,1)), cd(max(nSlot,1)), ti(max(nSlot,1))
      call pack_members(p, nMem, off, idx, rr, cd, ti)
      rc = OFK_GS_LOAD(p, u%GSMotion%NNodes, nMem, off, idx, rr, cd, ti, u%GSMotion%Position, &
                       u%GSMotion%TranslationDisp, GSInflow%InflowVel, u%GSMotion%TranslationVel, &
                       p%Density, y%GSLoad%NNodes, y%GSLoad%Force)
      if (rc /= 0) then
         call SetErrStat(ErrID_Fatal, "ofk_gs_load failed (code "//trim(num2lstr(rc))//").", ErrStat, ErrMsg, RoutineName )
         return
      end if
   end block
END SUBROUTINE ADGS_CalcOutput_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> The member tables, flattened in member order (gs_influence.hpp).
subroutine pack_members(p_GS, nMem, off, idx, rr, cd, ti)
   TYPE(GSParameterType), intent(in)  :: p_GS
   integer(IntKi),        intent(in)  :: nMem
   integer(c_int),        intent(out) :: off(nMem+1), idx(*)
   real(ReKi),            intent(out) :: rr(*), cd(*), ti(*)
   integer(IntKi)                     :: iMem, n, s
   off(1) = 0
   do iMem = 1, nMem
      associate( mem => p_GS%Members(iMem) )
      n = mem%NElements + 1
      s = off(iMem)
      off(iMem+1) = s + n
      if (n > 0) then
         idx(s+1:s+n) = mem%NodeIndx(1:n)
         rr(s+1:s+n)  = mem%R(1:n)
         cd(s+1:s+n)  = mem%Cd(1:n)
         ti(s+1:s+n)  = mem%TI(1:n)
      end if
      end associate
   end do
end subroutine pack_members
end module gs_shim_l0

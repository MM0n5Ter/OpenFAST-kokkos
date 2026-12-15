! Unit tower-influence, L0: the PORT side. TwrInfl_ofk and TwrInflArray_ofk are the shim blocks designed
! for the AeroDyn.f90 overlay (tests/tower-influence/unit.md, "Shim design"), written against the reduced
! registry types (same names, kinds and ranks as the pin's) so that L0 runs them unchanged. In the overlay,
! each block sits at the top of the pin routine's body, behind
!    #ifdef OPENFAST_KOKKOS / if (ofk_twr_enabled() /= 0) then ... return / end if / #endif
! and CheckTwrInfl is the overlay's own (the pin's, unchanged); here it is the oracle's copy of it.
module twr_shim_l0
   use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
   use NWTC_Library
   use ad_twr_types
   use AeroDyn_TwrInfl_ref, only: CheckTwrInfl => CheckTwrInfl_ref
   implicit none
   private
   public :: TwrInfl_ofk, TwrInflArray_ofk, SetDisturbedInflow_skew_ofk
   public :: ofk_twr_enabled, ofk_twr_free, ofk_twr_set_variant, ofk_twr_stats
#include "tower-influence/ofk_tower_influence.inc"
#ifdef OPENFAST_DOUBLE_PRECISION
#define OFK_TWR_INFL ofk_twr_infl_r8
#define OFK_TWR_SKEW ofk_twr_skew_r8
#else
#define OFK_TWR_INFL ofk_twr_infl_r4
#define OFK_TWR_SKEW ofk_twr_skew_r4
#endif
contains
!----------------------------------------------------------------------------------------------------------------------------------
!> TwrInfl (pin AeroDyn.f90:6015-6081) through ofk_twr_infl: one call for all blade nodes.
SUBROUTINE TwrInfl_ofk( p, u, RotInflow, m, ErrStat, ErrMsg )
   TYPE(RotInputType),           INTENT(IN   )  :: u
   TYPE(RotParameterType),       INTENT(IN   )  :: p
   TYPE(RotInflowType),          INTENT(IN   )  :: RotInflow
   type(RotMiscVarType),         intent(inout)  :: m
   INTEGER(IntKi),               INTENT(  OUT)  :: ErrStat
   CHARACTER(*),                 INTENT(  OUT)  :: ErrMsg
   integer(IntKi)                               :: j, k, i, nPts, nElem, jElem, rc
   real(ReKi)                                   :: consts(3)
   integer(intKi)                               :: ErrStat2
   character(ErrMsgLen)                         :: ErrMsg2
   character(*), parameter                      :: RoutineName = 'TwrInfl'

   ErrStat = ErrID_None
   ErrMsg  = ""
   call CheckTwrInfl( u, ErrStat2, ErrMsg2 )
      call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName )
      if (ErrStat >= AbortErrLev) return
   nPts = 0
   do k = 1, p%NumBlades
      nPts = nPts + u%BladeMotion(k)%NNodes
   end do
   if (nPts < 1) return
   if (u%TowerMotion%NNodes < 1) then   ! the pin reads Position(:,1) of an empty mesh here (TwrInfl_NearestPoint)
      call SetErrStat(ErrID_Fatal, "Tower influence needs a tower mesh with nodes.", ErrStat, ErrMsg, RoutineName )
      return
   end if
   nElem = u%TowerMotion%ElemTable(ELEMENT_LINE2)%nelem
   consts(1) = 0.1      ! the Bak offset literal of CalculateTowerInfluence (:6177), default kind as there
   consts(2) = TwoPi
   consts(3) = PiBy2
   block
      integer(c_int) :: en(2, max(nElem,1))
      real(ReKi)     :: pts(3, nPts), infl(3, nPts), clr(nPts)
      do jElem = 1, nElem
         en(:,jElem) = u%TowerMotion%ElemTable(ELEMENT_LINE2)%Elements(jElem)%ElemNodes(1:2)
      end do
      i = 0
      do k = 1, p%NumBlades
         do j = 1, u%BladeMotion(k)%NNodes
            i = i + 1
            pts(:,i)  = u%BladeMotion(k)%Position(:,j) + u%BladeMotion(k)%TranslationDisp(:,j)   ! as :6063
            infl(:,i) = RotInflow%Blade(k)%InflowVel(:,j)
         end do
      end do
      rc = OFK_TWR_INFL(p, u%TowerMotion%NNodes, nElem, en, u%TowerMotion%Position, u%TowerMotion%TranslationDisp, &
                        u%TowerMotion%Orientation(3,:,:), RotInflow%Tower%InflowVel, u%TowerMotion%TranslationVel, &
                        p%TwrDiam, p%TwrCd, p%TwrTI, p%TwrPotent, p%TwrShadow, consts, nPts, pts, infl, clr)
      if (rc /= 0) then
         call SetErrStat(ErrID_Fatal, "ofk_twr_infl failed (code "//trim(num2lstr(rc))//").", ErrStat, ErrMsg, RoutineName )
         return
      end if
      ! write back in the pin's (k, j) order: TwrClrnc up to and including the first tower strike,
      ! DisturbedInflow up to the node before it (:6065-6075)
      i = 0
      do k = 1, p%NumBlades
         do j = 1, u%BladeMotion(k)%NNodes
            i = i + 1
            m%TwrClrnc(j,k) = clr(i)
            if (clr(i) <= 0.0_ReKi) then   ! getLocalTowerProps (:6263-6269), then TwrInfl's fatal error (:6067)
               call WrScr( NewLine//NewLine//"** WARNING: Tower strike. **  This warning will not be repeated though the condition may persist."//NewLine//NewLine )
               call SetErrStat(ErrID_Fatal, "Tower strike.", ErrStat, ErrMsg, RoutineName )
               return
            end if
            m%DisturbedInflow(:,j,k) = infl(:,i)
         end do
      end do
   end block
END SUBROUTINE TwrInfl_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> TwrInflArray (pin AeroDyn.f90:6086-6140) through ofk_twr_infl: accumulates into Inflow, never a tower strike.
SUBROUTINE TwrInflArray_ofk( p, u, RotInflow, m, Positions, Inflow, ErrStat, ErrMsg )
   TYPE(RotInputType),           INTENT(IN   )  :: u
   TYPE(RotInflowType),          INTENT(IN   )  :: RotInflow
   TYPE(RotParameterType),       INTENT(IN   )  :: p
   type(RotMiscVarType),         intent(inout)  :: m
   real(ReKi), dimension(:,:),   INTENT(IN   )  :: Positions
   real(ReKi), dimension(:,:),   INTENT(INOUT)  :: Inflow
   INTEGER(IntKi),               INTENT(  OUT)  :: ErrStat
   CHARACTER(*),                 INTENT(  OUT)  :: ErrMsg
   integer(IntKi)                               :: nPts, nElem, jElem, rc
   real(ReKi)                                   :: consts(3)
   integer(intKi)                               :: ErrStat2
   character(ErrMsgLen)                         :: ErrMsg2
   character(*), parameter                      :: RoutineName = 'TwrInflArray'
   ErrStat = ErrID_None
   ErrMsg  = ""
   call CheckTwrInfl( u, ErrStat2, ErrMsg2 ); call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName ); if (ErrStat >= AbortErrLev) return
   nPts = size(Positions,2)
   if (nPts < 1) return
   if (u%TowerMotion%NNodes < 1) then
      call SetErrStat(ErrID_Fatal, "Tower influence needs a tower mesh with nodes.", ErrStat, ErrMsg, RoutineName )
      return
   end if
   nElem = u%TowerMotion%ElemTable(ELEMENT_LINE2)%nelem
   consts(1) = 0.1
   consts(2) = TwoPi
   consts(3) = PiBy2
   block
      integer(c_int) :: en(2, max(nElem,1))
      do jElem = 1, nElem
         en(:,jElem) = u%TowerMotion%ElemTable(ELEMENT_LINE2)%Elements(jElem)%ElemNodes(1:2)
      end do
      rc = OFK_TWR_INFL(p, u%TowerMotion%NNodes, nElem, en, u%TowerMotion%Position, u%TowerMotion%TranslationDisp, &
                        u%TowerMotion%Orientation(3,:,:), RotInflow%Tower%InflowVel, u%TowerMotion%TranslationVel, &
                        p%TwrDiam, p%TwrCd, p%TwrTI, p%TwrPotent, p%TwrShadow, consts, nPts, Positions(1:3,:), &
                        Inflow(1:3,1:nPts))
      if (rc /= 0) call SetErrStat(ErrID_Fatal, "ofk_twr_infl failed (code "//trim(num2lstr(rc))//").", ErrStat, ErrMsg, RoutineName )
   end block
END SUBROUTINE TwrInflArray_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> SetDisturbedInflow's Skew_Mod_Orthogonal projection (pin :3391-3397) through ofk_twr_skew.
subroutine SetDisturbedInflow_skew_ofk(p, u, m)
   type(RotParameterType),       intent(in   )  :: p
   type(RotInputType),           intent(in   )  :: u
   type(RotMiscVarType),         intent(inout)  :: m
   call OFK_TWR_SKEW(int(p%NumBlNds*p%NumBlades, c_int), m%DisturbedInflow(:,1:p%NumBlNds,1:p%NumBlades), &
                     u%HubMotion%Orientation(1,:,1))
end subroutine SetDisturbedInflow_skew_ofk
end module twr_shim_l0

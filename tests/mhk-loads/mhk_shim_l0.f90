! Unit mhk-loads, L0: the PORT side. RotCalcBuoyantLoads_ofk and RotCalcAddedMassInertiaLoads_ofk are the shim
! blocks designed for the AeroDyn.f90 overlay (tests/mhk-loads/unit.md, "Shim design"), written against the reduced
! registry types (same names, kinds and ranks as the pin's) so that L0 runs them unchanged. In the overlay each is a
! new private routine of module AeroDyn, called from the top of the pin routine's executable part behind
!    #ifdef OPENFAST_KOKKOS / if (ofk_mhk_enabled() /= 0) then ... return / end if / #endif
! ModMesh's Transfer_Point_to_Line2 and every SetErrStat stay here, in Fortran (decision #14).
module mhk_shim_l0
   use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
   use NWTC_Library
   use ad_mhk_types
   implicit none
   private
   public :: RotCalcBuoyantLoads_ofk, RotCalcAddedMassInertiaLoads_ofk
   public :: ofk_mhk_enabled, ofk_mhk_set_variant, ofk_mhk_stats, matmul_t_fma
#include "mhk-loads/ofk_mhk_loads.inc"
#ifdef OPENFAST_DOUBLE_PRECISION
#define OFK_MHK_CHECK ofk_mhk_check_r8
#define OFK_MHK_BLADE ofk_mhk_buoy_blade_r8
#define OFK_MHK_TOWER ofk_mhk_buoy_tower_r8
#define OFK_MHK_HUB ofk_mhk_buoy_hub_r8
#define OFK_MHK_NACELLE ofk_mhk_buoy_nacelle_r8
#define OFK_MHK_STORE ofk_mhk_store_r8
#define OFK_MHK_AM_BLADE ofk_mhk_am_blade_r8
#define OFK_MHK_AM_TOWER ofk_mhk_am_tower_r8
#else
#define OFK_MHK_CHECK ofk_mhk_check_r4
#define OFK_MHK_BLADE ofk_mhk_buoy_blade_r4
#define OFK_MHK_TOWER ofk_mhk_buoy_tower_r4
#define OFK_MHK_HUB ofk_mhk_buoy_hub_r4
#define OFK_MHK_NACELLE ofk_mhk_buoy_nacelle_r4
#define OFK_MHK_STORE ofk_mhk_store_r4
#define OFK_MHK_AM_BLADE ofk_mhk_am_blade_r4
#define OFK_MHK_AM_TOWER ofk_mhk_am_tower_r4
#endif
contains
!----------------------------------------------------------------------------------------------------------------------------------
!> RotCalcBuoyantLoads (pin AeroDyn.f90:2672-3083): node loops in ofk_mhk_*, ModMesh mapping and errors here.
subroutine RotCalcBuoyantLoads_ofk( u, p, m, y, ErrStat, ErrMsg )
   TYPE(RotInputType),                             INTENT(IN   )  :: u
   TYPE(RotParameterType),                         INTENT(IN   )  :: p
   TYPE(RotMiscVarType),                           INTENT(INOUT)  :: m
   TYPE(RotOutputType),                            INTENT(INOUT)  :: y
   INTEGER(IntKi),                                 INTENT(  OUT)  :: ErrStat
   CHARACTER(*),                                   INTENT(  OUT)  :: ErrMsg
   INTEGER(IntKi)                                   :: k
   INTEGER(c_int)                                   :: rc
   REAL(ReKi)                                       :: c(5), top(9), fm(6)
   REAL(ReKi), DIMENSION(9,p%NumBlades)             :: root   ! BlforceBroot, BlmomentBroot, Blposroot per blade
   CHARACTER(*), PARAMETER                          :: RoutineName = 'RotCalcBuoyantLoads'

   ErrStat = ErrID_None
   ErrMsg  = ""
   c    = [p%MSL2SWL, p%WtrDpth, p%AirDens, p%Gravity, pi]
   root = 0.0_ReKi
   top  = 0.0_ReKi                                             ! TwrforceBtop, TwrmomentBtop, Twrpostop (:2756-2758)

      ! Blades (:2761-2866). Blade k-1's Transfer overwrites ErrStat; the pin's node loop then returns at node 1
      ! of blade k, after node 1's own check (:2765-2767: the return is outside the IF).
   do k = 1,p%NumBlades
      if ( p%NumBlNds > 0 .and. ErrStat >= AbortErrLev ) then
         if ( OFK_MHK_CHECK(1_c_int, 1_c_int, int(p%MHK, c_int), u%BladeMotion(k)%Position, &
                            u%BladeMotion(k)%TranslationDisp, c) /= 0 ) &
            call SetErrStat( ErrID_Fatal, 'Blades cannot go beneath the seabed or pierce the free surface', ErrStat, ErrMsg, 'RotCalcBuoyantLoads' )
         return
      end if
      rc = OFK_MHK_BLADE( int(p%NumBlNds, c_int), u%BladeMotion(k)%Position, u%BladeMotion(k)%TranslationDisp, &
                          u%BladeMotion(k)%Orientation, p%BlCenBn(:,k), p%BlCenBt(:,k), p%BlTaper(:,k), p%BlRad(:,k), &
                          p%BlDL(:,k), p%BlAxCent(:,k), c, m%BladeBuoyLoadPoint(k)%Force, &
                          m%BladeBuoyLoadPoint(k)%Moment, root(:,k) )
      if ( rc > 0 ) then
         call SetErrStat( ErrID_Fatal, 'Blades cannot go beneath the seabed or pierce the free surface', ErrStat, ErrMsg, 'RotCalcBuoyantLoads' )
         return
      else if ( rc /= 0 ) then
         call ofk_fail( 'ofk_mhk_buoy_blade', rc ); return
      end if
         ! Map point loads to line mesh (ModMesh, Fortran)
      call Transfer_Point_to_Line2( m%BladeBuoyLoadPoint(k), m%BladeBuoyLoad(k), m%B_P_2_B_L(k), ErrStat, ErrMsg, u%BladeMotion(k), u%BladeMotion(k) )
   end do

      ! Add buoyant loads to aerodynamic loads (:2869-2874): ACCUMULATE
   do k = 1,p%NumBlades
      rc = OFK_MHK_STORE( OFK_MHK_ADD, int(p%NumBlNds, c_int), m%BladeBuoyLoad(k)%Force, m%BladeBuoyLoad(k)%Moment, &
                          y%BladeLoad(k)%Force, y%BladeLoad(k)%Moment )
      if ( rc /= 0 ) then; call ofk_fail( 'ofk_mhk_store', rc ); return; end if
   end do

      ! Tower (:2877-2974)
   if ( p%NumTwrNds > 0 ) then
      rc = OFK_MHK_TOWER( int(p%NumTwrNds, c_int), int(p%MHK, c_int), u%TowerMotion%Position, &
                          u%TowerMotion%TranslationDisp, p%TwrTaper, p%TwrRad, p%TwrDL, p%TwrAxCent, c, &
                          m%TwrBuoyLoadPoint%Force, m%TwrBuoyLoadPoint%Moment, top )
      if ( rc > 0 ) then
         call SetErrStat( ErrID_Fatal, 'The tower cannot go beneath the seabed or pierce the free surface', ErrStat, ErrMsg, 'RotCalcBuoyantLoads' )
         return
      else if ( rc /= 0 ) then
         call ofk_fail( 'ofk_mhk_buoy_tower', rc ); return
      end if
      call Transfer_Point_to_Line2( m%TwrBuoyLoadPoint, m%TwrBuoyLoad, m%T_P_2_T_L, ErrStat, ErrMsg, u%TowerMotion, u%TowerMotion )
         ! Add buoyant loads to aerodynamic loads (:2964-2974): ACCUMULATE with tower aero, else OVERWRITE
      rc = OFK_MHK_STORE( merge(OFK_MHK_ADD, OFK_MHK_SET, p%TwrAero /= TwrAero_None), int(p%NumTwrNds, c_int), &
                          m%TwrBuoyLoad%Force, m%TwrBuoyLoad%Moment, y%TowerLoad%Force, y%TowerLoad%Moment )
      if ( rc /= 0 ) then; call ofk_fail( 'ofk_mhk_store', rc ); return; end if
   end if

      ! Hub (:2979-3027). VolHub == 0: +0 loads, no check; else the return is outside the check's IF (:2986).
   rc = OFK_MHK_HUB( int(p%NumBlades, c_int), p%VolHub, p%HubCenBx, u%HubMotion%Position, u%HubMotion%TranslationDisp, &
                     u%HubMotion%Orientation, root, c, fm )
   if ( rc < 0 ) then; call ofk_fail( 'ofk_mhk_buoy_hub', rc ); return; end if
   if ( .not. (p%VolHub == 0) ) then
      if ( rc > 0 ) call SetErrStat( ErrID_Fatal, 'The hub cannot go beneath the seabed or pierce the free surface', ErrStat, ErrMsg, 'RotCalcBuoyantLoads' )
      if ( ErrStat >= AbortErrLev ) return
   end if
   m%HubFB = fm(1:3)
   m%HubMB = fm(4:6)
   rc = OFK_MHK_STORE( OFK_MHK_SET, 1_c_int, fm(1:3), fm(4:6), y%HubLoad%Force, y%HubLoad%Moment )   ! OVERWRITE
   if ( rc /= 0 ) then; call ofk_fail( 'ofk_mhk_store', rc ); return; end if

      ! Nacelle (:3032-3080). Same pattern; the load is ADDED (the mesh may hold the nacelle drag, :3074).
   rc = OFK_MHK_NACELLE( p%VolNac, p%NacCenB, u%NacelleMotion%Position, u%NacelleMotion%TranslationDisp, &
                         u%NacelleMotion%Orientation, top, c, fm )
   if ( rc < 0 ) then; call ofk_fail( 'ofk_mhk_buoy_nacelle', rc ); return; end if
   if ( .not. (p%VolNac == 0) ) then
      if ( rc > 0 ) call SetErrStat( ErrID_Fatal, 'The nacelle cannot go beneath the seabed or pierce the free surface', ErrStat, ErrMsg, 'RotCalcBuoyantLoads' )
      if ( ErrStat >= AbortErrLev ) return
   end if
   m%NacFB = fm(1:3)
   m%NacMB = fm(4:6)
   rc = OFK_MHK_STORE( OFK_MHK_ADD, 1_c_int, fm(1:3), fm(4:6), y%NacelleLoad%Force, y%NacelleLoad%Moment )   ! ACCUMULATE
   if ( rc /= 0 ) then; call ofk_fail( 'ofk_mhk_store', rc ); return; end if
   m%NacFi = y%NacelleLoad%Force(:,1)
   m%NacMi = y%NacelleLoad%Moment(:,1)

contains
   subroutine ofk_fail(what, code)
      character(*), intent(in) :: what
      integer(c_int), intent(in) :: code
      call SetErrStat( ErrID_Fatal, what//' failed (code '//trim(Num2LStr(int(code, IntKi)))//').', ErrStat, ErrMsg, RoutineName )
   end subroutine ofk_fail
end subroutine RotCalcBuoyantLoads_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> RotCalcAddedMassInertiaLoads (pin AeroDyn.f90:3086-3198): per blade and the tower, m%* OVERWRITTEN and y ACCUMULATED.
subroutine RotCalcAddedMassInertiaLoads_ofk( u, p, m, y, RotInflow, ErrStat, ErrMsg )
   TYPE(RotInputType),                             INTENT(IN   )  :: u
   TYPE(RotParameterType),                         INTENT(IN   )  :: p
   TYPE(RotMiscVarType),                           INTENT(INOUT)  :: m
   TYPE(RotOutputType),                            INTENT(INOUT)  :: y
   TYPE(RotInflowType),                            INTENT(IN   )  :: RotInflow
   INTEGER(IntKi),                                 INTENT(  OUT)  :: ErrStat
   CHARACTER(*),                                   INTENT(  OUT)  :: ErrMsg
   INTEGER(IntKi)                                   :: k
   INTEGER(c_int)                                   :: rc
   INTEGER(c_int)                                   :: tfma
   CHARACTER(*), PARAMETER                          :: RoutineName = 'RotCalcAddedMassInertiaLoads'

   ErrStat = ErrID_None
   ErrMsg  = ""
   tfma = matmul_t_fma()
   do k = 1,p%NumBlades   ! :3127-3164 (the m loop and the y loop, fused per blade: elementwise, no reorder)
      rc = OFK_MHK_AM_BLADE( OFK_MHK_ADD, tfma, int(p%NumBlNds, c_int), u%BladeMotion(k)%Orientation, &
                             RotInflow%Blade(k)%InflowAcc, u%BladeMotion(k)%TranslationAcc, u%BladeMotion(k)%RotationAcc, &
                             p%BlIN(:,k), p%BlIT(:,k), p%BlAN(:,k), p%BlAT(:,k), p%BlAM(:,k), &
                             m%BlFI(:,:,k), m%BlFA(:,:,k), m%BlMA(:,:,k), y%BladeLoad(k)%Force, y%BladeLoad(k)%Moment )
      if ( rc /= 0 ) then
         call SetErrStat( ErrID_Fatal, 'ofk_mhk_am_blade failed (code '//trim(Num2LStr(int(rc, IntKi)))//').', ErrStat, ErrMsg, RoutineName )
         return
      end if
   end do
   if ( p%NumTwrNds > 0 ) then   ! :3167-3196
      rc = OFK_MHK_AM_TOWER( OFK_MHK_ADD, tfma, int(p%NumTwrNds, c_int), u%TowerMotion%Orientation, RotInflow%Tower%InflowAcc, &
                             u%TowerMotion%TranslationAcc, p%TwrIT, p%TwrAT, m%TwrFI, m%TwrFA, y%TowerLoad%Force )
      if ( rc /= 0 ) then
         call SetErrStat( ErrID_Fatal, 'ofk_mhk_am_tower failed (code '//trim(Num2LStr(int(rc, IntKi)))//').', ErrStat, ErrMsg, RoutineName )
         return
      end if
   end if
end subroutine RotCalcAddedMassInertiaLoads_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> 1 if this process's MATMUL(TRANSPOSE(A), x) fuses its multiply-adds, else 0. The pin's added-mass products
!> (:3138, :3152-3153, :3178, :3188) have this form; gfortran does not inline it and calls libgfortran's
!> _gfortran_matmul_r8, whose kernel is built with -ffast-math and selected by CPU (fused on x86-64 CPUs with FMA).
!> Same form and kinds as the pin's (allocatable R8Ki matrix, ReKi vector); evaluated per call (one 3x3 product).
!> A(1,1) = -1, x(1) = 1; A(2,1) = 1 + 2^-40, x(2) = 1 - 2^-20 (exact in ReKi = 4 bytes too): the product
!> 1 - 2^-20 + 2^-40 - 2^-60 is inexact, so the fused sum keeps the 2^-60 term and the plain sum does not.
integer(c_int) function matmul_t_fma()
   REAL(R8Ki), ALLOCATABLE :: A(:,:,:)
   REAL(ReKi)              :: x(3)
   REAL(R8Ki)              :: r(3)
   allocate(A(3,3,1))
   A = 0.0_R8Ki
   A(1,1,1) = -1.0_R8Ki
   A(2,1,1) = 1.0_R8Ki + 2.0_R8Ki**(-40)
   x = [1.0_ReKi, 1.0_ReKi - 2.0_ReKi**(-20), 0.0_ReKi]
   r = matmul( transpose(A(:,:,1)), x )
   matmul_t_fma = merge(1_c_int, 0_c_int, r(1) /= -2.0_R8Ki**(-20) + 2.0_R8Ki**(-40))
end function matmul_t_fma
end module mhk_shim_l0

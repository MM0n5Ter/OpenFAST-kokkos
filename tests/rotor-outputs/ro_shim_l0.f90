! Unit rotor-outputs, L0: the PORT side. The *_ofk routines are the shim blocks designed for the AeroDyn.f90 overlay
! (tests/rotor-outputs/unit.md, "Shim design"), written against the reduced registry types (same names, kinds and
! ranks as the pin's) so that L0 runs them unchanged. In the overlay each is a new private routine of module AeroDyn,
! called from the top of the pin routine's executable part behind
!    #ifdef OPENFAST_KOKKOS / if (ofk_ro_enabled() /= 0) then ... return / end if / #endif
! Every call into another module (FVW_AeroOuts, AFI_ComputeAirfoilCoefs, UA_CalcOutput, UA_WriteOutputToFile, WrScr)
! and every SetErrStat stay here, in Fortran (decision #14).
module ro_shim_l0
   use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
   use NWTC_Library
   use ro_types
   use ro_standins
   implicit none
   private
   public :: RotCavtCrit_ofk, SetOutputsFromBEMT_ofk, SetOutputsFromFVW_ofk, ADTwr_CalcOutput_ofk, RotCalcNacelleDrag_ofk
   public :: ofk_ro_enabled, ofk_ro_set_variant, ofk_ro_stats, ro_matmul_t_fma
#include "rotor-outputs/ofk_rotor_outputs.inc"
#ifdef OPENFAST_DOUBLE_PRECISION
#define OFK_RO_BEMT ofk_ro_bemt_r8
#define OFK_RO_FVW ofk_ro_fvw_r8
#define OFK_RO_TWR ofk_ro_twr_r8
#define OFK_RO_NACDRAG ofk_ro_nacdrag_r8
#define OFK_RO_CAVIT ofk_ro_cavit_r8
#else
#define OFK_RO_BEMT ofk_ro_bemt_r4
#define OFK_RO_FVW ofk_ro_fvw_r4
#define OFK_RO_TWR ofk_ro_twr_r4
#define OFK_RO_NACDRAG ofk_ro_nacdrag_r4
#define OFK_RO_CAVIT ofk_ro_cavit_r4
#endif
contains
!----------------------------------------------------------------------------------------------------------------------------------
!> RotCavtCrit (pin AeroDyn.f90:2617-2669): loops over rotors and blades, the Wake_Mod source of Vrel/Cpmin, WrScr and
!! the fatal error here; the node loop in ofk_ro_cavit. Wake_Mod must be none, BEMT or FVW (else the overlay keeps the
!! pin's body). Fatal is always >= AbortErrLev, so the zero-Vrel error always returns (:2651-2652).
subroutine RotCavtCrit_ofk(u, p, m, errStat, errMsg)
   TYPE(AD_InputType),           INTENT(IN   )   :: u
   TYPE(AD_ParameterType),       INTENT(IN   )   :: p
   TYPE(AD_MiscVarType),         INTENT(INOUT)   :: m
   INTEGER(IntKi),               INTENT(  OUT)   :: errStat
   CHARACTER(*),                 INTENT(  OUT)   :: errMsg
   integer :: i, j, n, nok
   integer(intKi) :: iR, iW
   integer(c_int) :: rc
   integer(c_int), allocatable :: iw0(:), iwn(:)
   real(ReKi) :: c(5)

   errStat = ErrID_None
   errMsg  = ''
   if ( p%Wake_Mod == WakeMod_none ) return
   do iR = 1,size(p%rotors)
      if ( p%rotors(iR)%CavitCheck ) then
         n = p%rotors(iR)%NumBlNds
         c = [p%rotors(iR)%Patm, p%rotors(iR)%Gravity, p%rotors(iR)%MSL2SWL, p%rotors(iR)%airDens, p%rotors(iR)%Pvap]
         if (allocated(iw0)) deallocate(iw0, iwn)
         allocate(iw0(max(n,1)), iwn(max(n,1)))
         do j = 1,p%rotors(iR)%numBlades
            if (n < 1) cycle
            iw0 = 0
            where (m%rotors(iR)%CavitWarnSet(1:n,j)) iw0(1:n) = 1
            iwn = iw0
            if ( p%Wake_Mod == WakeMod_BEMT ) then
               rc = OFK_RO_CAVIT(n, m%rotors(iR)%BEMT_y%Vrel(:,j), m%rotors(iR)%BEMT_y%Cpmin(:,j), &
                       u%rotors(iR)%BladeMotion(j)%Position, u%rotors(iR)%BladeMotion(j)%TranslationDisp, c, iwn, &
                       m%rotors(iR)%SigmaCavit(:,j), m%rotors(iR)%SigmaCavitCrit(:,j))
            else
               iW = p%FVW%Bld2Wings(iR,j)
               rc = OFK_RO_CAVIT(n, m%FVW%W(iW)%BN_Vrel, m%FVW%W(iW)%BN_Cpmin, &
                       u%rotors(iR)%BladeMotion(j)%Position, u%rotors(iR)%BladeMotion(j)%TranslationDisp, c, iwn, &
                       m%rotors(iR)%SigmaCavit(:,j), m%rotors(iR)%SigmaCavitCrit(:,j))
            end if
            if (rc < 0) then
               call SetErrStat( ErrID_Fatal, 'ofk_ro_cavit failed', ErrStat, ErrMsg, 'AD_CavtCrit' )
               return
            end if
            nok = n
            if (rc > 0) nok = rc - 1
            do i = 1, nok      ! the warnings of the nodes before a failure, in the pin's order (:2657-2660)
               if (iwn(i) /= 0 .and. iw0(i) == 0) then
                  call WrScr( NewLine//'Cavitation occurred at rotor '//trim(num2lstr(iR))//', blade '//trim(num2lstr(j))//', and node '//trim(num2lstr(i))//'.' )
                  m%rotors(iR)%CavitWarnSet(i,j) = .true.
               end if
            end do
            if (rc > 0) then
               call SetErrStat( ErrID_Fatal, 'Vrel cannot be zero to do a cavitation check', ErrStat, ErrMsg, 'AD_CavtCrit' )
               return
            end if
         end do
      end if
   end do
end subroutine RotCavtCrit_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> SetOutputsFromBEMT (pin :4285-4360): one ofk_ro_bemt call per blade. .false. on an internal error (the overlay
!! then runs the pin's body, which overwrites every output again).
logical function SetOutputsFromBEMT_ofk( p, u, m, y ) result(ok)
   type(RotParameterType),  intent(in   )  :: p
   type(RotInputType),      intent(in   )  :: u
   type(RotOutputType),     intent(inout)  :: y
   type(RotMiscVarType),    intent(inout)  :: m
   integer(intKi) :: k
   integer(c_int) :: rc, bem2D
   ok = .true.
   if (p%NumBlNds < 1) return
   bem2D = 0
   if (p%BEMT%BEM_Mod==BEMMod_2D) bem2D = 1
   do k=1,p%NumBlades
      rc = OFK_RO_BEMT(OFK_RO_SET, p%NumBlNds, bem2D, p%airDens, m%BEMT_y%AOA(:,k), m%BEMT_y%cl(:,k), m%BEMT_y%cd(:,k), &
              m%BEMT_y%cm(:,k), m%BEMT_y%Vrel(:,k), m%BEMT_y%cx(:,k), m%BEMT_y%cy(:,k), m%BEMT_y%cz(:,k), &
              m%BEMT_y%Cmx(:,k), m%BEMT_y%Cmy(:,k), m%BEMT_y%Cmz(:,k), p%BEMT%chord(:,k), &
              m%orientationAnnulus(:,:,:,k), u%BladeMotion(k)%Orientation, &
              m%M(:,k), m%X(:,k), m%Y(:,k), m%Z(:,k), m%Mx(:,k), m%My(:,k), m%Mz(:,k), &
              y%BladeLoad(k)%Force, y%BladeLoad(k)%Moment)
      if (rc /= 0) then
         ok = .false.
         return
      end if
   end do
end function SetOutputsFromBEMT_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> SetOutputsFromFVW (pin :4365-4509): the per-node library calls (FVW_AeroOuts, AFI, UA) and every BN_* they produce
!! stay here, node by node as in the pin; the load assembly (:4452-4479, :4496-4497) is one ofk_ro_fvw call per blade
!! after its node loop. Legal: the assembly reads only node-local values (BN_Cl/Cd/Cm = Cl_dyn/Cd_dyn/Cm_dyn, BN_phi,
!! BN_Vrel, chord_LL, orientationAnnulus, the MHK terms) and writes m%rotors(iR)%X..M, BN_Cx/Cy and
!! y%rotors(iR)%BladeLoad, which no later library call of the loop reads (Bld2Wings is injective).
subroutine SetOutputsFromFVW_ofk(t, u, p, OtherState, x, xd, m, y, ErrStat, ErrMsg)
   REAL(DbKi),                intent(in   ) :: t
   TYPE(AD_InputType),        intent(in   ) :: u
   type(AD_ParameterType),    intent(in   ) :: p
   type(AD_OtherStateType),   intent(in   ) :: OtherState
   type(AD_ContinuousStateType),intent(in ) :: x
   type(AD_DiscreteStateType),intent(in   ) :: xd
   type(AD_OutputType),       intent(inout) :: y
   type(AD_MiscVarType),target,intent(inout) :: m
   integer(IntKi),            intent(  out) :: ErrStat
   character(*),              intent(  out) :: ErrMsg

   integer(intKi)                         :: j, k, n
   real(ReKi)                             :: Vind(3), Vstr(3), Vwnd(3), theta
   real(ReKi)                             :: AxInd, TanInd, Vrel, phi, alpha, Re
   type(AFI_OutputType)                   :: AFI_interp
   real(ReKi)                             :: UrelWind_s(3)
   real(ReKi)                             :: Cl_Static, Cd_Static, Cm_Static, Cpmin
   real(ReKi)                             :: Cl_dyn, Cd_dyn, Cm_dyn
   integer(IntKi), parameter              :: InputIndex=1
   integer(intKi)                         :: iR, iW
   integer(intKi)                         :: ErrStat2
   character(ErrMsgLen)                   :: ErrMsg2
   integer(c_int)                         :: rc, mhk
   real(ReKi)                             :: z3(3,1)

   ErrStat = 0
   ErrMsg = ""
   z3 = 0.0_ReKi

   do iR=1,size(p%rotors)
      n = p%rotors(iR)%NumBlNds
      mhk = 0
      if ( p%rotors(iR)%MHK /= MHK_None ) mhk = 1
      do k=1,p%rotors(iR)%numBlades
         iW=p%FVW%Bld2Wings(iR,k)
         do j=1,n
            Vind = m%FVW_y%W(iW)%Vind(1:3,j)
            Vstr = u%rotors(iR)%BladeMotion(k)%TranslationVel(1:3,j)
            Vwnd = m%rotors(iR)%DisturbedInflow(1:3,j,k)
            theta = m%FVW%W(iW)%PitchAndTwist(j)
            call FVW_AeroOuts( m%rotors(iR)%orientationAnnulus(1:3,1:3,j,k), u%rotors(iR)%BladeMotion(k)%Orientation(1:3,1:3,j), &
                        theta, Vstr(1:3), Vind(1:3), VWnd(1:3), p%rotors(iR)%KinVisc, p%FVW%W(iW)%chord_LL(j), &
                        AxInd, TanInd, Vrel, phi, alpha, Re, UrelWind_s(1:3), ErrStat2, ErrMsg2 )
               call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, 'SetOutputsFromFVW')
            call AFI_ComputeAirfoilCoefs( alpha, Re, 0.0_ReKi,  p%AFI(p%FVW%W(iW)%AFindx(j,1)), AFI_interp, ErrStat, ErrMsg )
            Cl_Static = AFI_interp%Cl
            Cd_Static = AFI_interp%Cd
            Cm_Static = AFI_interp%Cm
            Cpmin = AFI_interp%Cpmin
            Cl_dyn    = AFI_interp%Cl
            Cd_dyn    = AFI_interp%Cd
            Cm_dyn    = AFI_interp%Cm
            if (p%UA_Flag) then
               associate(u_UA => m%FVW%W(iW)%u_UA(j,InputIndex))
                  u_UA%alpha    = alpha
                  u_UA%U        = Vrel
                  u_UA%Re       = Re
                  u_UA%v_ac(1)  = sin(u_UA%alpha)*u_UA%U
                  u_UA%v_ac(2)  = cos(u_UA%alpha)*u_UA%U
                  call UA_CalcOutput(j, 1, t, u_UA, m%FVW%W(iW)%p_UA, x%FVW%UA(iW), xd%FVW%UA(iW), OtherState%FVW%UA(iW), p%AFI(p%FVW%W(iW)%AFindx(j,1)), m%FVW%W(iW)%y_UA, m%FVW%W(iW)%m_UA, errStat2, errMsg2 )
                     call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, 'SetOutputsFromFVW')
                  Cl_dyn = m%FVW%W(iW)%y_UA%Cl
                  Cd_dyn = m%FVW%W(iW)%y_UA%Cd
                  Cm_dyn = m%FVW%W(iW)%y_UA%Cm
               end associate
            end if
            m%FVW%W(iW)%BN_AxInd(j)           = AxInd
            m%FVW%W(iW)%BN_TanInd(j)          = TanInd
            m%FVW%W(iW)%BN_Vrel(j)            = Vrel
            m%FVW%W(iW)%BN_alpha(j)           = alpha
            m%FVW%W(iW)%BN_phi(j)             = phi
            m%FVW%W(iW)%BN_Re(j)              = Re
            m%FVW%W(iW)%BN_UrelWind_s(1:3,j)  = UrelWind_s(1:3)
            m%FVW%W(iW)%BN_Cl_Static(j)       = Cl_Static
            m%FVW%W(iW)%BN_Cd_Static(j)       = Cd_Static
            m%FVW%W(iW)%BN_Cm_Static(j)       = Cm_Static
            m%FVW%W(iW)%BN_Cpmin(j)           = Cpmin
            m%FVW%W(iW)%BN_Cl(j)              = Cl_dyn
            m%FVW%W(iW)%BN_Cd(j)              = Cd_dyn
            m%FVW%W(iW)%BN_Cm(j)              = Cm_dyn
         end do !j=nodes
         if (n < 1) cycle
         if (mhk /= 0) then
            rc = OFK_RO_FVW(OFK_RO_SET, n, mhk, p%rotors(iR)%airDens, m%FVW%W(iW)%BN_Cl, m%FVW%W(iW)%BN_Cd, m%FVW%W(iW)%BN_Cm, &
                    m%FVW%W(iW)%BN_phi, m%FVW%W(iW)%BN_Vrel, p%FVW%W(iW)%chord_LL, m%rotors(iR)%orientationAnnulus(:,:,:,k), &
                    m%rotors(iR)%BladeBuoyLoad(k)%Force, m%rotors(iR)%BladeBuoyLoad(k)%Moment, m%rotors(iR)%BlFI(:,:,k), &
                    m%rotors(iR)%BlFA(:,:,k), m%rotors(iR)%BlMA(:,:,k), m%FVW%W(iW)%BN_Cx, m%FVW%W(iW)%BN_Cy, &
                    m%rotors(iR)%X(:,k), m%rotors(iR)%Y(:,k), m%rotors(iR)%Z(:,k), m%rotors(iR)%Mx(:,k), m%rotors(iR)%My(:,k), &
                    m%rotors(iR)%Mz(:,k), m%rotors(iR)%M(:,k), y%rotors(iR)%BladeLoad(k)%Force, y%rotors(iR)%BladeLoad(k)%Moment)
         else      ! no buoyancy/added-mass arrays (not allocated without MHK): placeholders, not read
            rc = OFK_RO_FVW(OFK_RO_SET, n, mhk, p%rotors(iR)%airDens, m%FVW%W(iW)%BN_Cl, m%FVW%W(iW)%BN_Cd, m%FVW%W(iW)%BN_Cm, &
                    m%FVW%W(iW)%BN_phi, m%FVW%W(iW)%BN_Vrel, p%FVW%W(iW)%chord_LL, m%rotors(iR)%orientationAnnulus(:,:,:,k), &
                    z3, z3, z3, z3, z3, m%FVW%W(iW)%BN_Cx, m%FVW%W(iW)%BN_Cy, &
                    m%rotors(iR)%X(:,k), m%rotors(iR)%Y(:,k), m%rotors(iR)%Z(:,k), m%rotors(iR)%Mx(:,k), m%rotors(iR)%My(:,k), &
                    m%rotors(iR)%Mz(:,k), m%rotors(iR)%M(:,k), y%rotors(iR)%BladeLoad(k)%Force, y%rotors(iR)%BladeLoad(k)%Moment)
         end if
         if (rc /= 0) then
            call SetErrStat(ErrID_Fatal, 'ofk_ro_fvw failed', ErrStat, ErrMsg, 'SetOutputsFromFVW')
            return
         end if
      end do !k=blades
   end do ! iR rotors

   if ( p%UA_Flag ) then
      do iW=1,p%FVW%nWings
         call UA_WriteOutputToFile(t, m%FVW%W(iW)%p_UA, m%FVW%W(iW)%y_UA)
      enddo
   end if
end subroutine SetOutputsFromFVW_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> ADTwr_CalcOutput (pin :5859-5919): the TwrAero_noVIV branch is one ofk_ro_twr call.
SUBROUTINE ADTwr_CalcOutput_ofk(p, u, RotInflow, m, y, ErrStat, ErrMsg )
   TYPE(RotInputType),           INTENT(IN   )  :: u
   TYPE(RotInflowType),          INTENT(IN   )  :: RotInflow
   TYPE(RotParameterType),       INTENT(IN   )  :: p
   TYPE(RotMiscVarType),         INTENT(INOUT)  :: m
   TYPE(RotOutputType),          INTENT(INOUT)  :: y
   INTEGER(IntKi),               INTENT(  OUT)  :: ErrStat
   CHARACTER(*),                 INTENT(  OUT)  :: ErrMsg
   character(*), parameter                      :: RoutineName = 'ADTwr_CalcOutput'
   integer(c_int) :: rc
   ErrStat = ErrID_None
   ErrMsg  = ""
   IF (p%TwrAero == TwrAero_noVIV .and. p%NumTwrNds > 0) THEN
      rc = OFK_RO_TWR(OFK_RO_SET, p%NumTwrNds, p%AirDens, RotInflow%Tower%InflowVel, u%TowerMotion%TranslationVel, &
              u%TowerMotion%Orientation, p%TwrCd, p%TwrDiam, m%W_Twr, m%X_Twr, m%Y_Twr, y%TowerLoad%Force, y%TowerLoad%Moment)
      if (rc /= 0) call SetErrStat(ErrID_Fatal, 'ofk_ro_twr failed', ErrStat, ErrMsg, RoutineName)
   END IF
END SUBROUTINE ADTwr_CalcOutput_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> RotCalcNacelleDrag (pin :8401-8476): one ofk_ro_nacdrag call (y%NacelleLoad: ADD). Pi/TwoPi of the kind MPi2Pi
!! uses (MPi2Pi_R8 or _R4 by ReKi); libFma from the process's libgfortran (ro_matmul_t_fma).
SUBROUTINE RotCalcNacelleDrag_ofk( u, p, m, y, RotInflow, ErrStat, ErrMsg )
   TYPE(RotInputType)               , INTENT(IN   ) :: u
   TYPE(RotParameterType)           , INTENT(IN   ) :: p
   TYPE(RotMiscVarType)             , INTENT(INOUT) :: m
   TYPE(RotOutputType)              , INTENT(INOUT) :: y
   TYPE(RotInflowType)              , INTENT(IN   ) :: RotInflow
   INTEGER(IntKi)                   , INTENT(  OUT) :: ErrStat
   CHARACTER(*)                     , INTENT(  OUT) :: ErrMsg
   real(ReKi) :: c(3)
   integer(c_int) :: rc
   ErrStat  = ErrID_None
   ErrMsg   = ""
#ifdef OPENFAST_DOUBLE_PRECISION
   c = [p%AirDens, Pi_R8, TwoPi_R8]
#else
   c = [p%AirDens, Pi_R4, TwoPi_R4]
#endif
   rc = OFK_RO_NACDRAG(OFK_RO_ADD, ro_matmul_t_fma(), RotInflow%InflowOnNacelle(:,1), u%NacelleMotion%TranslationVel(:,1), &
           u%NacelleMotion%Orientation(:,:,1), c, p%NacArea, p%NacCd, p%NacDragAC, y%NacelleLoad%Force(:,1), &
           y%NacelleLoad%Moment(:,1), m%NacDragF, m%NacDragM, m%NacFi, m%NacMi)
   if (rc /= 0) call SetErrStat(ErrID_Fatal, 'ofk_ro_nacdrag failed', ErrStat, ErrMsg, 'RotCalcNacelleDrag')
END SUBROUTINE RotCalcNacelleDrag_ofk
!----------------------------------------------------------------------------------------------------------------------------------
!> How this process's libgfortran sums MATMUL(TRANSPOSE(A), x) (same form and kinds as RotCalcNacelleDrag :8465-8470):
!! 1 = fused chain from +0 (Intel), 2 = fma(A(3,i), x(3), A(1,i)*x(1) + A(2,i)*x(2)) (AMD EPYC), 0 = plain.
!! Probe 1 is S6's (tests/mhk-loads/mhk_shim_l0.f90 matmul_t_fma: the k = 2 product fused or not); probe 2 puts the
!! inexact product in k = 3 (fused in modes 1 and 2). Both are exact-input products whose fused and rounded results differ.
integer(c_int) function ro_matmul_t_fma()
   REAL(R8Ki), ALLOCATABLE :: A(:,:,:)
   REAL(ReKi)              :: x(3)
   REAL(R8Ki)              :: r(3)
   allocate(A(3,3,1))
   A = 0.0_R8Ki
   A(1,1,1) = -1.0_R8Ki
   A(2,1,1) = 1.0_R8Ki + 2.0_R8Ki**(-40)
   x = [1.0_ReKi, 1.0_ReKi - 2.0_ReKi**(-20), 0.0_ReKi]
   r = matmul( transpose(A(:,:,1)), x )
   if (r(1) /= -2.0_R8Ki**(-20) + 2.0_R8Ki**(-40)) then
      ro_matmul_t_fma = 1_c_int
      return
   end if
   A = 0.0_R8Ki
   A(1,1,1) = -1.0_R8Ki
   A(3,1,1) = 1.0_R8Ki + 2.0_R8Ki**(-40)
   x = [1.0_ReKi, 0.0_ReKi, 1.0_ReKi - 2.0_ReKi**(-20)]
   r = matmul( transpose(A(:,:,1)), x )
   ro_matmul_t_fma = merge(2_c_int, 0_c_int, r(1) /= -2.0_R8Ki**(-20) + 2.0_R8Ki**(-40))
end function ro_matmul_t_fma
end module ro_shim_l0

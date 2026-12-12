! Unit rotor-outputs, L0: the registry types of AeroDyn (pin AeroDyn_Types.f90, BEMT_Types.f90, FVW_Types.f90)
! reduced to the fields that RotCavtCrit, SetOutputsFromBEMT, SetOutputsFromFVW, ADTwr_CalcOutput and
! RotCalcNacelleDrag read or write, with the pin's names, kinds and ranks. Meshes are reduced to their fields
! (RoMesh: the routines only index Position, TranslationDisp, Orientation, TranslationVel, Force, Moment; kinds as
! ModMesh_Types.f90:122-139). Shared by the oracle (extract_oracle.py output) and the test shim (ro_shim_l0.f90).
! Module ro_standins: deterministic stand-ins for the other modules' calls inside SetOutputsFromFVW
! (FVW_AeroOuts, AFI_ComputeAirfoilCoefs, UA_CalcOutput, UA_WriteOutputToFile), with warnings, so that the shim's
! Fortran sequencing of those calls is tested at L0.
module ro_types
   use NWTC_Library
   implicit none
   integer(IntKi), public, parameter :: WakeMod_none = 0, WakeMod_BEMT = 1, WakeMod_FVW = 3   ! AeroDyn_Types.f90:43-45
   integer(IntKi), public, parameter :: TwrAero_none = 0, TwrAero_noVIV = 1                   ! :52-53
   integer(IntKi), public, parameter :: BEMMod_2D = 1                                          ! BEMT_Types.f90:45
   type, public :: RoMesh
      real(ReKi), allocatable :: Position(:,:), TranslationVel(:,:), Force(:,:), Moment(:,:)
      real(R8Ki), allocatable :: TranslationDisp(:,:), Orientation(:,:,:)
   end type
   ! ---- stand-ins of other modules' types (fields used by the stand-in routines)
   type, public :: AFI_ParameterType
      real(ReKi) :: a0 = 0, cla = 0, cd0 = 0, cm0 = 0
      integer(IntKi) :: errMode = 0
   end type
   type, public :: AFI_OutputType
      real(ReKi) :: Cl = 0, Cd = 0, Cm = 0, Cpmin = 0
   end type
   type, public :: UA_InputType
      real(ReKi) :: alpha = 0, U = 0, Re = 0, v_ac(2) = 0, omega = 0, UserProp = 0
   end type
   type, public :: UA_OutputType
      real(ReKi) :: Cl = 0, Cd = 0, Cm = 0
   end type
   type, public :: UA_ParameterType
      real(ReKi) :: k = 0
   end type
   type, public :: UA_MiscVarType
      integer(IntKi) :: ncall = 0
   end type
   type, public :: UA_ContinuousStateType
      real(ReKi) :: s = 0
   end type
   type, public :: UA_DiscreteStateType
      real(ReKi) :: s = 0
   end type
   type, public :: UA_OtherStateType
      real(ReKi) :: s = 0
   end type
   type, public :: BEMT_ParameterType
      real(ReKi), allocatable :: chord(:,:)
      integer(IntKi) :: BEM_Mod = 0
   end type
   type, public :: BEMT_OutputType
      real(ReKi), allocatable :: AOA(:,:), cl(:,:), cd(:,:), cm(:,:), Vrel(:,:), cx(:,:), cy(:,:), cz(:,:)
      real(ReKi), allocatable :: Cmx(:,:), Cmy(:,:), Cmz(:,:), Cpmin(:,:)
   end type
   ! ---- FVW (FVW_Types.f90:126-271)
   type, public :: Wng_ParameterType
      real(ReKi), allocatable :: chord_LL(:)
      integer(IntKi), allocatable :: AFindx(:,:)
   end type
   type, public :: FVW_ParameterType
      integer(IntKi) :: nWings = 0
      type(Wng_ParameterType), allocatable :: W(:)
      integer(IntKi), allocatable :: Bld2Wings(:,:)
   end type
   type, public :: Wng_MiscVarType
      real(ReKi), allocatable :: PitchAndTwist(:)
      type(UA_InputType), allocatable :: u_UA(:,:)
      type(UA_MiscVarType) :: m_UA
      type(UA_OutputType) :: y_UA
      type(UA_ParameterType) :: p_UA
      real(ReKi), allocatable :: BN_AxInd(:), BN_TanInd(:), BN_Vrel(:), BN_alpha(:), BN_phi(:), BN_Re(:)
      real(ReKi), allocatable :: BN_UrelWind_s(:,:)
      real(ReKi), allocatable :: BN_Cl_Static(:), BN_Cd_Static(:), BN_Cm_Static(:), BN_Cpmin(:)
      real(ReKi), allocatable :: BN_Cl(:), BN_Cd(:), BN_Cm(:), BN_Cx(:), BN_Cy(:)
   end type
   type, public :: FVW_MiscVarType
      type(Wng_MiscVarType), allocatable :: W(:)
   end type
   type, public :: Wng_OutputType
      real(ReKi), allocatable :: Vind(:,:)
   end type
   type, public :: FVW_OutputType
      type(Wng_OutputType), allocatable :: W(:)
   end type
   type, public :: FVW_ContinuousStateType
      type(UA_ContinuousStateType), allocatable :: UA(:)
   end type
   type, public :: FVW_DiscreteStateType
      type(UA_DiscreteStateType), allocatable :: UA(:)
   end type
   type, public :: FVW_OtherStateType
      type(UA_OtherStateType), allocatable :: UA(:)
   end type
   ! ---- AeroDyn (AeroDyn_Types.f90)
   type, public :: ElemInflowType
      real(ReKi), allocatable :: InflowVel(:,:)
   end type
   type, public :: RotInflowType
      type(ElemInflowType) :: Tower
      real(ReKi) :: InflowOnNacelle(1:3,1:1) = 0.0_ReKi
   end type
   type, public :: RotParameterType
      integer(IntKi) :: NumBlades = 0, NumBlNds = 0, NumTwrNds = 0, TwrAero = 0, MHK = 0
      real(ReKi) :: AirDens = 0, KinVisc = 0, Gravity = 0, Patm = 0, Pvap = 0, MSL2SWL = 0
      real(ReKi), allocatable :: TwrDiam(:), TwrCd(:)
      real(ReKi) :: NacArea(1:3) = 0, NacCd(1:3) = 0, NacDragAC(1:3) = 0
      logical :: CavitCheck = .false.
      type(BEMT_ParameterType) :: BEMT
   end type
   type, public :: RotInputType
      type(RoMesh) :: NacelleMotion, TowerMotion
      type(RoMesh), allocatable :: BladeMotion(:)
   end type
   type, public :: RotOutputType
      type(RoMesh) :: NacelleLoad, TowerLoad
      type(RoMesh), allocatable :: BladeLoad(:)
   end type
   type, public :: RotMiscVarType
      type(BEMT_OutputType) :: BEMT_y
      real(ReKi), allocatable :: DisturbedInflow(:,:,:)
      real(R8Ki), allocatable :: orientationAnnulus(:,:,:,:)
      real(ReKi), allocatable :: W_Twr(:), X_Twr(:), Y_Twr(:)
      real(ReKi), allocatable :: X(:,:), Y(:,:), Z(:,:), M(:,:), Mx(:,:), My(:,:), Mz(:,:)
      real(ReKi), allocatable :: SigmaCavitCrit(:,:), SigmaCavit(:,:)
      logical, allocatable :: CavitWarnSet(:,:)
      real(ReKi), allocatable :: NacDragF(:), NacDragM(:), NacFi(:), NacMi(:)
      real(ReKi), allocatable :: BlFI(:,:,:), BlFA(:,:,:), BlMA(:,:,:)
      type(RoMesh), allocatable :: BladeBuoyLoad(:)
   end type
   type, public :: AD_InputType
      type(RotInputType), allocatable :: rotors(:)
   end type
   type, public :: AD_ParameterType
      type(RotParameterType), allocatable :: rotors(:)
      integer(IntKi) :: Wake_Mod = 0
      logical :: UA_Flag = .false.
      type(FVW_ParameterType) :: FVW
      type(AFI_ParameterType), allocatable :: AFI(:)
   end type
   type, public :: AD_MiscVarType
      type(RotMiscVarType), allocatable :: rotors(:)
      type(FVW_MiscVarType) :: FVW
      type(FVW_OutputType) :: FVW_y
   end type
   type, public :: AD_OutputType
      type(RotOutputType), allocatable :: rotors(:)
   end type
   type, public :: AD_ContinuousStateType
      type(FVW_ContinuousStateType) :: FVW
   end type
   type, public :: AD_DiscreteStateType
      type(FVW_DiscreteStateType) :: FVW
   end type
   type, public :: AD_OtherStateType
      type(FVW_OtherStateType) :: FVW
   end type
end module ro_types

module ro_standins
   use NWTC_Library
   use ro_types
   implicit none
   private
   public :: FVW_AeroOuts, AFI_ComputeAirfoilCoefs, UA_CalcOutput, UA_WriteOutputToFile
contains
   ! FVW_Subs.f90:1719 signature; values read from the inputs (the L0 controls Vrel, phi, alpha through Vind)
   subroutine FVW_AeroOuts(M_sg, M_ag, PitchAndTwist, Vstr_g, Vind_g, Vwnd_g, KinVisc, Chord, AxInd, TanInd, &
                           Vrel_norm, phi, alpha, Re, Urel_s, ErrStat, ErrMsg)
      real(R8Ki), intent(in) :: M_sg(3,3), M_ag(3,3)
      real(ReKi), intent(in) :: PitchAndTwist, Vstr_g(3), Vind_g(3), Vwnd_g(3), KinVisc, Chord
      real(ReKi), intent(out) :: AxInd, TanInd, Vrel_norm, phi, alpha, Re, Urel_s(3)
      integer(IntKi), intent(out) :: ErrStat
      character(*), intent(out) :: ErrMsg
      ErrStat = ErrID_None; ErrMsg = ''
      AxInd = Vwnd_g(1) * 0.01_ReKi + real(M_sg(1,1), ReKi)
      TanInd = Vstr_g(2) * 0.01_ReKi + real(M_ag(2,2), ReKi)
      Vrel_norm = Vind_g(1)
      phi = Vind_g(2)
      alpha = Vind_g(3) - PitchAndTwist
      Re = Chord * 1.0e-3_ReKi / max(KinVisc, 1.0e-6_ReKi)
      Urel_s = Vwnd_g - Vstr_g + Vind_g
      if (Vwnd_g(3) < -900.0_ReKi) then
         ErrStat = ErrID_Warn; ErrMsg = 'FVW_AeroOuts stand-in: Vwnd(3) < -900'
      end if
   end subroutine
   ! AirfoilInfo.f90 signature (alpha, Re, UserProp, p, AFI_interp, ErrStat, ErrMsg)
   subroutine AFI_ComputeAirfoilCoefs(alpha, Re, UserProp, p, AFI_interp, ErrStat, ErrMsg)
      real(ReKi), intent(in) :: alpha, Re, UserProp
      type(AFI_ParameterType), intent(in) :: p
      type(AFI_OutputType), intent(out) :: AFI_interp
      integer(IntKi), intent(out) :: ErrStat
      character(*), intent(out) :: ErrMsg
      ErrStat = ErrID_None; ErrMsg = ''
      AFI_interp%Cl = p%cla * (alpha - p%a0) + UserProp
      AFI_interp%Cd = p%cd0 + 0.01_ReKi * alpha * alpha + Re * 1.0e-9_ReKi
      AFI_interp%Cm = p%cm0 - 0.1_ReKi * alpha
      AFI_interp%Cpmin = -1.0_ReKi - abs(AFI_interp%Cl)
      if (p%errMode == 1 .and. alpha > 1.0_ReKi) then
         ErrStat = ErrID_Warn; ErrMsg = 'AFI stand-in: alpha > 1'
      end if
   end subroutine
   ! UnsteadyAero.f90 signature (i, j, t, u, p, x, xd, OtherState, AFInfo, y, m, ErrStat, ErrMsg)
   subroutine UA_CalcOutput(i, j, t, u_in, p, x, xd, OtherState, AFInfo, y, misc, ErrStat, ErrMsg)
      integer(IntKi), intent(in) :: i, j
      real(DbKi), intent(in) :: t
      type(UA_InputType), intent(in) :: u_in
      type(UA_ParameterType), intent(in) :: p
      type(UA_ContinuousStateType), intent(in) :: x
      type(UA_DiscreteStateType), intent(in) :: xd
      type(UA_OtherStateType), intent(in) :: OtherState
      type(AFI_ParameterType), intent(in) :: AFInfo
      type(UA_OutputType), intent(inout) :: y
      type(UA_MiscVarType), intent(inout) :: misc
      integer(IntKi), intent(out) :: ErrStat
      character(*), intent(out) :: ErrMsg
      ErrStat = ErrID_None; ErrMsg = ''
      y%Cl = AFInfo%cla * u_in%alpha + 0.01_ReKi * u_in%v_ac(1) + x%s + p%k * real(i, ReKi)
      y%Cd = AFInfo%cd0 + 0.001_ReKi * u_in%v_ac(2) + xd%s + real(t, ReKi) * 1.0e-3_ReKi
      y%Cm = AFInfo%cm0 - 0.05_ReKi * u_in%alpha + OtherState%s + 1.0e-4_ReKi * u_in%Re + real(j, ReKi) * 1.0e-6_ReKi
      misc%ncall = misc%ncall + 1
      if (u_in%U > 1.0e3_ReKi) then
         ErrStat = ErrID_Warn; ErrMsg = 'UA stand-in: U > 1000'
      end if
   end subroutine
   subroutine UA_WriteOutputToFile(t, p, y)
      real(DbKi), intent(in) :: t
      type(UA_ParameterType), intent(in) :: p
      type(UA_OutputType), intent(in) :: y
   end subroutine
end module ro_standins

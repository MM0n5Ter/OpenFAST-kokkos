! Unit bemt-inputs, L0: the registry types of AeroDyn (pin AeroDyn_Types.f90) reduced to the fields that
! SetSectAvgInflow and SetInputsForBEMT .. Calculate_MeshOrientation_LiftingLine read or write, with the pin's
! names, kinds and ranks, plus stand-ins for the InflowWind / SeaState handles (bi_stubs.f90). The meshes
! are the real ModMesh MeshType. Shared by the oracles (extract_oracle.py output) and the port shim.
module ad_bi_types
   use NWTC_Library
   implicit none
   integer(IntKi), public, parameter :: TwrPotent_none = 0, TwrShadow_none = 0      ! AeroDyn_Types.f90:46,49
   integer(IntKi), public, parameter :: SA_Wgt_Uniform = 1                          ! :63
   integer(IntKi), public, parameter :: APM_BEM_NoSweepPitchTwist = 1, APM_BEM_Polar = 2, APM_LiftingLine = 3
   integer(IntKi), public, parameter :: BEMMod_2D = 1                               ! BEMT_Types.f90:45
   integer(IntKi), public, parameter :: MaxBl = 3                                   ! AeroDyn_IO_Params.f90:1885
   ! MHK_None (= 0) comes from NWTC_Library (NWTC_Base)
   integer(IntKi), public, parameter :: B1Pitch = 166, B2Pitch = 167, B3Pitch = 168 ! AeroDyn_IO_Params.f90:200
   integer,        public, parameter :: BPitch(3) = (/B1Pitch, B2Pitch, B3Pitch/)    ! :1633
   integer(IntKi), public, parameter :: Uniform_FieldType = 1, Grid3D_FieldType = 2, Grid4D_FieldType = 3  ! IfW_FlowField_Types values
   integer(IntKi), public, parameter :: Ext_FieldType_stub = 9                      ! IfW External field stand-in
   type, public :: FlowFieldType                 ! stand-in (bi_stubs.f90): an analytic pointwise wind
      integer(IntKi) :: FieldType = 1
      real(ReKi)     :: U0 = 8.0_ReKi, xFail = huge(1.0_ReKi), xWarn = huge(1.0_ReKi)
   end type
   type, public :: SeaSt_WaveFieldType           ! stand-in
      real(ReKi)     :: U0 = 1.5_ReKi, xFail = huge(1.0_ReKi)
   end type
   type, public :: GridInterp_MiscVarType        ! stand-in: the last point seen
      real(ReKi)     :: last(3) = 0.0_ReKi
   end type
   type, public :: BEMT_InputType                ! BEMT_Types.f90 (all fields, pin order)
      real(ReKi), dimension(:,:), allocatable :: theta
      real(ReKi) :: chi0 = 0.0_ReKi
      real(ReKi) :: psiSkewOffset = 0.0_ReKi
      real(ReKi), dimension(:), allocatable :: psi_s
      real(ReKi) :: omega = 0.0_ReKi
      real(ReKi) :: TSR = 0.0_ReKi
      real(ReKi), dimension(:,:), allocatable :: Vx
      real(ReKi), dimension(:,:), allocatable :: Vy
      real(ReKi), dimension(:,:), allocatable :: Vz
      real(ReKi), dimension(:,:), allocatable :: omega_z
      real(ReKi), dimension(:,:), allocatable :: xVelCorr
      real(ReKi), dimension(:,:), allocatable :: rLocal
      real(ReKi) :: Un_disk = 0.0_ReKi
      real(ReKi), dimension(1:3) :: V0 = 0.0_ReKi
      real(R8Ki), dimension(1:3) :: x_hat_disk = 0.0_R8Ki
      real(ReKi), dimension(:,:), allocatable :: UserProp
      real(ReKi), dimension(:,:), allocatable :: CantAngle
      real(ReKi), dimension(:,:), allocatable :: drdz
      real(ReKi), dimension(:,:), allocatable :: toeAngle
   end type
   type, public :: ElemInflowType
      real(ReKi), dimension(:,:), allocatable :: InflowVel
   end type
   type, public :: RotInflowType
      type(ElemInflowType), dimension(:), allocatable :: Blade
   end type
   type, public :: RotParameterType
      integer(IntKi) :: NumBlades = 0_IntKi
      integer(IntKi) :: NumBlNds = 0_IntKi
      integer(IntKi) :: MHK = 0_IntKi
      real(ReKi)     :: WtrDpth = 0.0_ReKi
      integer(IntKi) :: TwrPotent = 0_IntKi
      integer(IntKi) :: TwrShadow = 0_IntKi
      integer(IntKi) :: AeroProjMod = 1
      integer(IntKi) :: BEM_Mod = -1
   end type
   type, public :: AD_ParameterType
      logical  :: CompSeaSt = .false.
      type(FlowFieldType), pointer :: FlowField => NULL()
      logical  :: SectAvg = .false.
      integer(IntKi) :: SA_Weighting = 0_IntKi
      real(ReKi) :: SA_PsiBwd = 0.0_ReKi
      real(ReKi) :: SA_PsiFwd = 0.0_ReKi
      integer(IntKi) :: SA_nPerSec = 0_IntKi
      type(SeaSt_WaveFieldType), pointer :: WaveField => NULL()
   end type
   type, public :: RotInputType
      type(MeshType) :: HubMotion
      type(MeshType), dimension(:), allocatable :: BladeRootMotion
      type(MeshType), dimension(:), allocatable :: BladeMotion
      real(ReKi), dimension(:,:), allocatable :: UserProp
   end type
   type, public :: RotMiscVarType
      real(ReKi), dimension(:,:,:), allocatable :: DisturbedInflow
      real(ReKi), dimension(:,:,:), allocatable :: SectAvgInflow
      real(R8Ki), dimension(:,:,:,:), allocatable :: orientationAnnulus
      real(ReKi), dimension(:), allocatable :: AllOuts
      real(ReKi), dimension(:,:), allocatable :: Cant
      real(ReKi), dimension(:,:), allocatable :: Toe
      real(ReKi), dimension(:), allocatable :: hub_theta_x_root
      real(ReKi), dimension(1:3) :: V_diskAvg = 0.0_ReKi
      real(ReKi) :: V_dot_x = 0.0_ReKi
      real(ReKi), dimension(1:3) :: AvgDiskVel = 0.0_ReKi
      real(ReKi), dimension(1:3) :: AvgDiskVelDist = 0.0_ReKi
      type(GridInterp_MiscVarType) :: WaveField_m
      type(BEMT_InputType), dimension(1:2) :: BEMT_u
      real(ReKi) :: yaw = 0.0_ReKi
      real(ReKi) :: tilt = 0.0_ReKi
   end type
end module ad_bi_types

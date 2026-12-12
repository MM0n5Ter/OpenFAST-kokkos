! Unit mhk-loads, L0: the registry types of AeroDyn (pin AeroDyn_Types.f90) reduced to the fields that
! RotCalcBuoyantLoads and RotCalcAddedMassInertiaLoads read or write, with the pin's names, kinds and ranks. Shared by
! the oracle (extract_oracle.py output) and the test shim (mhk_shim_l0.f90). Meshes and mesh maps are the real
! ModMesh types; MHK_None/MHK_FixedBottom/MHK_Floating come from NWTC_Library (as in the pin).
module ad_mhk_types
   use NWTC_Library
   implicit none
   integer(IntKi), public, parameter :: TwrAero_none = 0                 ! AeroDyn_Types.f90:52
   type, public :: ElemInflowType                                        ! :378-381
      real(ReKi), dimension(:,:), allocatable :: InflowAcc
   end type
   type, public :: RotInflowType                                         ! :384-391
      type(ElemInflowType), dimension(:), allocatable :: Blade
      type(ElemInflowType) :: Tower
   end type
   type, public :: RotParameterType                                      ! :401-460
      integer(IntKi) :: NumBlades = 0_IntKi
      integer(IntKi) :: NumBlNds = 0_IntKi
      integer(IntKi) :: NumTwrNds = 0_IntKi
      real(ReKi), dimension(:,:), allocatable :: BlCenBn, BlCenBt
      real(ReKi) :: VolHub = 0.0_ReKi
      real(ReKi) :: HubCenBx = 0.0_ReKi
      real(ReKi) :: VolNac = 0.0_ReKi
      real(ReKi), dimension(1:3) :: NacCenB = 0.0_ReKi
      real(ReKi), dimension(:,:), allocatable :: BlRad, BlDL, BlTaper, BlAxCent, BlIN, BlIT, BlAN, BlAT, BlAM
      real(ReKi), dimension(:), allocatable :: TwrRad, TwrDL, TwrTaper, TwrAxCent, TwrIT, TwrAT
      integer(IntKi) :: TwrAero = 0_IntKi
      integer(IntKi) :: MHK = 0_IntKi
      real(ReKi) :: AirDens = 0.0_ReKi
      real(ReKi) :: Gravity = 0.0_ReKi
      real(ReKi) :: WtrDpth = 0.0_ReKi
      real(ReKi) :: MSL2SWL = 0.0_ReKi
   end type
   type, public :: RotInputType
      type(MeshType) :: NacelleMotion
      type(MeshType) :: TowerMotion
      type(MeshType) :: HubMotion
      type(MeshType), dimension(:), allocatable :: BladeMotion
   end type
   type, public :: RotOutputType
      type(MeshType) :: NacelleLoad
      type(MeshType) :: HubLoad
      type(MeshType) :: TowerLoad
      type(MeshType), dimension(:), allocatable :: BladeLoad
   end type
   type, public :: RotMiscVarType                                        ! :590-620
      type(MeshType), dimension(:), allocatable :: BladeBuoyLoadPoint, BladeBuoyLoad
      type(MeshType) :: TwrBuoyLoadPoint, TwrBuoyLoad
      type(MeshMapType), dimension(:), allocatable :: B_P_2_B_L
      type(MeshMapType) :: T_P_2_T_L
      real(ReKi), dimension(:), allocatable :: HubFB, HubMB, NacFB, NacMB, NacFi, NacMi
      real(ReKi), dimension(:,:,:), allocatable :: BlFI, BlFA, BlMA
      real(ReKi), dimension(:,:), allocatable :: TwrFI, TwrFA
   end type
end module ad_mhk_types

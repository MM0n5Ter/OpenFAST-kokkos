! Unit tower-influence, L0: the registry types of AeroDyn (pin AeroDyn_Types.f90) reduced to the fields the
! tower-influence routines read or write, with the pin's names, kinds and ranks. Shared by the oracles
! (extract_oracle.py output) and the test shim (twr_shim_l0.f90). The meshes are the real ModMesh MeshType.
module ad_twr_types
   use NWTC_Library
   implicit none
   ! AeroDyn_Types.f90:46-51
   integer(IntKi), public, parameter :: TwrPotent_none = 0, TwrPotent_baseline = 1, TwrPotent_Bak = 2
   integer(IntKi), public, parameter :: TwrShadow_none = 0, TwrShadow_Powles = 1, TwrShadow_Eames = 2
   type, public :: ElemInflowType                          ! :378
      real(ReKi), dimension(:,:), allocatable :: InflowVel
   end type
   type, public :: RotInflowType                           ! :384
      type(ElemInflowType), dimension(:), allocatable :: Blade
      type(ElemInflowType) :: Tower
   end type
   type, public :: RotParameterType                        ! :401
      integer(IntKi) :: NumBlades = 0_IntKi
      integer(IntKi) :: NumBlNds = 0_IntKi
      integer(IntKi) :: NumTwrNds = 0_IntKi
      real(ReKi), dimension(:), allocatable :: TwrDiam
      real(ReKi), dimension(:), allocatable :: TwrCd
      real(ReKi), dimension(:), allocatable :: TwrTI
      integer(IntKi) :: TwrPotent = 0_IntKi
      integer(IntKi) :: TwrShadow = 0_IntKi
   end type
   type, public :: RotInputType
      type(MeshType) :: TowerMotion
      type(MeshType) :: HubMotion
      type(MeshType), dimension(:), allocatable :: BladeMotion
   end type
   type, public :: RotMiscVarType
      real(ReKi), dimension(:,:,:), allocatable :: DisturbedInflow   ! :572
      real(ReKi), dimension(:,:), allocatable :: TwrClrnc            ! :582
   end type
end module ad_twr_types

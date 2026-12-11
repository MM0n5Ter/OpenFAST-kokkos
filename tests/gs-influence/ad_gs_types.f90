! Unit gs-influence, L0: the registry types of AeroDyn (pin AeroDyn_Types.f90 / AeroDyn_Registry.txt) reduced to
! the fields the GS routines read or write, with the pin's names, kinds and ranks. Shared by the oracle
! (extract_oracle.py output) and the test shim (gs_shim_l0.f90). The meshes are the real ModMesh MeshType.
module ad_gs_types
   use NWTC_Library
   implicit none
   ! AeroDyn_Registry.txt:41-50
   integer(IntKi), public, parameter :: GSPotent_none = 0, GSPotent_baseline = 1, GSPotent_Bak = 2
   integer(IntKi), public, parameter :: GSShadow_none = 0, GSShadow_Powles = 1, GSShadow_Eames = 2
   integer(IntKi), public, parameter :: GSAero_none = 0, GSAero_noVIV = 1
   type, public :: ElemInflowType                          ! Registry :340 (InflowVel)
      real(ReKi), dimension(:,:), allocatable :: InflowVel
   end type
   type, public :: GSMemberType                            ! Registry :119-126
      integer(IntKi) :: MemberID = 0_IntKi
      integer(IntKi) :: NElements = 0_IntKi
      integer(IntKi), dimension(:), allocatable :: NodeIndx
      real(ReKi), dimension(:), allocatable :: R
      real(ReKi), dimension(:), allocatable :: Cd
      real(ReKi), dimension(:), allocatable :: TI
   end type
   type, public :: GSParameterType                         ! Registry :434-445
      logical :: hasGSMod = .false.
      integer(IntKi) :: GSPotent = 0_IntKi
      integer(IntKi) :: GSShadow = 0_IntKi
      integer(IntKi) :: GSAero = 0_IntKi
      integer(IntKi) :: NMembers = 0_IntKi
      type(GSMemberType), dimension(:), allocatable :: Members
      real(ReKi) :: Density = 0.0_ReKi
   end type
   type, public :: RotParameterType                        ! Registry :401, :429-432
      integer(IntKi) :: NumBlades = 0_IntKi
      integer(IntKi) :: NumBlNds = 0_IntKi
      logical :: hasGSMod = .false.
      integer(IntKi) :: GSPotent = 0_IntKi
      integer(IntKi) :: GSShadow = 0_IntKi
      integer(IntKi) :: GSAero = 0_IntKi
   end type
   type, public :: RotInputType                            ! Registry :475
      type(MeshType) :: GSMotion
      type(MeshType), dimension(:), allocatable :: BladeMotion
   end type
   type, public :: RotOutputType                           ! Registry :490
      type(MeshType) :: GSLoad
   end type
   type, public :: RotMiscVarType                          ! Registry :526
      real(ReKi), dimension(:,:,:), allocatable :: DisturbedInflow
      real(ReKi), dimension(:,:), allocatable :: GSClrnc
   end type
end module ad_gs_types

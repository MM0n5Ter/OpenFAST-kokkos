! Each process builds an independent batch from one frozen Fortran polar.
! Device snapshots come from an independent initialization through the port.
program l0_device
  use iso_c_binding, only: c_ptr, c_int, c_double
  use, intrinsic :: ieee_arithmetic, only: ieee_is_finite
  use NWTC_Library
  use AirfoilInfo_Types
  use AirfoilInfo_ref, only: AFI_Init, AFI_ComputeAirfoilCoefs, AFI_ComputeUACoefs
  use AirfoilInfo, only: port_init => AFI_Init
  use ofk_afi_bridge, only: afi_table, afi_params, table_view, pack_ua, axis_ptr
  implicit none

  interface
    integer(c_int) function ofk_afi_test_device(tables, params, axis, count, mode, alpha, re, user, &
                                                expected_polar, expected_ua, n) bind(C)
      import c_int, c_ptr, c_double, afi_table, afi_params
      type(afi_table), intent(in) :: tables(*)
      type(afi_params), intent(in) :: params(*)
      type(c_ptr), value :: axis
      integer(c_int), value :: count, mode, n
      real(c_double), intent(in) :: alpha(*), re(*), user(*), expected_polar(9,*), expected_ua(44,*)
    end function
  end interface

  integer(c_int), parameter :: n = 1024
  type(AFI_InitInputType) :: cfg
  type(AFI_ParameterType) :: p
  type(AFI_ParameterType), target :: candidate
  type(AFI_OutputType) :: y
  type(AFI_UA_BL_Type) :: ua
  type(afi_table), allocatable :: tables(:)
  type(afi_params), allocatable :: params(:)
  type(afi_params) :: output
  character(1024) :: root, fixture
  character(32) :: test
  character(ErrMsgLen) :: message
  integer(IntKi) :: status
  integer(c_int) :: i, mode, result
  real(c_double) :: alpha(n), re(n), user(n), expected_polar(9,n), expected_ua(44,n)

  if (command_argument_count() /= 3) error stop 'usage: l0_device R_TEST_ROOT CASE MIXED_DAT'
  call get_command_argument(1, root)
  call get_command_argument(2, test)
  call get_command_argument(3, fixture)
  call NWTC_Init(EchoLibVer=.false.)

  cfg%InCol_Alfa = 1
  cfg%InCol_Cl = 2
  cfg%InCol_Cd = 3
  cfg%InCol_Cm = 4
  cfg%InCol_Cpmin = 0
  cfg%UAMod = UA_Gonzalez
  select case (test)
  case ('single')
    cfg%FileName = trim(root)//'/modules/unsteadyaero/ua_redfreq/DU21_A17.dat'
    cfg%AFTabMod = AFITable_1
  case ('multi_re', 'ua360')
    cfg%FileName = trim(root)//'/modules/aerodyn/ad_VerticalAxis_OLAF/Polars.dat'
    cfg%AFTabMod = AFITable_2Re
    if (test == 'ua360') cfg%UAMod = UA_HGMV360
  case ('multi_user')
    cfg%FileName = trim(root)//'/glue-codes/openfast/Fake5MW_AeroLin_B3_UA6/NACA64_A17_2Prop.dat'
    cfg%AFTabMod = AFITable_2User
    cfg%UAMod = UA_Oye
  case ('columns')
    cfg%FileName = fixture
    cfg%AFTabMod = AFITable_2User
    cfg%InCol_Cpmin = 5
    cfg%UAMod = UA_Oye
  case default
    error stop 'unknown AFI device case'
  end select
  call AFI_Init(cfg, p, status, message, 0)
  call check_reference('AFI_Init')
  if (p%AFTabMod /= cfg%AFTabMod) error stop 'AFI reference table mode changed'
  call port_init(cfg, candidate, status, message, 0)
  if (status /= ErrID_None .or. candidate%NumTabs /= p%NumTabs .or. candidate%AFTabMod /= p%AFTabMod) &
    error stop 'AFI candidate setup failed'
  mode = candidate%AFTabMod
#ifdef AFI_USE_LINEAR_RE
  if (mode == AFITable_2Re) mode = 4
#endif
  allocate(tables(p%NumTabs), params(p%NumTabs))
  do i = 1, p%NumTabs
    tables(i) = table_view(candidate, i)
    params(i) = pack_ua(candidate%Table(i)%UA_BL)
  end do

  do i = 1, n
    call sample(i, alpha(i), re(i), user(i))
    call AFI_ComputeAirfoilCoefs(alpha(i), re(i), user(i), p, y, status, message)
    call check_reference('AFI_ComputeAirfoilCoefs')
    expected_polar(:,i) = [y%Cl, y%Cd, y%Cm, y%Cpmin, y%Cd0, y%Cm0, y%f_st, y%FullySeparate, y%FullyAttached]
    call AFI_ComputeUACoefs(p, re(i), user(i), ua, message, status)
    call check_reference('AFI_ComputeUACoefs')
    output = pack_ua(ua)
    expected_ua(:,i) = output%values
  end do
  if (.not. all(ieee_is_finite(expected_polar)) .or. .not. all(ieee_is_finite(expected_ua))) &
    error stop 'non-finite reference output'

  result = ofk_afi_test_device(tables, params, axis_ptr(candidate), candidate%NumTabs, mode, alpha, re, user, expected_polar, expected_ua, n)
  if (result /= 0) error stop 'AFI device comparison failed'
  write(*,'(a,i0,a,i0)') 'PASS '//trim(test)//' tables=', p%NumTabs, ' paired device lookups=', n

contains

  subroutine check_reference(routine)
    character(*), intent(in) :: routine
    if (status /= ErrID_None) then
      write(*,*) trim(test), ' ', routine, ' status=', status, ' ', trim(message)
      error stop 'AFI device reference failed'
    end if
  end subroutine

  subroutine sample(index, angle, reynolds, control)
    integer, intent(in) :: index
    real(c_double), intent(out) :: angle, reynolds, control
    real(c_double) :: fraction
    integer :: t, row, lo, hi

    ! Sample each actual grid, including exact knots, periodic endpoints and
    ! off-grid angles in both directions. The two user tables have different grids.
    t = 1 + mod(index-1, p%NumTabs)
    associate(tab => p%Table(t))
      row = 1 + mod(37*index, tab%NumAlf)
      select case (mod(index, 8))
      case (0)
        angle = -Pi
      case (1)
        angle = Pi
      case (2, 3)
        angle = tab%Alpha(row)
      case (4)
        angle = (tab%Alpha(row) + tab%Alpha(min(row+1,tab%NumAlf)))/2
      case default
        angle = (mod(619*index, 1021)/1020._ReKi - 0.5_ReKi)*12*Pi
      end select
      reynolds = tab%Re
      control = tab%UserProp
    end associate

    if (p%NumTabs == 1) return
    select case (mod(index, 7))
    case (0)
      reynolds = p%Table(1)%Re/2
      control = p%Table(1)%UserProp - 1
    case (1)
      reynolds = p%Table(p%NumTabs)%Re*2
      control = p%Table(p%NumTabs)%UserProp + 1
    case (2, 3)
      ! Keep the exact secondary grid value selected above.
    case default
      lo = 1 + mod(index-1, p%NumTabs-1)
      hi = lo + 1
      fraction = (1 + mod(17*index, 127))/128._ReKi
      reynolds = p%Table(lo)%Re + fraction*(p%Table(hi)%Re - p%Table(lo)%Re)
      control = p%Table(lo)%UserProp + fraction*(p%Table(hi)%UserProp - p%Table(lo)%UserProp)
    end select
  end subroutine
end program

! Differential tests of the public AirfoilInfo interface. Each side reads its
! own file and builds its own tables, so setup differences cannot be hidden.
program l0_afi
  use, intrinsic :: ieee_arithmetic, only: ieee_is_finite
  use iso_fortran_env, only: int64
  use NWTC_Library
  use AirfoilInfo_Types
  use AirfoilInfo_ref, only: ref_init => AFI_Init, ref_polar => AFI_ComputeAirfoilCoefs, ref_ua => AFI_ComputeUACoefs
  use AirfoilInfo, only: AFI_Init, AFI_ComputeAirfoilCoefs, AFI_ComputeUACoefs
  implicit none

  type(AFI_InitInputType) :: cfg
  type(AFI_ParameterType) :: oracle, candidate
  character(1024) :: root, single_file, re_file, user_file, mixed_file, fixture_dir
  character(32) :: test
  integer :: mode, columns, ninit, nquery
  real(ReKi) :: angle, reynolds, prop

  if (command_argument_count() /= 3) error stop 'usage: l0_afi R_TEST_ROOT CASE MIXED_DAT'
  call get_command_argument(1, root)
  call get_command_argument(2, test)
  call get_command_argument(3, mixed_file)
  single_file = trim(root)//'/modules/unsteadyaero/ua_redfreq/DU21_A17.dat'
  re_file = trim(root)//'/modules/aerodyn/ad_VerticalAxis_OLAF/Polars.dat'
  user_file = trim(root)//'/glue-codes/openfast/Fake5MW_AeroLin_B3_UA6/NACA64_A17_2Prop.dat'
  call NWTC_Init(EchoLibVer=.false.)
  ninit = 0
  nquery = 0
  select case (test)
  case ('single')
    do mode = UA_None, UA_BV
      call configure(single_file, AFITable_1, mode)
      call exercise()
    end do
    ! Multiple-table modes on a single polar must fall back to one dimension.
    do mode = AFITable_2Re, AFITable_2User
      call configure(single_file, mode, UA_Gonzalez)
      call exercise()
      if (oracle%AFTabMod /= AFITable_1) call fail('single-table fallback')
    end do
  case ('multi_re', 'multi_user')
    do mode = UA_Gonzalez, UA_BV
      if (test == 'multi_re') then
        call configure(re_file, AFITable_2Re, mode)
      else
        call configure(user_file, AFITable_2User, mode)
      end if
      call exercise()
      if (oracle%NumTabs < 2) call fail('missing secondary dimension')
    end do
    if (test == 'multi_user') call wrap_and_clip()
  case ('columns')
    do columns = 0, 3
      call configure(mixed_file, AFITable_2User, UA_Oye)
      cfg%InCol_Cm = merge(4, 0, btest(columns, 0))
      cfg%InCol_Cpmin = merge(5, 0, btest(columns, 1))
      call exercise()
      if (.not. oracle%Table(1)%ConstData .or. oracle%Table(2)%ConstData .or. &
          oracle%InterpOrd /= 3 .or. oracle%NumCoords /= 3) call fail('mixed fixture')
    end do
  case ('errors')
    call configure(single_file, AFITable_1, UA_Gonzalez)
    cfg%InCol_Alfa = -1
    cfg%InCol_Cl = -2
    cfg%InCol_Cd = -3
    cfg%InCol_Cm = -4
    cfg%InCol_Cpmin = -5
    call initialize(ErrID_Fatal)
    call configure(single_file, 99, UA_Gonzalez)
    call initialize(ErrID_Fatal)
    call configure(trim(single_file)//'.missing', AFITable_1, UA_Gonzalez)
    call initialize(ErrID_Fatal)
    call GetPath(mixed_file, fixture_dir)
    call configure(trim(fixture_dir)//'bad_endpoints.dat', AFITable_1, UA_Gonzalez)
    call initialize(ErrID_Fatal, 'Airfoil data should go')
    call configure(re_file, AFITable_2User, UA_Gonzalez)
    call initialize(ErrID_Fatal)
    call configure(user_file, AFITable_2Re, UA_Gonzalez)
    call initialize(ErrID_Fatal)
    call configure(re_file, AFITable_1, UA_Gonzalez)
    call initialize(ErrID_Warn)
    if (oracle%NumTabs /= 1) call fail('first-table warning')
    call query(0.1_ReKi, 1.e6_ReKi, 0._ReKi)
    call configure(user_file, AFITable_2User, UA_Gonzalez)
    call initialize(ErrID_None)
    ! Force both ExtrapInterp1 routines down the nearly coincident error path.
    oracle%secondVals(1:2) = [0._ReKi, 4*epsilon(1._ReKi)]
    candidate%secondVals(1:2) = oracle%secondVals(1:2)
    call query(0._ReKi, 1.e6_ReKi, oracle%secondVals(2)/2, ErrID_Fatal)
#ifdef AFI_TEST_PORT
  case ('guards')
    ! Avoid running the pin on known invalid subscripts. Only test the safe
    ! port behavior for a missing mandatory field and an empty UA8 peak set.
    call guards()
#endif
  case ('ua360')
    ! Tests the AFI setup branch only. No UA time integration is involved.
    call configure(single_file, AFITable_1, UA_HGMV360)
    call exercise()
    call configure(re_file, AFITable_2Re, UA_HGMV360)
    call exercise()
  case default
    error stop 'unknown AFI test case'
  end select
  write(*,'(a,i0,a,i0)') 'PASS '//trim(test)//' initializations=', ninit, ' paired lookups=', nquery

contains

#ifdef AFI_TEST_PORT
  subroutine guards()
    integer(IntKi) :: status
    character(ErrMsgLen) :: message
    integer :: f
    call configure(single_file, AFITable_1, UA_Gonzalez)
    cfg%InCol_Cl = 0
    call AFI_Init(cfg,candidate,status,message,0)
    if (status /= ErrID_Fatal .or. index(message,'must be positive')==0) call fail('zero column')
    call configure(trim(root)//'/glue-codes/fast-farm/MD_Shared/Airfoils/IEA-15-240-RWT_AeroDyn15_Polar_06.dat', &
                   AFITable_1, UA_HGMV360)
    call AFI_Init(cfg,candidate,status,message,0)
    if (status /= ErrID_None) call fail('thick-root initialization')
    f = candidate%ColUAf
    if (f <= 0) call fail('missing thick-root separation')
    if (.not. all(ieee_is_finite(candidate%Table(1)%Coefs))) call fail('non-finite thick-root polar')
    if (any(candidate%Table(1)%Coefs(:,f) < 0) .or. any(candidate%Table(1)%Coefs(:,f) > 1)) &
      call fail('thick-root separation out of bounds')
    ninit = 2
  end subroutine
#endif

  subroutine configure(path, table_mode, model)
    character(*), intent(in) :: path
    integer, intent(in) :: table_mode, model
    cfg = AFI_InitInputType(FileName=path, AFTabMod=table_mode, InCol_Alfa=1, InCol_Cl=2, &
                            InCol_Cd=3, InCol_Cm=4, InCol_Cpmin=0, UAMod=model)
  end subroutine

  subroutine fail(field)
    character(*), intent(in) :: field
    write(*,*) 'FAIL ', trim(test), ' ', trim(field), ' UAMod=', cfg%UAMod, ' AFTabMod=', cfg%AFTabMod
    write(*,*) 'file=', trim(cfg%FileName), ' angle=', angle, ' Re=', reynolds, ' UserProp=', prop
    error stop 1
  end subroutine

  subroutine check_status(routine, expected, rstat, cstat, rmsg, cmsg)
    character(*), intent(in) :: routine, rmsg, cmsg
    integer(IntKi), intent(in) :: expected, rstat, cstat
    if (rstat /= expected .or. cstat /= rstat .or. rmsg /= cmsg) then
      write(*,*) 'expected status=', expected
      write(*,*) 'reference ', rstat, ' ', trim(rmsg)
      write(*,*) 'candidate ', cstat, ' ', trim(cmsg)
      call fail(routine)
    end if
  end subroutine

  subroutine check_values(label, a, b)
    character(*), intent(in) :: label
    real(ReKi), intent(in) :: a(:), b(:)
    integer :: i
    if (size(a) /= size(b)) call fail(label//' length')
    do i = 1, size(a)
      if (.not. ieee_is_finite(a(i)) .or. transfer(a(i), 0_int64) /= transfer(b(i), 0_int64)) then
        write(*,*) 'index=', i, ' reference=', a(i), ' candidate=', b(i)
        call fail(label)
      end if
    end do
  end subroutine

  subroutine check_vector(label, a, b)
    character(*), intent(in) :: label
    real(ReKi), allocatable, intent(in) :: a(:), b(:)
    if (allocated(a) .neqv. allocated(b)) call fail(label//' allocation')
    if (.not. allocated(a)) return
    if (any(lbound(a) /= lbound(b))) call fail(label//' lower bound')
    call check_values(label, a, b)
  end subroutine

  subroutine check_table(a, b)
    type(AFI_Table_Type), intent(in) :: a, b
    if (a%NumAlf /= b%NumAlf .or. (a%ConstData .neqv. b%ConstData) .or. &
        (a%InclUAdata .neqv. b%InclUAdata)) call fail('table flags')
    call check_values('table axes', [a%Re, a%UserProp], [b%Re, b%UserProp])
    ! The pinned UA_BL and Output records contain only ReKi scalar fields.
    call check_values('table UA_BL', transfer(a%UA_BL,[0._ReKi]), transfer(b%UA_BL,[0._ReKi]))
    call check_vector('Alpha', a%Alpha, b%Alpha)
    if (allocated(a%Coefs) .neqv. allocated(b%Coefs)) call fail('Coefs allocation')
    if (allocated(a%Coefs)) then
      if (any(shape(a%Coefs) /= shape(b%Coefs)) .or. any(lbound(a%Coefs) /= lbound(b%Coefs))) call fail('Coefs bounds')
      call check_values('Coefs', reshape(a%Coefs,[size(a%Coefs)]), reshape(b%Coefs,[size(b%Coefs)]))
    end if
    if (allocated(a%SplineCoefs) .neqv. allocated(b%SplineCoefs)) call fail('SplineCoefs allocation')
    if (allocated(a%SplineCoefs)) then
      if (any(shape(a%SplineCoefs) /= shape(b%SplineCoefs)) .or. &
          any(lbound(a%SplineCoefs) /= lbound(b%SplineCoefs))) call fail('SplineCoefs bounds')
      call check_values('SplineCoefs', reshape(a%SplineCoefs,[size(a%SplineCoefs)]), &
                       reshape(b%SplineCoefs,[size(b%SplineCoefs)]))
    end if
  end subroutine

  subroutine initialize(expected, diagnostic)
    integer(IntKi), intent(in) :: expected
    character(*), intent(in), optional :: diagnostic
    integer(IntKi) :: rstat, cstat, i
    character(ErrMsgLen) :: rmsg, cmsg
    angle = 0
    reynolds = 0
    prop = 0
    ninit = ninit + 1
    if (test == 'single' .and. ninit == 1) then
      call ref_init(cfg, oracle, rstat, rmsg)
      call AFI_Init(cfg, candidate, cstat, cmsg)
    else if (test == 'single' .and. ninit == 2) then
      ! NEWUNIT is negative, which disables NWTC echo output.
      open(71, status='scratch', form='formatted')
      open(72, status='scratch', form='formatted')
      call ref_init(cfg, oracle, rstat, rmsg, 71)
      call AFI_Init(cfg, candidate, cstat, cmsg, 72)
      call check_echo(71, 72)
      close(71)
      close(72)
    else
      call ref_init(cfg, oracle, rstat, rmsg, 0)
      call AFI_Init(cfg, candidate, cstat, cmsg, 0)
    end if
    call check_status('AFI_Init', expected, rstat, cstat, rmsg, cmsg)
    if (present(diagnostic)) then
      if (index(rmsg, diagnostic) == 0) call fail('unexpected diagnostic '//trim(rmsg))
    end if
    if (rstat >= AbortErrLev) return

    associate(a => oracle, b => candidate)
      if (any([a%ColCl,a%ColCd,a%ColCm,a%ColCpmin,a%ColUAf,a%AFTabMod,a%InterpOrd,a%NumCoords,a%NumTabs] /= &
              [b%ColCl,b%ColCd,b%ColCm,b%ColCpmin,b%ColUAf,b%AFTabMod,b%InterpOrd,b%NumCoords,b%NumTabs])) &
        call fail('AFI parameter metadata')
      if (a%FileName /= b%FileName .or. a%BL_file /= b%BL_file) call fail('airfoil filenames')
      call check_values('geometry', [a%RelThickness,a%NonDimArea], [b%RelThickness,b%NonDimArea])
      call check_vector('X_Coord', a%X_Coord, b%X_Coord)
      call check_vector('Y_Coord', a%Y_Coord, b%Y_Coord)
      call check_vector('secondVals', a%secondVals, b%secondVals)
      if (.not. allocated(a%Table) .or. .not. allocated(b%Table)) call fail('Table allocation')
      if (any(lbound(a%Table) /= lbound(b%Table)) .or. size(a%Table) /= size(b%Table)) call fail('Table bounds')
      do i = 1, size(a%Table)
        call check_table(a%Table(i), b%Table(i))
      end do
    end associate
  end subroutine

  subroutine check_echo(ref_unit, cur_unit)
    integer, intent(in) :: ref_unit, cur_unit
    integer :: s1, s2, lines
    character(4096) :: rline, cline
    rewind(ref_unit)
    rewind(cur_unit)
    lines = 0
    do
      read(ref_unit, '(a)', iostat=s1) rline
      read(cur_unit, '(a)', iostat=s2) cline
      if (is_iostat_end(s1) .and. is_iostat_end(s2)) exit
      if (s1 /= 0 .or. s2 /= 0) call fail('echo file length')
      if (rline /= cline) call fail('echo record')
      lines = lines + 1
    end do
    if (lines == 0) call fail('missing echo')
  end subroutine

  subroutine wrap_and_clip()
    integer :: i, col
    real(ReKi) :: theta
    ! Make angular interpolation cross +/-pi and force final f_st clipping
    ! on both sides. Natural polars do not reliably exercise these branches.
    col = oracle%ColUAf
    if (col <= 0) call fail('missing separation column')
    do i = 1, 2
      theta = merge(Pi-0.05_ReKi, -Pi+0.17_ReKi, i == 1)
      associate(t => oracle%Table(i), u => oracle%Table(i)%UA_BL)
        u%alpha0 = theta
        u%alpha1 = -theta
        u%alpha2 = theta
        u%alphaUpper = -theta
        u%alphaLower = theta
        u%alpha0ReverseFlow = -theta
        u%alphaBreakUpper = theta
        u%alphaBreakLower = -theta
        t%SplineCoefs(:,col,0) = merge(-0.25_ReKi, 1.25_ReKi, i == 1)
        t%SplineCoefs(:,col,1:3) = 0
        candidate%Table(i)%UA_BL = u
        candidate%Table(i)%SplineCoefs(:,col,:) = t%SplineCoefs(:,col,:)
      end associate
    end do
    do i = 0, 4
      call query(0.123_ReKi, oracle%Table(1)%Re, oracle%secondVals(1) + &
                 i*(oracle%secondVals(2)-oracle%secondVals(1))/4)
    end do
  end subroutine

  subroutine query(alpha, re, user, failure)
    real(ReKi), intent(in) :: alpha, re, user
    integer(IntKi), intent(in), optional :: failure
    type(AFI_OutputType) :: a, b
    type(AFI_UA_BL_Type) :: ua, ub
    integer(IntKi) :: rstat, cstat, expected
    character(ErrMsgLen) :: rmsg, cmsg
    expected = ErrID_None
    if (present(failure)) expected = failure
    angle = alpha
    reynolds = re
    prop = user
    nquery = nquery + 1
    call ref_polar(alpha, re, user, oracle, a, rstat, rmsg)
    call AFI_ComputeAirfoilCoefs(alpha, re, user, candidate, b, cstat, cmsg)
    call check_status('AFI_ComputeAirfoilCoefs', expected, rstat, cstat, rmsg, cmsg)
    if (rstat < AbortErrLev) then
      call check_values('polar output', transfer(a,[0._ReKi]), transfer(b,[0._ReKi]))
      if (b%f_st < 0 .or. b%f_st > 1) call fail('f_st outside [0,1]')
    end if
    call ref_ua(oracle, re, user, ua, rmsg, rstat)
    call AFI_ComputeUACoefs(candidate, re, user, ub, cmsg, cstat)
    call check_status('AFI_ComputeUACoefs', expected, rstat, cstat, rmsg, cmsg)
    if (rstat < AbortErrLev) call check_values('UA output', transfer(ua,[0._ReKi]), transfer(ub,[0._ReKi]))
  end subroutine

  subroutine exercise()
    integer :: i, j, n
    real(ReKi) :: re, user
    call initialize(ErrID_None)
    n = oracle%NumTabs
    do i = 1, n
      associate(t => oracle%Table(i))
        re = t%Re
        user = t%UserProp
        do j = 1, t%NumAlf
          call query(t%Alpha(j), re, user)
          if (j > 1) call query((t%Alpha(j-1) + t%Alpha(j))/2, re, user)
        end do
        call boundaries(re, user)
        if (i < n) then
          ! Use an interior value off the knots in each secondary interval.
          call boundaries((re + oracle%Table(i+1)%Re)/2, (user + oracle%Table(i+1)%UserProp)/2)
        end if
      end associate
    end do
    call boundaries(oracle%Table(1)%Re/2, oracle%Table(1)%UserProp - 1)
    call boundaries(oracle%Table(n)%Re*2, oracle%Table(n)%UserProp + 1)
  end subroutine

  subroutine boundaries(re, user)
    real(ReKi), intent(in) :: re, user
    real(ReKi) :: angles(10)
    integer :: i
    angles = [-4*Pi-0.2_ReKi, nearest(-Pi,-1._ReKi), -Pi, nearest(-Pi,1._ReKi), -0._ReKi, &
              0.123_ReKi, nearest(Pi,-1._ReKi), Pi, nearest(Pi,1._ReKi), 6*Pi+0.3_ReKi]
    do i = 1, size(angles)
      call query(angles(i), re, user)
    end do
  end subroutine
end program

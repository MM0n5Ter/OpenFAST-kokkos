! Unit tower-influence, L0 (claim 1 + fast vs strict + device path + A6/A7/P6): the pin's TwrInfl /
! TwrInflArray / SetDisturbedInflow skew loop (oracle AeroDyn_TwrInfl_ref, OPENMP=OFF; _rom = the same
! with -fopenmp) against the shim blocks of twr_shim_l0.f90 over ofk_twr_infl. Every output compared
! bit for bit (whole arrays, untouched tails included), plus ErrStat and ErrMsg.
!   OFK_L0_SEED (1), OFK_L0_CASES (300 random cases), OFK_L0_RTOL (0: device variants bitwise too;
!   > 0: device variants within RTOL relative to the array's max |value|, for CUDA), OFK_L0_DUMP (file:
!   every port output, for R7), OFK_L0_ONLY (run only the fixed case with this name), OFK_L0_INFO=1.
module l0_twr_mod
   use, intrinsic :: iso_c_binding, only: c_int, c_long_long
   use NWTC_Library
   use ad_twr_types
   use AeroDyn_TwrInfl_ref
   use AeroDyn_TwrInfl_rom, only: TwrInflArray_rom
   use twr_shim_l0
   implicit none
   integer, parameter :: IK = merge(8, 4, ReKi == 8)
   integer, parameter :: NV = 6
   character(14), parameter :: VNAME(NV) = [character(14) :: 'strict-serial', 'strict-parfor', 'fast-parfor', &
                                            'fast-serial', 'strict-device', 'fast-device']
   integer, parameter :: VMODE(NV) = [0, 0, 1, 1, 0, 1]
   integer(c_long_long), parameter :: BIG = 2_c_long_long**40
   integer(c_long_long), parameter :: VPAR(NV) = [BIG, 0_c_long_long, 0_c_long_long, BIG, BIG, BIG]
   integer(c_long_long), parameter :: VNMIN(NV) = [0_c_long_long, 0_c_long_long, 0_c_long_long, 0_c_long_long, 1_c_long_long, 1_c_long_long]

   type :: CaseT
      character(40) :: name = ''
      integer :: nT = 0, nE = 0, potent = 0, shadow = 0, nBl = 0, nNd = 0, nArr = 0
      integer, allocatable :: en(:,:)
      real(ReKi), allocatable :: pos(:,:), tvel(:,:), tinfl(:,:), D(:), Cd(:), TI(:)
      real(R8Ki), allocatable :: disp(:,:), ori(:,:,:)
      real(ReKi), allocatable :: bpos(:,:,:), binfl(:,:,:), m0(:,:,:), c0(:,:)
      real(R8Ki), allocatable :: bdisp(:,:,:)
      real(ReKi), allocatable :: apos(:,:), ainfl(:,:)
      real(R8Ki) :: xhat(3) = [1.0_R8Ki, 0.0_R8Ki, 0.0_R8Ki]
   end type

   integer(8) :: rng
   integer :: seed, ncases, nfail, ncase, ndiff_total, nrefref, ic, iu
   real(ReKi) :: rtol, worst_dev
   logical :: info, dump
   character(64) :: only
   character(256) :: dumpfile
   type(CaseT) :: c

contains
subroutine l0_main()
   call NWTC_Init(EchoLibVer=.false.)
   if (env_int('OFK_L0_PERF', 0) /= 0) then
      call perf_main()
      return
   end if
   seed = env_int('OFK_L0_SEED', 1)
   ncases = env_int('OFK_L0_CASES', 300)
   rtol = real(env_real('OFK_L0_RTOL', 0.0d0), ReKi)
   info = env_int('OFK_L0_INFO', 0) /= 0
   call get_environment_variable('OFK_L0_ONLY', only)
   call get_environment_variable('OFK_L0_DUMP', dumpfile)
   dump = len_trim(dumpfile) > 0
   if (dump) open(newunit=iu, file=trim(dumpfile), access='stream', form='unformatted', status='replace')
   write(*,'(a,i0,a,i0,a,es9.2,a,i0)') 'l0_twr: seed ', seed, ' random cases ', ncases, ' device rtol ', rtol, ' ReKi ', ReKi
   nfail = 0; ncase = 0; ndiff_total = 0; nrefref = 0; worst_dev = 0

   ! ---- fixed cases, one or more per audit item (tests/tower-influence/unit.md)
   call fixed_branches()
   call fixed_bak()
   call fixed_node_snap()
   call fixed_skew()
   call fixed_accum()
   call fixed_guards()
   call fixed_strike()
   call fixed_check()
   call fixed_rlast()
   call fixed_tie()
   call fixed_array_threads()
   call fixed_handles()
   ! ---- random cases
   if (len_trim(only) == 0) then
      do ic = 1, ncases
         rng = int(seed, 8) * 1000003_8 + int(ic, 8)
         call random_case(c, ic)
         call run_case(c)
      end do
   end if
   if (dump) close(iu)
   write(*,'(a,i0,a,i0,a,i0,a,i0,a,es10.3)') 'l0_twr: cases ', ncase, ', failed ', nfail, ', differing values ', &
        ndiff_total, ', ref-vs-ref differences ', nrefref, ', worst device rel. error ', worst_dev
   if (nfail == 0 .and. nrefref == 0) then
      write(*,'(a)') 'l0_twr: PASS (claim 1: every host variant bitwise vs the pin; device variants ' // &
                     merge('bitwise        ', 'within RTOL    ', rtol <= 0) // ')'
   else
      write(*,'(a)') 'l0_twr: FAIL'
      stop 1
   end if

end subroutine l0_main
   ! ================================================================= helpers
   integer function env_int(name, dflt)
      character(*), intent(in) :: name
      integer, intent(in) :: dflt
      character(64) :: s
      integer :: st
      call get_environment_variable(name, s, status=st)
      env_int = dflt
      if (st == 0 .and. len_trim(s) > 0) read(s, *) env_int
   end function
   real(8) function env_real(name, dflt)
      character(*), intent(in) :: name
      real(8), intent(in) :: dflt
      character(64) :: s
      integer :: st
      call get_environment_variable(name, s, status=st)
      env_real = dflt
      if (st == 0 .and. len_trim(s) > 0) read(s, *) env_real
   end function
   real(8) function rnd()        ! Park-Miller, no overflow in 64-bit
      rng = mod(48271_8 * mod(rng, 2147483647_8) + 1_8, 2147483647_8)
      rnd = real(rng, 8) / 2147483647.0d0
   end function
   real(8) function urand(a, b)
      real(8), intent(in) :: a, b
      urand = a + (b - a) * rnd()
   end function
   integer function irand(a, b)
      integer, intent(in) :: a, b
      irand = min(b, a + int((b - a + 1) * rnd()))
   end function
   logical function want(name)
      character(*), intent(in) :: name
      want = len_trim(only) == 0 .or. trim(only) == trim(name)
   end function

   integer function ndiff(n, a, b)
      integer, intent(in) :: n
      real(ReKi), intent(in) :: a(n), b(n)
      integer :: i
      ndiff = 0
      do i = 1, n
         if (transfer(a(i), 0_IK) /= transfer(b(i), 0_IK)) ndiff = ndiff + 1
      end do
   end function
   real(ReKi) function relerr(n, a, b)  ! max |a-b| / max |b| (NaN/Inf: 0 if the same bits, else huge)
      integer, intent(in) :: n
      real(ReKi), intent(in) :: a(n), b(n)
      integer :: i
      real(ReKi) :: s
      s = tiny(1.0_ReKi); relerr = 0
      do i = 1, n
         if (abs(b(i)) <= huge(b(i))) s = max(s, abs(b(i)))
      end do
      do i = 1, n
         if (transfer(a(i), 0_IK) == transfer(b(i), 0_IK)) cycle
         if (.not. (abs(a(i) - b(i)) <= huge(s))) then
            relerr = huge(s); return
         end if
         relerr = max(relerr, abs(a(i) - b(i)) / s)
      end do
   end function

   ! ================================================================= case construction
   subroutine alloc_case(c, nT, nE, nBl, nNd, nArr)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: nT, nE, nBl, nNd, nArr
      integer :: j
      c%nT = nT; c%nE = nE; c%nBl = nBl; c%nNd = nNd; c%nArr = nArr
      if (allocated(c%en)) deallocate(c%en, c%pos, c%tvel, c%tinfl, c%D, c%Cd, c%TI, c%disp, c%ori, &
                                      c%bpos, c%binfl, c%m0, c%c0, c%bdisp, c%apos, c%ainfl)
      allocate(c%en(2,max(nE,0)), c%pos(3,nT), c%tvel(3,nT), c%tinfl(3,nT), c%D(nT), c%Cd(nT), c%TI(nT))
      allocate(c%disp(3,nT), c%ori(3,3,nT))
      allocate(c%bpos(3,nNd,nBl), c%binfl(3,nNd,nBl), c%bdisp(3,nNd,nBl), c%m0(3,nNd+1,nBl), c%c0(nNd+1,nBl))
      allocate(c%apos(3,nArr), c%ainfl(3,nArr+2))
      c%pos = 0; c%tvel = 0; c%tinfl = 0; c%disp = 0; c%ori = 0
      do j = 1, nT
         c%ori(1,1,j) = 1; c%ori(2,2,j) = 1; c%ori(3,3,j) = 1
      end do
      do j = 1, nE
         c%en(:,j) = [j, j+1]
      end do
      c%D = 6; c%Cd = 1; c%TI = 0.1
      c%bpos = 0; c%binfl = 0; c%bdisp = 0; c%apos = 0
      c%m0 = -7.25_ReKi; c%c0 = -3.5_ReKi; c%ainfl = 0
      c%xhat = [1.0_R8Ki, 0.0_R8Ki, 0.0_R8Ki]
   end subroutine

   ! straight vertical tower, nT nodes, height H, D from 6 to 4, Cd 1.0 -> 0.6, TI 0.1 -> 0.25; wind along +x
   subroutine std_tower(c, H)
      type(CaseT), intent(inout) :: c
      real(8), intent(in) :: H
      integer :: j
      real(8) :: f
      do j = 1, c%nT
         f = merge(real(j-1,8)/real(c%nT-1,8), 0.0d0, c%nT > 1)
         c%pos(:,j) = real([0.0d0, 0.0d0, H*f], ReKi)
         c%D(j) = real(6.0d0 - 2.0d0*f, ReKi); c%Cd(j) = real(1.0d0 - 0.4d0*f, ReKi); c%TI(j) = real(0.1d0 + 0.15d0*f, ReKi)
         c%tinfl(:,j) = real([10.0d0 + 0.1d0*j, 0.7d0, 0.2d0], ReKi)
      end do
   end subroutine

   subroutine set_points(c, P)    ! blade 1 (and the array) get the points P(3,:); inflow (8, 0.5, 0.1) + small
      type(CaseT), intent(inout) :: c
      real(8), intent(in) :: P(:,:)
      integer :: i
      call alloc_case(c, c%nT, c%nE, 1, size(P,2), size(P,2))   ! keeps nothing of the tower: callers set it after
      do i = 1, size(P,2)
         c%bpos(:,i,1) = real(P(:,i), ReKi)
         c%apos(:,i) = real(P(:,i), ReKi)
         c%binfl(:,i,1) = real([8.0d0, 0.5d0, 0.1d0 + 0.01d0*i], ReKi)
         c%ainfl(:,i) = c%binfl(:,i,1)
      end do
   end subroutine

   subroutine build(c, p, u, ri, m)
      type(CaseT), intent(in) :: c
      type(RotParameterType), intent(inout) :: p
      type(RotInputType), intent(inout) :: u
      type(RotInflowType), intent(inout) :: ri
      type(RotMiscVarType), intent(inout) :: m
      integer(IntKi) :: es, j, k
      character(ErrMsgLen) :: em
      p%NumBlades = c%nBl; p%NumBlNds = c%nNd; p%NumTwrNds = c%nT
      p%TwrDiam = c%D; p%TwrCd = c%Cd; p%TwrTI = c%TI; p%TwrPotent = c%potent; p%TwrShadow = c%shadow
      call MeshCreate(BlankMesh=u%TowerMotion, IOS=COMPONENT_INPUT, Nnodes=c%nT, ErrStat=es, ErrMess=em, &
                      Orientation=.true., TranslationDisp=.true., TranslationVel=.true.)
      call chk(es, em, 'MeshCreate tower')
      do j = 1, c%nT
         call MeshPositionNode(u%TowerMotion, j, real(j, ReKi)*[1.0_ReKi, 2.0_ReKi, 3.0_ReKi], es, em)
         call chk(es, em, 'MeshPositionNode tower')
      end do
      ! commit a plain chain (MeshCommit wants every node in an element of one dimensionality), then set the
      ! case's element table (any order, any subset: the routines only read ElemTable(ELEMENT_LINE2))
      do j = 1, c%nT - 1
         call MeshConstructElement(u%TowerMotion, ELEMENT_LINE2, es, em, P1=j, P2=j+1)
         call chk(es, em, 'MeshConstructElement tower')
      end do
      if (c%nT == 1) call MeshConstructElement(u%TowerMotion, ELEMENT_POINT, es, em, P1=1)
      call MeshCommit(u%TowerMotion, es, em)
      call chk(es, em, 'MeshCommit tower')
      if (c%nE > max(c%nT - 1, 0)) stop 'l0_twr: case has more elements than nT-1'
      u%TowerMotion%ElemTable(ELEMENT_LINE2)%nelem = c%nE
      do j = 1, c%nE
         u%TowerMotion%ElemTable(ELEMENT_LINE2)%Elements(j)%ElemNodes(1:2) = c%en(:,j)
      end do
      u%TowerMotion%Position = c%pos            ! after the commit: colocated nodes are allowed (l0_twr_check)
      u%TowerMotion%TranslationDisp = c%disp
      u%TowerMotion%Orientation = c%ori
      u%TowerMotion%TranslationVel = c%tvel
      if (allocated(u%BladeMotion)) deallocate(u%BladeMotion)
      allocate(u%BladeMotion(c%nBl))
      do k = 1, c%nBl
         call MeshCreate(BlankMesh=u%BladeMotion(k), IOS=COMPONENT_INPUT, Nnodes=c%nNd, ErrStat=es, ErrMess=em, &
                         TranslationDisp=.true.)
         call chk(es, em, 'MeshCreate blade')
         do j = 1, c%nNd
            call MeshPositionNode(u%BladeMotion(k), j, real(j, ReKi)*[1.0_ReKi, 0.5_ReKi, 0.25_ReKi], es, em)
            if (j > 1) call MeshConstructElement(u%BladeMotion(k), ELEMENT_LINE2, es, em, P1=j-1, P2=j)
         end do
         if (c%nNd == 1) call MeshConstructElement(u%BladeMotion(k), ELEMENT_POINT, es, em, P1=1)
         if (c%nNd > 0) then
            call MeshCommit(u%BladeMotion(k), es, em)
            call chk(es, em, 'MeshCommit blade')
            u%BladeMotion(k)%Position = c%bpos(:,:,k)
            u%BladeMotion(k)%TranslationDisp = c%bdisp(:,:,k)
         end if
      end do
      call MeshCreate(BlankMesh=u%HubMotion, IOS=COMPONENT_INPUT, Nnodes=1, ErrStat=es, ErrMess=em, Orientation=.true.)
      call MeshPositionNode(u%HubMotion, 1, [0.0_ReKi, 0.0_ReKi, 0.0_ReKi], es, em)
      call MeshConstructElement(u%HubMotion, ELEMENT_POINT, es, em, P1=1)
      call MeshCommit(u%HubMotion, es, em)
      call chk(es, em, 'MeshCommit hub')
      u%HubMotion%Orientation(1,:,1) = c%xhat
      if (allocated(ri%Blade)) deallocate(ri%Blade)
      allocate(ri%Blade(c%nBl))
      do k = 1, c%nBl
         ri%Blade(k)%InflowVel = c%binfl(:,:,k)
      end do
      ri%Tower%InflowVel = c%tinfl
      m%DisturbedInflow = c%m0
      m%TwrClrnc = c%c0
   end subroutine

   subroutine destroy(u)
      type(RotInputType), intent(inout) :: u
      integer(IntKi) :: es, k
      character(ErrMsgLen) :: em
      call MeshDestroy(u%TowerMotion, es, em)
      call MeshDestroy(u%HubMotion, es, em)
      if (allocated(u%BladeMotion)) then
         do k = 1, size(u%BladeMotion)
            call MeshDestroy(u%BladeMotion(k), es, em)
         end do
         deallocate(u%BladeMotion)
      end if
   end subroutine

   subroutine chk(es, em, what)
      integer(IntKi), intent(in) :: es
      character(*), intent(in) :: em, what
      if (es >= AbortErrLev) then
         write(*,'(a)') 'l0_twr: setup error in '//what//': '//trim(em)
         stop 2
      end if
   end subroutine

   ! ================================================================= run one case: every variant vs the oracle
   subroutine run_case(c)
      type(CaseT), intent(in) :: c
      type(RotParameterType) :: p
      type(RotInputType) :: u
      type(RotInflowType) :: ri
      type(RotMiscVarType) :: mr, m2, mv
      real(ReKi), allocatable :: ar(:,:), a2(:,:), av(:,:)
      integer(IntKi) :: esr, es2, esv
      character(ErrMsgLen) :: emr, em2, emv
      integer :: v, nd, nBad
      real(ReKi) :: e
      logical :: isdev
      character(160) :: why

      ncase = ncase + 1; nBad = 0; why = ''
      call build(c, p, u, ri, mr)
      ! --- TwrInfl
      call TwrInfl_ref(p, u, ri, mr, esr, emr)
      m2%DisturbedInflow = c%m0; m2%TwrClrnc = c%c0
      call TwrInfl_ref(p, u, ri, m2, es2, em2)                    ! ref vs ref first
      nd = ndiff(size(mr%DisturbedInflow), mr%DisturbedInflow, m2%DisturbedInflow) + &
           ndiff(size(mr%TwrClrnc), mr%TwrClrnc, m2%TwrClrnc)
      if (nd /= 0 .or. esr /= es2 .or. emr /= em2) nrefref = nrefref + 1
      do v = 1, NV
         call ofk_twr_set_variant(int(VMODE(v), c_int), VPAR(v), VNMIN(v))
         isdev = VNMIN(v) > 0
         mv%DisturbedInflow = c%m0; mv%TwrClrnc = c%c0
         call TwrInfl_ofk(p, u, ri, mv, esv, emv)
         if (dump) write(iu) mv%DisturbedInflow, mv%TwrClrnc, esv
         call cmp('TwrInfl', mr%DisturbedInflow, mv%DisturbedInflow, size(mr%DisturbedInflow))
         call cmp('TwrClrnc', mr%TwrClrnc, mv%TwrClrnc, size(mr%TwrClrnc))
         if (esv /= esr .or. emv /= emr) then
            nBad = nBad + 1; why = trim(why)//' TwrInfl-err('//trim(VNAME(v))//')'
         end if
      end do
      ! --- TwrInflArray (Inflow has 2 untouched tail columns)
      ar = c%ainfl; a2 = c%ainfl
      call TwrInflArray_ref(p, u, ri, mr, c%apos, ar(:,1:c%nArr), esr, emr)
      call TwrInflArray_ref(p, u, ri, m2, c%apos, a2(:,1:c%nArr), es2, em2)
      if (ndiff(size(ar), ar, a2) /= 0 .or. esr /= es2 .or. emr /= em2) nrefref = nrefref + 1
      a2 = c%ainfl
      call TwrInflArray_rom(p, u, ri, m2, c%apos, a2(:,1:c%nArr), es2, em2)  ! the pin with -fopenmp (audit #1)
      if (ndiff(size(ar), ar, a2) /= 0 .or. esr /= es2 .or. emr /= em2) then
         nBad = nBad + 1; why = trim(why)//' pin-OpenMP-vs-pin'
      end if
      do v = 1, NV
         call ofk_twr_set_variant(int(VMODE(v), c_int), VPAR(v), VNMIN(v))
         isdev = VNMIN(v) > 0
         av = c%ainfl
         call TwrInflArray_ofk(p, u, ri, mv, c%apos, av(:,1:c%nArr), esv, emv)
         if (dump) write(iu) av, esv
         call cmp('TwrInflArray', ar, av, size(ar))
         if (esv /= esr .or. emv /= emr) then
            nBad = nBad + 1; why = trim(why)//' Array-err('//trim(VNAME(v))//')'
         end if
      end do
      ! --- SetDisturbedInflow skew projection (audit #8), on the initial DisturbedInflow
      mr%DisturbedInflow = c%m0; mv%DisturbedInflow = c%m0
      if (c%nBl > 0 .and. c%nNd > 0) then
         call SetDisturbedInflow_skew_ref(p, u, mr)
         do v = 1, 2
            call ofk_twr_set_variant(int(v - 1, c_int), -1_c_long_long, -1_c_long_long)
            mv%DisturbedInflow = c%m0
            call SetDisturbedInflow_skew_ofk(p, u, mv)
            isdev = .false.
            call cmp('skew', mr%DisturbedInflow, mv%DisturbedInflow, size(mr%DisturbedInflow))
         end do
      end if
      call ofk_twr_set_variant(-1_c_int, -1_c_long_long, -1_c_long_long)
      call destroy(u)
      if (nBad > 0) nfail = nfail + 1
      if (nBad > 0 .or. info) write(*,'(a,a,a,i0,a)') 'case ', trim(c%name), ': ', nBad, ' failing comparisons'//trim(why)
   contains
      subroutine cmp(what, a, b, n)
         character(*), intent(in) :: what
         integer, intent(in) :: n
         real(ReKi), intent(in) :: a(n), b(n)
         integer :: k
         k = ndiff(n, a, b)
         if (k == 0) return
         if (isdev .and. rtol > 0) then
            e = relerr(n, b, a)
            worst_dev = max(worst_dev, e)
            if (e <= rtol) return
         end if
         ndiff_total = ndiff_total + k
         nBad = nBad + 1
         why = trim(why)//' '//what//'('//trim(VNAME(v))//')'
      end subroutine
   end subroutine

   ! ================================================================= fixed cases
   ! #10: TwrPotent 0/1/2 x TwrShadow 0/1/2 x {on element, nearest interior node (2a), end node |zbar|<1 and
   ! >= 1 (2b), below the base}; a tower with a kink at node 3 (N3 interior, N4 the top).
   subroutine kink_tower(c)
      type(CaseT), intent(inout) :: c
      integer :: j
      c%pos(:,1) = [0.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%pos(:,2) = [0.0_ReKi, 0.0_ReKi, 40.0_ReKi]
      c%pos(:,3) = [0.0_ReKi, 0.0_ReKi, 80.0_ReKi]; c%pos(:,4) = [20.0_ReKi, 0.0_ReKi, 80.0_ReKi]
      do j = 1, 4
         c%tinfl(:,j) = real([10.0d0, 2.0d0, 0.3d0*j], ReKi)
         c%D(j) = real(6.0d0 - 0.5d0*j, ReKi); c%Cd(j) = real(0.5d0 + 0.1d0*j, ReKi); c%TI(j) = real(0.1d0*j, ReKi)
      end do
   end subroutine
   subroutine fixed_branches()
      real(8) :: P(3,11)
      integer :: ip, is
      if (.not. want('l0_twr_branches')) return
      P(:,1) = [5.0d0, 0.5d0, 20.0d0];  P(:,2) = [-5.0d0, 0.3d0, 20.0d0]; P(:,3) = [0.2d0, 5.0d0, 60.0d0]
      P(:,4) = [-3.0d0, 0.0d0, 83.0d0]                                    ! nearest interior node N3: option 2a
      P(:,5) = [23.0d0, 0.5d0, 81.0d0]; P(:,6) = [23.0d0, 0.0d0, 90.0d0]  ! top node N4: 2b, |zbar| < 1 and >= 1
      P(:,7) = [3.0d0, 0.2d0, -1.0d0]                                     ! base node N1: 2b
      P(:,8) = [12.0d0, -1.5d0, 30.0d0]; P(:,9) = [70.0d0, 2.0d0, 30.0d0] ! shadow; far (> 20 D)
      P(:,10) = [10.0d0, 3.0d0, 84.0d0]; P(:,11) = [4.0d0, 0.1d0, 40.0d0]
      do ip = 0, 2
         do is = 0, 2
            c%nT = 4; c%nE = 3
            call set_points(c, P)
            call kink_tower(c)
            c%potent = ip; c%shadow = is
            write(c%name,'(a,i0,a,i0)') 'l0_twr_branches_p', ip, 's', is
            call run_case(c)
         end do
      end do
   end subroutine

   ! #2: the Bak offset (x + 0.1) - 0.1 /= x in general; downstream points so the shadow reads the restored x
   subroutine fixed_bak()
      real(8) :: P(3,240)
      integer :: i, is
      if (.not. want('l0_twr_bak')) return
      rng = 77
      do i = 1, size(P,2)
         P(:,i) = [urand(2.6d0, 40.0d0), urand(-8.0d0, 8.0d0), urand(1.0d0, 79.0d0)]
      end do
      do is = 1, 2
         c%nT = 9; c%nE = 8
         call set_points(c, P)
         call std_tower(c, 80.0d0)
         c%potent = TwrPotent_Bak; c%shadow = is
         write(c%name,'(a,i0)') 'l0_twr_bak_s', is
         call run_case(c)
      end do
   end subroutine

   ! #3: elem_position = 1 +- d, 0 -+ d around the float snap (EqualRealNos4 on REAL(., SiKi)); 1 and 3 elements
   subroutine fixed_node_snap()
      real(8), parameter :: d1(6) = [1.0d-8, 1.0d-6, 1.0d-5, 1.15d-5, 1.25d-5, 3.0d-5]
      real(8), parameter :: d0(7) = [1.0d-8, 1.0d-6, 5.0d-6, 5.9d-6, 6.0d-6, 6.1d-6, 1.0d-5]
      real(8) :: P(3,2*(size(d1)+size(d0)))
      integer :: i, k, nt
      if (.not. want('l0_twr_node_snap')) return
      do nt = 2, 4, 2
         k = 0
         do i = 1, size(d1)
            k = k + 1; P(:,k) = [3.0d0, 0.25d0, 40.0d0*(1.0d0 + d1(i))]
            k = k + 1; P(:,k) = [3.0d0, -0.25d0, 40.0d0*(1.0d0 - d1(i))]
         end do
         do i = 1, size(d0)
            k = k + 1; P(:,k) = [-3.0d0, 0.5d0, -40.0d0*d0(i)]
            k = k + 1; P(:,k) = [-3.0d0, 0.5d0, 40.0d0*d0(i)]
         end do
         c%nT = nt; c%nE = nt - 1
         call set_points(c, P)
         call std_tower(c, 40.0d0*(nt-1))
         c%potent = TwrPotent_baseline; c%shadow = TwrShadow_Powles
         write(c%name,'(a,i0)') 'l0_twr_node_snap_n', nt
         call run_case(c)
      end do
   end subroutine

   ! #8: mixed-kind dot_product of the skew projection (every case runs it; this one with big values)
   subroutine fixed_skew()
      real(8) :: P(3,5), a
      if (.not. want('l0_disturbed_skew')) return
      P = reshape([8d0,1d0,10d0, 9d0,-1d0,20d0, -9d0,2d0,30d0, 7d0,7d0,40d0, 1d0,-8d0,50d0], [3,5])
      c%nT = 3; c%nE = 2
      call set_points(c, P)
      call std_tower(c, 60.0d0)
      c%potent = 1; c%shadow = 2
      c%m0(:,:,1) = reshape([real(ReKi) :: 1.0e3, -2.5e2, 3.3e1, 12.5, 0.1, -0.3, 1.0/3.0, 2.0/7.0, 5.0/11.0, &
                             -1.0e-3, 4.0e4, 7.0, 0.0, -0.0, 1.0, 9.5, 9.25, 9.125], [3,6])
      a = 0.3d0
      c%xhat = [cos(a)*cos(0.2d0), sin(a)*cos(0.2d0), sin(0.2d0)]
      c%name = 'l0_disturbed_skew'
      call run_case(c)
   end subroutine

   ! #9: TwrInflArray accumulates (nonzero initial Inflow, 2 tail columns untouched, applied twice through a
   ! non-contiguous section); TwrInfl overwrites (DisturbedInflow tail j > NNodes untouched); empty sets.
   subroutine fixed_accum()
      real(8) :: Q(3,7)
      type(RotParameterType) :: p
      type(RotInputType) :: u
      type(RotInflowType) :: ri
      type(RotMiscVarType) :: mr
      real(ReKi), allocatable :: bigP(:,:), bigR(:,:), bigV(:,:)
      integer(IntKi) :: es1, es2
      character(ErrMsgLen) :: em1, em2
      integer :: i, n, rep
      if (.not. want('l0_twr_accum')) return
      Q = reshape([6d0,0.5d0,10d0, 9d0,-1d0,20d0, 15d0,2d0,30d0, 4d0,4d0,40d0, -5d0,-1d0,50d0, 3.5d0,0d0,60d0, &
                   8d0,0.2d0,70d0], [3,7])
      c%nT = 6; c%nE = 5
      call set_points(c, Q)
      call std_tower(c, 75.0d0)
      c%potent = 2; c%shadow = 1
      do i = 1, 7
         c%ainfl(:,i) = real([1.5d0*i, -0.5d0, 0.25d0], ReKi)
      end do
      c%ainfl(:,8:9) = 99.0_ReKi
      c%name = 'l0_twr_accum'
      call run_case(c)
      ! twice through non-contiguous sections: Positions(1:3, 1:2n:2) of a (4,2n) array, Inflow(2:4, 1:2n:2)
      ncase = ncase + 1
      n = 7
      allocate(bigP(4,2*n), bigR(5,2*n), bigV(5,2*n))
      bigP = -1; bigR = 0.5_ReKi; bigV = 0.5_ReKi
      do i = 1, n
         bigP(1:3,2*i-1) = real(Q(:,i), ReKi)
      end do
      call build(c, p, u, ri, mr)
      do rep = 1, 2
         call TwrInflArray_ref(p, u, ri, mr, bigP(1:3,1:2*n:2), bigR(2:4,1:2*n:2), es1, em1)
         call ofk_twr_set_variant(0_c_int, 0_c_long_long, 0_c_long_long)
         call TwrInflArray_ofk(p, u, ri, mr, bigP(1:3,1:2*n:2), bigV(2:4,1:2*n:2), es2, em2)
      end do
      call ofk_twr_set_variant(-1_c_int, -1_c_long_long, -1_c_long_long)
      if (ndiff(size(bigR), bigR, bigV) /= 0 .or. es1 /= es2 .or. em1 /= em2) then
         nfail = nfail + 1; write(*,'(a)') 'case l0_twr_accum_noncontig: FAIL'
      else if (info) then
         write(*,'(a)') 'case l0_twr_accum_noncontig: 0 failing comparisons'
      end if
      call destroy(u)
      ! empty point sets: no blade nodes, no array points
      c%nT = 6; c%nE = 5
      call alloc_case(c, 6, 5, 1, 0, 0)
      call std_tower(c, 75.0d0)
      c%potent = 1; c%shadow = 1
      c%name = 'l0_twr_empty'
      call run_case(c)
   end subroutine

   ! #18: HUGE sentinels and EqualRealNos guards; degenerate frames; clearance boundaries; NaN/Inf points
   subroutine fixed_guards()
      real(8) :: P(3,12)
      integer :: is
      if (.not. want('l0_twr_guards')) return
      ! (a) relative wind along the tower axis -> den = 0 (element and node branches); (b) zero relative wind
      P(:,1) = [5d0, 0.5d0, 20d0]; P(:,2) = [3d0, 0.2d0, 85d0]; P(:,3) = [2d0, -3d0, -2d0]; P(:,4) = [4d0, 1d0, 60d0]
      c%nT = 3; c%nE = 2
      call set_points(c, P(:,1:4))
      call std_tower(c, 80.0d0)
      c%tinfl(:,1) = [0.0_ReKi, 0.0_ReKi, 5.0_ReKi]; c%tinfl(:,2) = [0.0_ReKi, 0.0_ReKi, 5.0_ReKi]
      c%tinfl(:,3) = [0.0_ReKi, 0.0_ReKi, 0.0_ReKi]
      c%binfl(:,3,1) = [-0.0_ReKi, 0.0_ReKi, -0.0_ReKi]; c%ainfl(:,3) = c%binfl(:,3,1)
      c%potent = 2; c%shadow = 2; c%name = 'l0_twr_guards_degenerate'
      call run_case(c)
      ! (c) clearance at the 20 D and 0.01 D boundaries (exact geometry: D = 2, e = 0.5 exactly)
      P(:,1) = [41d0, 0d0, 40d0]; P(:,2) = [41d0*(1d0+2d0**(-50)), 0d0, 40d0]; P(:,3) = [1.02d0, 0d0, 40d0]
      P(:,4) = [1.0d0 + 0.02d0*(1d0-2d0**(-45)), 0d0, 40d0]; P(:,5) = [0d0, 41d0, 40d0]; P(:,6) = [-1.03d0, 0d0, 40d0]
      do is = 1, 2
         c%nT = 2; c%nE = 1
         call set_points(c, P(:,1:6))
         call std_tower(c, 80.0d0)
         c%D = 2; c%TI = 0.2
         c%potent = 1; c%shadow = is
         write(c%name,'(a,i0)') 'l0_twr_guards_boundary_s', is
         call run_case(c)
      end do
      ! (c2) exact equalities: clearance = 0.01 D exactly (D = 100, |r| = 51); Powles |ybar| = sqrt(sqrt(x^2+y^2))
      !      exactly (xbar = 15/16, ybar = 5/4, D = 2, wind (10,0,0), e = 0.5 exactly)
      do is = 1, 2
         c%nT = 2; c%nE = 1
         if (is == 1) then
            call set_points(c, reshape([51d0, 0d0, 40d0, 0d0, 51d0, 40d0, -51d0, 0d0, 40d0], [3,3]))
            call std_tower(c, 80.0d0)
            c%D = 100
         else
            call set_points(c, reshape([0.9375d0, 1.25d0, 40d0, 0.9375d0, -1.25d0, 40d0], [3,2]))
            call std_tower(c, 80.0d0)
            c%D = 2
            c%binfl(1,:,1) = 0; c%ainfl(1,1:2) = 0   ! the deficit there is cos(PiBy2)**2 ~ 4e-33: visible only on a 0
         end if
         c%tinfl = 0; c%tinfl(1,:) = 10.0_ReKi
         c%potent = 0; c%shadow = TwrShadow_Powles
         write(c%name,'(a,i0)') 'l0_twr_guards_exact', is
         call run_case(c)
      end do
      ! (d) Eames with TwrTI = 0 (0/0 and y/0 -> NaN into max(., -0.5)); points on the axis (array only, clr < 0)
      P(:,1) = [5d0, 0d0, 20d0]; P(:,2) = [6d0, 1d0, 30d0]; P(:,3) = [7d0, -2d0, 40d0]
      c%nT = 3; c%nE = 2
      call set_points(c, P(:,1:3))
      call std_tower(c, 80.0d0)
      c%TI = 0
      c%potent = 0; c%shadow = TwrShadow_Eames; c%name = 'l0_twr_guards_eames_ti0'
      call run_case(c)
      ! (e) far, overflowing, Inf and NaN coordinates (array only: TwrInfl would stop at a strike)
      P(:,1) = [1d30, 0d0, 10d0]; P(:,2) = [1d200, 0d0, 10d0]; P(:,3) = [0d0, 0d0, 20d0]
      P(:,4) = [3d0, 0d0, 20d0]; P(:,5) = [3d0, 1d0, 1d300]
      c%nT = 3; c%nE = 2
      call set_points(c, P(:,1:5))
      call std_tower(c, 80.0d0)
      c%apos(1,3) = ieee_inf(); c%apos(2,4) = ieee_nan()
      if (ReKi == 4) c%apos(1,2) = ieee_inf()
      c%nBl = 0; c%nNd = 0
      deallocate(c%bpos, c%binfl, c%bdisp, c%m0, c%c0)
      allocate(c%bpos(3,0,0), c%binfl(3,0,0), c%bdisp(3,0,0), c%m0(3,1,0), c%c0(1,0))
      c%potent = 1; c%shadow = 1; c%name = 'l0_twr_guards_nonfinite'
      call run_case(c)
   end subroutine
   real(ReKi) function ieee_inf()
      ieee_inf = huge(1.0_ReKi); ieee_inf = ieee_inf * 2
   end function
   real(ReKi) function ieee_nan()
      real(ReKi) :: z
      z = 0; ieee_nan = ieee_inf() * z
   end function

   ! #19: tower strike: fatal in TwrInfl at blade 2 node 3 (and one exactly on the surface), never in TwrInflArray
   subroutine fixed_strike()
      integer :: j, k, is
      if (.not. want('l0_twr_strike')) return
      do is = 1, 2
         call alloc_case(c, 3, 2, 2, 5, 10)
         call std_tower(c, 80.0d0)
         c%D = 4
         do k = 1, 2
            do j = 1, 5
               c%bpos(:,j,k) = real([3.0d0 + j, 0.3d0*k, 10.0d0*j + k], ReKi)
               c%binfl(:,j,k) = real([9.0d0, 0.2d0*j, 0.0d0], ReKi)
            end do
         end do
         if (is == 1) then
            c%bpos(:,3,2) = [1.0_ReKi, 0.5_ReKi, 32.0_ReKi]      ! inside: clearance < 0
         else
            c%bpos(:,3,2) = [2.0_ReKi, 0.0_ReKi, 40.0_ReKi]      ! on the surface: clearance = 0 exactly
         end if
         c%apos = reshape(c%bpos, [3,10]); c%ainfl(:,1:10) = reshape(c%binfl, [3,10])
         c%potent = 1; c%shadow = 1
         write(c%name,'(a,i0)') 'l0_twr_strike_', is
         call run_case(c)
      end do
   end subroutine

   ! CheckTwrInfl: colocated nodes 3 and 4 (exactly, and within the EqualRealNos tolerance): error, outputs untouched
   subroutine fixed_check()
      real(8) :: P(3,3)
      integer :: is
      if (.not. want('l0_twr_check')) return
      P(:,1) = [5d0, 0.5d0, 20d0]; P(:,2) = [6d0, 1d0, 30d0]; P(:,3) = [7d0, -2d0, 40d0]
      do is = 1, 2
         c%nT = 5; c%nE = 4
         call set_points(c, P)
         call std_tower(c, 80.0d0)
         c%pos(:,4) = c%pos(:,3)
         if (is == 2) c%disp(3,4) = 1.0d-17
         write(c%name,'(a,i0)') 'l0_twr_check_', is
         c%potent = 1; c%shadow = 1
         call run_case(c)
      end do
   end subroutine

   ! #24 (found here): r_TowerBlade is the LAST on-element element's, the clearance uses it with the nearest
   ! element's diameter. Bent tower: (0,0,0)-(0,0,10)-(10,0,20); points that project onto both elements.
   subroutine fixed_rlast()
      real(8) :: P(3,4)
      if (.not. want('l0_twr_rlast')) return
      P(:,1) = [1.0d0, 0.0d0, 9.5d0]; P(:,2) = [1.2d0, 0.3d0, 9.0d0]; P(:,3) = [1.5d0, -0.2d0, 9.8d0]
      P(:,4) = [0.9d0, 0.1d0, 9.9d0]
      c%nT = 3; c%nE = 2
      call set_points(c, P)
      call std_tower(c, 20.0d0)
      c%pos(:,2) = [0.0_ReKi, 0.0_ReKi, 10.0_ReKi]; c%pos(:,3) = [10.0_ReKi, 0.0_ReKi, 20.0_ReKi]
      c%D = [0.8_ReKi, 0.6_ReKi, 0.4_ReKi]
      c%potent = 1; c%shadow = 1
      c%name = 'l0_twr_rlast'
      call run_case(c)
   end subroutine

   ! first minimum (`dist < min_dist`, :6384): two mirrored elements at exactly the same distance; both element orders
   subroutine fixed_tie()
      real(8) :: P(3,3)
      integer :: o
      if (.not. want('l0_twr_tie')) return
      P(:,1) = [0.0d0, 0.0d0, 1.0d0]; P(:,2) = [0.0d0, 0.5d0, 1.5d0]; P(:,3) = [0.0d0, -0.25d0, 0.5d0]
      do o = 1, 3
         c%nT = 3; c%nE = 2
         if (o < 3) then
            call set_points(c, P)
         else   ! nearest-NODE tie (:6485): (0,0,-20) projects on no element, nodes 1 and 3 at exactly the same distance
            call set_points(c, reshape([0.0d0, 0.0d0, -20.0d0], [3,1]))
         end if
         c%pos(:,1) = [-4.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%pos(:,2) = [0.0_ReKi, 0.0_ReKi, 3.0_ReKi]
         c%pos(:,3) = [4.0_ReKi, 0.0_ReKi, 0.0_ReKi]
         c%D = 1; c%Cd = 1; c%TI = 0.1
         c%tinfl(:,1) = [0.0_ReKi, 10.0_ReKi, 0.0_ReKi]; c%tinfl(:,2) = [0.0_ReKi, 10.0_ReKi, 0.0_ReKi]
         c%tinfl(:,3) = [0.0_ReKi, 10.0_ReKi, 0.0_ReKi]
         if (o == 3) then   ! node axes (0,1,0) so zbar = 0, wind along x so the mirrored nodes give different xbar
            c%ori(3,:,1) = [0.0_R8Ki, 1.0_R8Ki, 0.0_R8Ki]; c%ori(3,:,3) = [0.0_R8Ki, 1.0_R8Ki, 0.0_R8Ki]
            c%tinfl = 0; c%tinfl(1,:) = 10.0_ReKi
         end if
         if (o /= 2) then
            c%en(:,1) = [1, 2]; c%en(:,2) = [3, 2]
         else
            c%en(:,1) = [3, 2]; c%en(:,2) = [1, 2]
         end if
         c%potent = 1; c%shadow = 1
         write(c%name,'(a,i0)') 'l0_twr_tie_order', o
         call run_case(c)
      end do
   end subroutine

   ! #1: TwrInflArray on 20000 points (parfor and serial variants; the pin with -fopenmp); run at 1 and 8 threads
   subroutine fixed_array_threads()
      integer :: i
      if (.not. want('l0_twr_array_threads')) return
      rng = 4242
      call alloc_case(c, 12, 11, 1, 1, 20000)
      call std_tower(c, 90.0d0)
      do i = 1, 12
         c%disp(:,i) = [urand(-0.3d0, 0.3d0), urand(-0.3d0, 0.3d0), urand(-0.01d0, 0.01d0)]
         c%tvel(:,i) = real([urand(-0.5d0, 0.5d0), urand(-0.5d0, 0.5d0), 0.0d0], ReKi)
      end do
      do i = 1, 20000
         c%apos(:,i) = real([urand(-60d0, 120d0), urand(-60d0, 60d0), urand(-10d0, 110d0)], ReKi)
         c%ainfl(:,i) = real([urand(5d0, 12d0), urand(-1d0, 1d0), urand(-0.5d0, 0.5d0)], ReKi)
      end do
      c%bpos(:,1,1) = [30.0_ReKi, 0.0_ReKi, 50.0_ReKi]; c%binfl(:,1,1) = [8.0_ReKi, 0.0_ReKi, 0.0_ReKi]
      c%potent = 2; c%shadow = 2; c%name = 'l0_twr_array_threads'
      call run_case(c)
   end subroutine

   ! A6 (two instances interleaved), A7 (in-place parameter change at the same key; copy to a new key; element
   ! table change), P6 (no Kokkos allocation after the first call at a fixed size; host and device paths).
   subroutine fixed_handles()
      type(CaseT) :: ca, cb
      type(RotParameterType) :: pa, pb, pc
      type(RotInputType) :: ua, ub
      type(RotInflowType) :: ra, rb
      type(RotMiscVarType) :: ma, mb, mr
      real(ReKi), allocatable :: xr(:,:), xv(:,:)
      integer(IntKi) :: es1, es2
      character(ErrMsgLen) :: em1, em2
      integer(c_long_long) :: a0, a1, r0, r1, nc, nd
      integer :: it, bad, dv, ir
      if (.not. want('l0_twr_handles')) return
      ncase = ncase + 1; bad = 0
      rng = 99; call random_case(ca, 1001)
      rng = 98; call random_case(cb, 1002)
      cb%nArr = ca%nArr
      if (allocated(cb%apos)) deallocate(cb%apos, cb%ainfl)
      allocate(cb%apos(3,ca%nArr), cb%ainfl(3,ca%nArr+2)); cb%apos = ca%apos; cb%ainfl = ca%ainfl
      call build(ca, pa, ua, ra, ma)
      call build(cb, pb, ub, rb, mb)
      do dv = 0, 1                                   ! host path, then device path
         call ofk_twr_set_variant(0_c_int, 0_c_long_long, int(dv, c_long_long))
         do it = 1, 6                                ! A6: a, b, a, b, ... with changing inputs
            ua%TowerMotion%TranslationDisp = ua%TowerMotion%TranslationDisp * 1.01_R8Ki
            call one(pa, ua, ra, ma, ca)
            call one(pb, ub, rb, mb, cb)
            if (it == 1) then
               ir = ofk_twr_stats(pa, int(ReKi, c_int), a0, r0, nc, nd)
            end if
         end do
         ir = ofk_twr_stats(pa, int(ReKi, c_int), a1, r1, nc, nd)   ! P6: no allocation after the first call
         if (ir /= 0 .or. a1 /= a0) then
            bad = bad + 1; write(*,'(a,i0,a,i0,a,i0)') 'FAIL P6: path ', dv, ' allocations ', a0, ' -> ', a1
         end if
         if (dv == 1 .and. nd < 1) then
            bad = bad + 1; write(*,'(a)') 'FAIL: device path not taken'
         end if
         ! A7: parameters changed in place (same key): the content check must refresh
         pa%TwrDiam = pa%TwrDiam * 1.1_ReKi; pa%TwrCd(1) = pa%TwrCd(1) + 0.05_ReKi
         call one(pa, ua, ra, ma, ca)
         ir = ofk_twr_stats(pa, int(ReKi, c_int), a1, r1, nc, nd)
         if (r1 <= r0) then
            bad = bad + 1; write(*,'(a)') 'FAIL A7: in-place parameter change not refreshed'
         end if
         ! A7: element table changed (reversed) at the same key
         if (ca%nE > 1) then
            ua%TowerMotion%ElemTable(ELEMENT_LINE2)%Elements(1)%ElemNodes(1:2) = &
               ua%TowerMotion%ElemTable(ELEMENT_LINE2)%Elements(1)%ElemNodes(2:1:-1)
            call one(pa, ua, ra, ma, ca)
         end if
         ! A7: a copy of the parameters at another address (new key), then the old key again
         pc = pa
         call one(pc, ua, ra, ma, ca)
         call one(pa, ua, ra, ma, ca)
         call ofk_twr_free(pc)
         call one(pc, ua, ra, ma, ca)               ! freed key used again: a fresh handle
      end do
      call ofk_twr_set_variant(-1_c_int, -1_c_long_long, -1_c_long_long)
      call destroy(ua); call destroy(ub)
      if (bad > 0) nfail = nfail + 1
      if (bad > 0 .or. info) write(*,'(a,i0,a)') 'case l0_twr_handles (A6/A7/P6): ', bad, ' failures'
   contains
      subroutine one(p, u, ri, m, cc)
         type(RotParameterType), intent(in) :: p
         type(RotInputType), intent(in) :: u
         type(RotInflowType), intent(in) :: ri
         type(RotMiscVarType), intent(inout) :: m
         type(CaseT), intent(in) :: cc
         mr%DisturbedInflow = cc%m0; mr%TwrClrnc = cc%c0
         m%DisturbedInflow = cc%m0; m%TwrClrnc = cc%c0
         call TwrInfl_ref(p, u, ri, mr, es1, em1)
         call TwrInfl_ofk(p, u, ri, m, es2, em2)
         if (.not. same(size(m%DisturbedInflow), m%DisturbedInflow, mr%DisturbedInflow) .or. &
             .not. same(size(m%TwrClrnc), m%TwrClrnc, mr%TwrClrnc) .or. es1 /= es2 .or. em1 /= em2) then
            bad = bad + 1; write(*,'(a,i0)') 'FAIL A6/A7: TwrInfl differs, iteration ', it
         end if
         xr = cc%ainfl; xv = cc%ainfl
         call TwrInflArray_ref(p, u, ri, mr, cc%apos, xr(:,1:cc%nArr), es1, em1)
         call TwrInflArray_ofk(p, u, ri, m, cc%apos, xv(:,1:cc%nArr), es2, em2)
         if (.not. same(size(xr), xv, xr) .or. es1 /= es2) then
            bad = bad + 1; write(*,'(a,i0)') 'FAIL A6/A7: TwrInflArray differs, iteration ', it
         end if
      end subroutine
      logical function same(n, a, b)   ! bitwise; on the device path with OFK_L0_RTOL > 0 (CUDA): the declared bound
         integer, intent(in) :: n
         real(ReKi), intent(in) :: a(n), b(n)
         same = ndiff(n, a, b) == 0
         if (.not. same .and. dv == 1 .and. rtol > 0) then
            worst_dev = max(worst_dev, relerr(n, a, b))
            same = relerr(n, a, b) <= rtol
         end if
      end function
   end subroutine

   ! ================================================================= P1 / P4 timing (OFK_L0_PERF=1)
   ! TwrInflArray on n points (and TwrInfl on n blade nodes for n <= 300), tower of nT nodes, TwrPotent 1 +
   ! TwrShadow 1, points around the tower. Per variant: the best of 5 batches, each >= OFK_PERF_TMIN s (0.05).
   !   OFK_PERF_NT (list, "12 50"), OFK_PERF_SIZES (list), OFK_PERF_DEVICE (1: also the device path)
   subroutine perf_main()
      integer, parameter :: MAXS = 32
      integer :: sizes(MAXS), nts(8), ns, nnt, is, it, n, nT, i, dev
      character(256) :: s
      real(8) :: t(8)
      type(RotParameterType) :: p
      type(RotInputType) :: u
      type(RotInflowType) :: ri
      type(RotMiscVarType) :: m
      real(ReKi), allocatable :: x(:,:)
      integer(IntKi) :: es
      character(ErrMsgLen) :: em
      call list_env('OFK_PERF_SIZES', '16 32 57 64 128 150 256 300 512 1000 3000 10000 30000 100000 300000 1000000', sizes, ns)
      call list_env('OFK_PERF_NT', '12 50', nts, nnt)
      dev = env_int('OFK_PERF_DEVICE', 0)
      call get_environment_variable('OMP_NUM_THREADS', s)
      write(*,'(a,a,a,i0)') 'perf: OMP_NUM_THREADS=', trim(s), ' ReKi=', ReKi
      write(*,'(a)') 'perf: us per call | Array: pin  pin-omp  host-serial  host-parfor  host-fast(auto)  device | TwrInfl: pin  port(auto)'
      do it = 1, nnt
         nT = nts(it)
         do is = 1, ns
            n = sizes(is)
            rng = 11
            call alloc_case(c, nT, nT - 1, 3, max(1, min(n, 300) / 3), n)
            call std_tower(c, 90.0d0)
            do i = 1, nT
               c%disp(:,i) = [urand(-0.3d0, 0.3d0), urand(-0.3d0, 0.3d0), urand(-0.01d0, 0.01d0)]
            end do
            do i = 1, n
               c%apos(:,i) = real([urand(-60d0, 120d0), urand(-60d0, 60d0), urand(-10d0, 110d0)], ReKi)
               c%ainfl(:,i) = real([urand(5d0, 12d0), urand(-1d0, 1d0), urand(-0.5d0, 0.5d0)], ReKi)
            end do
            do i = 1, c%nNd
               c%bpos(:,i,:) = real(spread([8.0d0 + i, 0.5d0, 60.0d0 + 0.3d0*i], 2, 3), ReKi)
               c%binfl(:,i,:) = 9.0_ReKi
            end do
            c%potent = 1; c%shadow = 1
            call build(c, p, u, ri, m)
            x = c%ainfl
            t = -1
            t(1) = timeit(1)
            t(2) = timeit(2)
            call ofk_twr_set_variant(0_c_int, BIG, 0_c_long_long);           t(3) = timeit(3)
            call ofk_twr_set_variant(0_c_int, 0_c_long_long, 0_c_long_long); t(4) = timeit(3)
            call ofk_twr_set_variant(1_c_int, -1_c_long_long, 0_c_long_long); t(5) = timeit(3)
            if (dev /= 0) then
               call ofk_twr_set_variant(1_c_int, -1_c_long_long, 1_c_long_long); t(6) = timeit(3)
            end if
            call ofk_twr_set_variant(1_c_int, -1_c_long_long, 0_c_long_long)
            if (n <= 300) then
               t(7) = timeit(4); t(8) = timeit(5)
            end if
            call ofk_twr_set_variant(-1_c_int, -1_c_long_long, -1_c_long_long)
            write(*,'(a,i0,a,i0,a,8f14.2)') 'perf nT=', nT, ' n=', n, ' us:', t
            call destroy(u)
         end do
      end do
   contains
      real(8) function timeit(what)
         integer, intent(in) :: what
         integer(8) :: c0, c1, rate
         integer :: b, k, reps
         real(8) :: tmin, best, el
         tmin = env_real('OFK_PERF_TMIN', 0.05d0)
         call one(what)                                    ! warm-up (first call: handle, Kokkos init)
         reps = 1; best = huge(1.0d0)
         do b = 1, 5
            do
               call system_clock(c0, rate)
               do k = 1, reps
                  call one(what)
               end do
               call system_clock(c1)
               el = real(c1 - c0, 8) / real(rate, 8)
               if (el >= tmin .or. reps >= 2**24) exit
               reps = reps * 2
            end do
            best = min(best, el / reps)
         end do
         timeit = best * 1.0d6
      end function
      subroutine one(what)
         integer, intent(in) :: what
         select case (what)
         case (1); call TwrInflArray_ref(p, u, ri, m, c%apos, x(:,1:n), es, em)
         case (2); call TwrInflArray_rom(p, u, ri, m, c%apos, x(:,1:n), es, em)
         case (3); call TwrInflArray_ofk(p, u, ri, m, c%apos, x(:,1:n), es, em)
         case (4); call TwrInfl_ref(p, u, ri, m, es, em)
         case (5); call TwrInfl_ofk(p, u, ri, m, es, em)
         end select
      end subroutine
   end subroutine
   subroutine list_env(name, dflt, v, nv)
      character(*), intent(in) :: name, dflt
      integer, intent(out) :: v(:), nv
      character(512) :: s
      integer :: st, ios
      call get_environment_variable(name, s, status=st)
      if (st /= 0 .or. len_trim(s) == 0) s = dflt
      v = -1
      read(s, *, iostat=ios) v
      nv = count(v > 0)
   end subroutine
   ! ================================================================= random cases
   subroutine random_case(c, ic)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: ic
      integer :: nT, nE, nBl, nNd, nArr, j, k, i, e, t(2)
      real(8) :: H, lean(2), Dm, a, r, z, v(3), ax(3)
      nT = merge(1, irand(2, 60), rnd() < 0.04d0)
      nE = max(nT - 1, 0)
      if (nE > 2 .and. rnd() < 0.1d0) nE = irand(1, nE)          ! element table not covering every node
      nBl = irand(1, 3); nNd = irand(1, 30); nArr = irand(0, 400)
      call alloc_case(c, nT, nE, nBl, nNd, nArr)
      write(c%name,'(a,i0)') 'random_', ic
      H = urand(20d0, 150d0); lean = [urand(-0.05d0, 0.05d0), urand(-0.05d0, 0.05d0)]
      Dm = urand(1d0, 8d0)
      do j = 1, nT
         z = H * merge(real(j-1,8)/real(max(nT-1,1),8), 0.0d0, nT > 1)
         c%pos(:,j) = real([lean(1)*z + urand(-0.05d0,0.05d0), lean(2)*z + urand(-0.05d0,0.05d0), z], ReKi)
         c%disp(:,j) = [urand(-0.5d0, 0.5d0), urand(-0.5d0, 0.5d0), urand(-0.02d0, 0.02d0)]
         ax = [lean(1) + urand(-0.02d0,0.02d0), lean(2) + urand(-0.02d0,0.02d0), 1.0d0]
         c%ori(3,:,j) = ax / sqrt(sum(ax**2))
         c%tvel(:,j) = real([urand(-1d0,1d0), urand(-1d0,1d0), urand(-0.1d0,0.1d0)], ReKi)
         c%tinfl(:,j) = real([urand(3d0,15d0), urand(-2d0,2d0), urand(-1d0,1d0)], ReKi)
         if (rnd() < 0.04d0) c%tinfl(:,j) = c%tvel(:,j)                       ! zero relative wind
         if (rnd() < 0.04d0) c%tinfl(:,j) = c%tvel(:,j) + real(5d0*c%ori(3,:,j), ReKi)  ! along the axis
         c%D(j) = real(Dm * urand(0.6d0, 1.0d0), ReKi)
         c%Cd(j) = real(urand(0.3d0, 1.5d0), ReKi); c%TI(j) = real(urand(0.05d0, 0.4d0), ReKi)
      end do
      if (nE > 1 .and. rnd() < 0.15d0) then                                     ! shuffled / reversed element table
         do e = 1, nE
            k = irand(1, nE); t = c%en(:,e); c%en(:,e) = c%en(:,k); c%en(:,k) = t
         end do
      end if
      if (nE > 0 .and. rnd() < 0.1d0) c%en = c%en(2:1:-1,:)
      c%potent = irand(0, 2); c%shadow = irand(0, 2)
      do k = 1, nBl
         do j = 1, nNd
            call rpoint(v, 0.6d0, 25d0)
            c%bpos(:,j,k) = real(v, ReKi)
            c%bdisp(:,j,k) = [urand(-0.3d0,0.3d0), urand(-0.3d0,0.3d0), urand(-0.3d0,0.3d0)]
            c%binfl(:,j,k) = real([urand(3d0,15d0), urand(-2d0,2d0), urand(-1d0,1d0)], ReKi)
            c%m0(:,j,k) = real([urand(-20d0,20d0), urand(-20d0,20d0), urand(-20d0,20d0)], ReKi)
         end do
      end do
      do i = 1, nArr
         call rpoint(v, 0.0d0, 30d0)
         c%apos(:,i) = real(v, ReKi)
         c%ainfl(:,i) = real([urand(3d0,15d0), urand(-2d0,2d0), urand(-1d0,1d0)], ReKi)
      end do
      c%ainfl(:,nArr+1:nArr+2) = 42.0_ReKi
      a = urand(0d0, 6.2d0); r = urand(-0.5d0, 0.5d0)
      c%xhat = [cos(a)*cos(r), sin(a)*cos(r), sin(r)]
   contains
      subroutine rpoint(v, rmin, rmax)     ! around the tower, some above the top / below the base
         real(8), intent(out) :: v(3)
         real(8), intent(in) :: rmin, rmax
         real(8) :: rr, th, zz
         rr = (0.5d0*Dm + rmin) + (rmax*Dm) * rnd()**2
         th = urand(0d0, 6.2831853d0); zz = urand(-0.15d0*H, 1.15d0*H)
         v = [lean(1)*zz + rr*cos(th), lean(2)*zz + rr*sin(th), zz]
      end subroutine
   end subroutine
end module l0_twr_mod

program l0_twr
   use l0_twr_mod
   call l0_main()
end program l0_twr

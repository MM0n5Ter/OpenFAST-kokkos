! Unit gs-influence, L0 (claim 1 + fast vs strict + device path + A6/A7/P6): the pin's GSInfl and ADGS_CalcOutput
! (oracle AeroDyn_GSInfl_ref, extracted verbatim) against the shim blocks of gs_shim_l0.f90 over ofk_gs_infl /
! ofk_gs_load. Every output compared bit for bit (whole arrays, untouched tails included), plus ErrStat and ErrMsg.
!   OFK_L0_SEED (1), OFK_L0_CASES (300 random cases), OFK_L0_RTOL (0: device variants bitwise too; > 0: device
!   variants within RTOL relative to the array's max |value|, for CUDA), OFK_L0_DUMP (file: every port output,
!   for R7), OFK_L0_ONLY (run only the fixed case with this name), OFK_L0_INFO=1, OFK_L0_PERF=1 (timing).
module l0_gs_mod
   use, intrinsic :: iso_c_binding, only: c_int, c_long_long
   use NWTC_Library
   use ad_gs_types
   use AeroDyn_GSInfl_ref
   use gs_shim_l0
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
      integer :: nG = 0, potent = 0, shadow = 0, nBl = 0, nNd = 0
      logical :: hasGS = .true.
      type(GSParameterType) :: pg
      real(ReKi), allocatable :: gpos(:,:), gvel(:,:), ginfl(:,:), f0(:,:)
      real(R8Ki), allocatable :: gdisp(:,:)
      real(ReKi), allocatable :: bpos(:,:,:), m0(:,:,:), c0(:,:)
      real(R8Ki), allocatable :: bdisp(:,:,:)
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
   write(*,'(a,i0,a,i0,a,es9.2,a,i0)') 'l0_gs: seed ', seed, ' random cases ', ncases, ' device rtol ', rtol, ' ReKi ', ReKi
   nfail = 0; ncase = 0; ndiff_total = 0; nrefref = 0; worst_dev = 0

   ! ---- fixed cases, one or more per audit item (tests/gs-influence/unit.md)
   call fixed_branches()
   call fixed_bak()
   call fixed_node_snap()
   call fixed_guards()
   call fixed_strike()
   call fixed_check()
   call fixed_rlast()
   call fixed_tie()
   call fixed_blend()
   call fixed_load()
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
   write(*,'(a,i0,a,i0,a,i0,a,i0,a,es10.3)') 'l0_gs: cases ', ncase, ', failed ', nfail, ', differing values ', &
        ndiff_total, ', ref-vs-ref differences ', nrefref, ', worst device rel. error ', worst_dev
   if (nfail == 0 .and. nrefref == 0) then
      write(*,'(a)') 'l0_gs: PASS (claim 1: every host variant bitwise vs the pin; device variants ' // &
                     merge('bitwise        ', 'within RTOL    ', rtol <= 0) // ')'
   else
      write(*,'(a)') 'l0_gs: FAIL'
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
   real(ReKi) function ieee_inf()
      ieee_inf = huge(1.0_ReKi); ieee_inf = ieee_inf * 4
   end function
   real(ReKi) function ieee_nan()
      real(ReKi) :: z
      z = ieee_inf(); ieee_nan = z - z
   end function

   ! ================================================================= case construction
   subroutine alloc_case(c, nG, nBl, nNd)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: nG, nBl, nNd
      c%nG = nG; c%nBl = nBl; c%nNd = nNd
      if (allocated(c%gpos)) deallocate(c%gpos, c%gvel, c%ginfl, c%f0, c%gdisp, c%bpos, c%m0, c%c0, c%bdisp)
      allocate(c%gpos(3,nG), c%gvel(3,nG), c%ginfl(3,nG), c%f0(3,nG), c%gdisp(3,nG))
      allocate(c%bpos(3,nNd,nBl), c%bdisp(3,nNd,nBl), c%m0(3,nNd+1,nBl), c%c0(nNd+1,nBl))
      c%gpos = 0; c%gvel = 0; c%ginfl = 0; c%gdisp = 0; c%f0 = 1.5_ReKi
      c%bpos = 0; c%bdisp = 0
      c%m0 = -7.25_ReKi; c%c0 = -3.5_ReKi
      c%pg%NMembers = 0; c%pg%GSAero = GSAero_none; c%pg%Density = 1.225_ReKi
      if (allocated(c%pg%Members)) deallocate(c%pg%Members)
      allocate(c%pg%Members(0))
      c%hasGS = .true.
   end subroutine

   ! append a member over the existing global nodes nodes(:) with radius r1->r2, Cd, TI linear along the member
   subroutine add_member(c, id, nodes, r1, r2, cd1, cd2, ti1, ti2)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: id, nodes(:)
      real(8), intent(in) :: r1, r2, cd1, cd2, ti1, ti2
      type(GSMemberType), allocatable :: tmp(:)
      integer :: n, j
      real(8) :: f
      n = size(nodes)
      allocate(tmp(c%pg%NMembers + 1))
      if (c%pg%NMembers > 0) tmp(1:c%pg%NMembers) = c%pg%Members
      call move_alloc(tmp, c%pg%Members)
      c%pg%NMembers = c%pg%NMembers + 1
      associate (mm => c%pg%Members(c%pg%NMembers))
         mm%MemberID = id; mm%NElements = n - 1
         allocate(mm%NodeIndx(n), mm%R(n), mm%Cd(n), mm%TI(n))
         mm%NodeIndx = nodes
         do j = 1, n
            f = merge(real(j-1,8)/real(n-1,8), 0.0d0, n > 1)
            mm%R(j) = real(r1 + (r2 - r1)*f, ReKi); mm%Cd(j) = real(cd1 + (cd2 - cd1)*f, ReKi)
            mm%TI(j) = real(ti1 + (ti2 - ti1)*f, ReKi)
         end do
      end associate
   end subroutine

   ! a straight member from node a (position pa) over ne elements to pb: nodes a, i0+1 .. i0+ne-1 (new), b
   subroutine line_member(c, id, a, b, i0, ne, r1, r2)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: id, a, b, i0, ne
      real(8), intent(in) :: r1, r2
      integer :: nodes(ne+1), j
      real(8) :: pa(3), pb(3)
      pa = real(c%gpos(:,a), 8); pb = real(c%gpos(:,b), 8)
      nodes(1) = a; nodes(ne+1) = b
      do j = 1, ne - 1
         nodes(j+1) = i0 + j
         c%gpos(:, i0 + j) = real(pa + (pb - pa)*real(j,8)/real(ne,8), ReKi)
      end do
      call add_member(c, id, nodes, r1, r2, 1.0d0, 0.6d0, 0.1d0, 0.25d0)
   end subroutine

   subroutine set_wind(c)   ! wind mostly along +x, varying per node
      type(CaseT), intent(inout) :: c
      integer :: j
      do j = 1, c%nG
         c%ginfl(:,j) = real([10.0d0 + 0.1d0*j, 0.7d0, 0.2d0], ReKi)
      end do
   end subroutine

   subroutine set_points(c, P, nBl)    ! points P(3,:) spread over nBl blades (blade-major), last blade padded
      type(CaseT), intent(inout) :: c
      real(8), intent(in) :: P(:,:)
      integer, intent(in) :: nBl
      integer :: i, k, j, nNd
      nNd = (size(P,2) + nBl - 1) / nBl
      c%nBl = nBl; c%nNd = nNd
      deallocate(c%bpos, c%bdisp, c%m0, c%c0)
      allocate(c%bpos(3,nNd,nBl), c%bdisp(3,nNd,nBl), c%m0(3,nNd+1,nBl), c%c0(nNd+1,nBl))
      c%bdisp = 0; c%m0 = -7.25_ReKi; c%c0 = -3.5_ReKi
      do i = 1, nNd*nBl
         k = (i - 1)/nNd + 1; j = i - (k - 1)*nNd
         c%bpos(:,j,k) = real(P(:, min(i, size(P,2))), ReKi)
         c%m0(:,j,k) = real([8.0d0, 0.5d0, 0.1d0 + 0.01d0*i], ReKi)
      end do
   end subroutine

   subroutine build(c, p, pg, u, gi, m, y)
      type(CaseT), intent(in) :: c
      type(RotParameterType), intent(inout) :: p
      type(GSParameterType), intent(inout) :: pg
      type(RotInputType), intent(inout) :: u
      type(ElemInflowType), intent(inout) :: gi
      type(RotMiscVarType), intent(inout) :: m
      type(RotOutputType), intent(inout) :: y
      integer(IntKi) :: es, j, k
      character(ErrMsgLen) :: em
      p%NumBlades = c%nBl; p%NumBlNds = c%nNd; p%hasGSMod = c%hasGS
      p%GSPotent = c%potent; p%GSShadow = c%shadow; p%GSAero = c%pg%GSAero
      pg = c%pg
      pg%hasGSMod = c%hasGS; pg%GSPotent = c%potent; pg%GSShadow = c%shadow
      call MeshCreate(BlankMesh=u%GSMotion, IOS=COMPONENT_INPUT, Nnodes=c%nG, ErrStat=es, ErrMess=em, &
                      TranslationDisp=.true., TranslationVel=.true.)
      call chk(es, em, 'MeshCreate GS')
      call MeshCreate(BlankMesh=y%GSLoad, IOS=COMPONENT_OUTPUT, Nnodes=c%nG, ErrStat=es, ErrMess=em, &
                      Force=.true., Moment=.true.)
      call chk(es, em, 'MeshCreate GSLoad')
      do j = 1, c%nG
         call MeshPositionNode(u%GSMotion, j, real(j, ReKi)*[1.0_ReKi, 2.0_ReKi, 3.0_ReKi], es, em)
         call MeshConstructElement(u%GSMotion, ELEMENT_POINT, es, em, P1=j)
         call MeshPositionNode(y%GSLoad, j, real(j, ReKi)*[1.0_ReKi, 2.0_ReKi, 3.0_ReKi], es, em)
         call MeshConstructElement(y%GSLoad, ELEMENT_POINT, es, em, P1=j)
      end do
      call MeshCommit(u%GSMotion, es, em); call chk(es, em, 'MeshCommit GS')
      call MeshCommit(y%GSLoad, es, em); call chk(es, em, 'MeshCommit GSLoad')
      u%GSMotion%Position = c%gpos            ! after the commit: colocated nodes are allowed (l0_gs_check)
      u%GSMotion%TranslationDisp = c%gdisp
      u%GSMotion%TranslationVel = c%gvel
      y%GSLoad%Force = c%f0
      y%GSLoad%Moment = -0.5_ReKi * c%f0
      gi%InflowVel = c%ginfl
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
      m%DisturbedInflow = c%m0
      m%GSClrnc = c%c0
   end subroutine

   subroutine destroy(u, y)
      type(RotInputType), intent(inout) :: u
      type(RotOutputType), intent(inout) :: y
      integer(IntKi) :: es, k
      character(ErrMsgLen) :: em
      call MeshDestroy(u%GSMotion, es, em)
      call MeshDestroy(y%GSLoad, es, em)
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
         write(*,'(a)') 'l0_gs: setup error in '//what//': '//trim(em)
         stop 2
      end if
   end subroutine

   ! ================================================================= run one case: every variant vs the oracle
   subroutine run_case(c)
      type(CaseT), intent(in) :: c
      type(RotParameterType) :: p
      type(GSParameterType) :: pg
      type(RotInputType) :: u
      type(ElemInflowType) :: gi
      type(RotMiscVarType) :: mr, m2, mv
      type(RotOutputType) :: y
      real(ReKi), allocatable :: fr(:,:), mor(:,:)
      integer(IntKi) :: esr, es2, esv
      character(ErrMsgLen) :: emr, em2, emv
      integer :: v, nd, nBad
      real(ReKi) :: e
      logical :: isdev
      character(200) :: why

      if (.not. want(c%name)) return
      ncase = ncase + 1; nBad = 0; why = ''
      call build(c, p, pg, u, gi, mr, y)
      ! --- GSInfl
      call GSInfl_ref(p, pg, u, gi, mr, esr, emr)
      m2%DisturbedInflow = c%m0; m2%GSClrnc = c%c0
      call GSInfl_ref(p, pg, u, gi, m2, es2, em2)                    ! ref vs ref first
      nd = ndiff(size(mr%DisturbedInflow), mr%DisturbedInflow, m2%DisturbedInflow) + &
           ndiff(size(mr%GSClrnc), mr%GSClrnc, m2%GSClrnc)
      if (nd /= 0 .or. esr /= es2 .or. emr /= em2) nrefref = nrefref + 1
      do v = 1, NV
         call ofk_gs_set_variant(int(VMODE(v), c_int), VPAR(v), VNMIN(v))
         isdev = VNMIN(v) > 0
         mv%DisturbedInflow = c%m0; mv%GSClrnc = c%c0
         call GSInfl_ofk(p, pg, u, gi, mv, esv, emv)
         if (dump) write(iu) mv%DisturbedInflow, mv%GSClrnc, esv
         call cmp('GSInfl', mr%DisturbedInflow, mv%DisturbedInflow, size(mr%DisturbedInflow))
         call cmp('GSClrnc', mr%GSClrnc, mv%GSClrnc, size(mr%GSClrnc))
         if (esv /= esr .or. emv /= emr) then
            nBad = nBad + 1; why = trim(why)//' GSInfl-err('//trim(VNAME(v))//')'
            if (info) write(*,'(a,i0,a,i0,3a)') '  ref ', esr, ' port ', esv, ' [', trim(emr), ']'
         end if
      end do
      ! --- ADGS_CalcOutput (Force/Moment start nonzero: the zeroing, and GSAero_none leaving them, are checked)
      call ADGS_CalcOutput_ref(pg, u, gi, mr, y, esr, emr)
      fr = y%GSLoad%Force; mor = y%GSLoad%Moment
      y%GSLoad%Force = c%f0; y%GSLoad%Moment = -0.5_ReKi * c%f0
      call ADGS_CalcOutput_ref(pg, u, gi, mr, y, es2, em2)
      if (ndiff(size(fr), fr, y%GSLoad%Force) + ndiff(size(mor), mor, y%GSLoad%Moment) /= 0 .or. esr /= es2 &
          .or. emr /= em2) nrefref = nrefref + 1
      do v = 1, 2
         call ofk_gs_set_variant(int(v - 1, c_int), -1_c_long_long, -1_c_long_long)
         isdev = .false.
         y%GSLoad%Force = c%f0; y%GSLoad%Moment = -0.5_ReKi * c%f0
         call ADGS_CalcOutput_ofk(pg, u, gi, mv, y, esv, emv)
         if (dump) write(iu) y%GSLoad%Force, y%GSLoad%Moment, esv
         call cmp('GSLoad', fr, y%GSLoad%Force, size(fr))
         call cmp('GSMoment', mor, y%GSLoad%Moment, size(mor))
         if (esv /= esr .or. emv /= emr) then
            nBad = nBad + 1; why = trim(why)//' Load-err('//trim(VNAME(v))//')'
         end if
      end do
      call ofk_gs_set_variant(-1_c_int, -1_c_long_long, -1_c_long_long)
      call destroy(u, y)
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
   ! a vertical member, nodes 1..7 at z = 0..60 (6 elements), R 3 -> 2
   subroutine std_member(c, nExtra)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: nExtra
      call alloc_case(c, 7 + nExtra, 1, 1)
      c%gpos(:,1) = 0; c%gpos(:,7) = [0.0_ReKi, 0.0_ReKi, 60.0_ReKi]
      call line_member(c, 11, 1, 7, 1, 6, 3.0d0, 2.0d0)
      call set_wind(c)
   end subroutine
   ! points around a vertical member of height 60: on-element (upstream, downstream, side), beyond both ends
   ! with |zbar| < 1 and >= 1, inside the far field limit and beyond it
   subroutine std_points(P)
      real(8), allocatable, intent(out) :: P(:,:)
      integer :: i, n
      real(8) :: z(8), x(7)
      z = [-4.0d0, -1.0d0, 7.3d0, 30.0d0, 59.0d0, 60.9d0, 62.5d0, 66.0d0]
      x = [-25.0d0, -6.0d0, 3.5d0, 9.0d0, 31.0d0, 70.0d0, 140.0d0]
      n = 0
      allocate(P(3, size(z)*size(x)*2))
      do i = 1, size(z)*size(x)
         n = n + 1; P(:,n) = [x(mod(i-1,size(x))+1), 0.7d0*mod(i,5) - 1.3d0, z((i-1)/size(x)+1)]
         n = n + 1; P(:,n) = [0.37d0*x(mod(i-1,size(x))+1), x(mod(i+2,size(x))+1)*0.5d0, z((i-1)/size(x)+1)]
      end do
   end subroutine

   ! #10: GSPotent 0/1/2 x GSShadow 0/1/2 on the standard member; hasGSMod off; potent = shadow = 0 with colocated
   ! nodes (the pin returns before CheckGSInfl)
   subroutine fixed_branches()
      real(8), allocatable :: P(:,:)
      integer :: ip, is
      call std_points(P)
      do ip = 0, 2
         do is = 0, 2
            call std_member(c, 0)
            call set_points(c, P, 3)
            c%potent = ip; c%shadow = is
            write(c%name,'(a,i0,a,i0)') 'l0_gs_branches_p', ip, 's', is
            call run_case(c)
         end do
      end do
      call std_member(c, 0); call set_points(c, P, 2)
      c%potent = 1; c%shadow = 2; c%hasGS = .false.; c%name = 'l0_gs_hasgs_off'
      call run_case(c)
      call std_member(c, 0); call set_points(c, P, 2)
      c%gpos(:,3) = c%gpos(:,2)
      c%potent = 0; c%shadow = 0; c%name = 'l0_gs_none_none'
      call run_case(c)
      call std_member(c, 0); call set_points(c, P, 2)   ! no members at all: v_result = 0 is still added (-0 -> +0)
      c%pg%NMembers = 0; deallocate(c%pg%Members); allocate(c%pg%Members(0))
      c%m0(1,:,:) = -0.0_ReKi
      c%potent = 1; c%shadow = 1; c%name = 'l0_gs_nmem0'
      call run_case(c)
   end subroutine

   ! #2: the default-kind 0.1 of the Bak model (:6780, :6787); 240 downstream points
   subroutine fixed_bak()
      real(8) :: P(3,240)
      integer :: i, is
      do i = 1, 240
         P(:,i) = [2.6d0 + 0.37d0*i, -9.0d0 + 0.075d0*i, 1.0d0 + 0.24d0*i]
      end do
      do is = 1, 2
         call std_member(c, 0); call set_points(c, P, 3)
         c%potent = 2; c%shadow = is
         write(c%name,'(a,i0)') 'l0_gs_bak_s', is
         call run_case(c)
      end do
   end subroutine

   ! #3: the node snap in single precision (:6973-6979): elem_position = 1 +- d and 0 -+ d on a 2-element member,
   ! also for 1 element (no neighbour)
   subroutine fixed_node_snap()
      real(8) :: d(8), P(3,64)
      integer :: i, n, ne
      d = [1d-8, 3d-8, 1d-7, 3d-7, 1d-6, 6d-6, 1d-5, 3d-5]
      do ne = 1, 2
         n = 0
         do i = 1, 8
            n = n + 1; P(:,n) = [3.0d0, 0.5d0, 10.0d0*(1.0d0 + d(i))]
            n = n + 1; P(:,n) = [3.0d0, 0.5d0, 10.0d0*(1.0d0 - d(i))]
            n = n + 1; P(:,n) = [3.0d0, 0.5d0, -10.0d0*d(i)]
            n = n + 1; P(:,n) = [3.0d0, 0.5d0, 10.0d0*d(i)]
            n = n + 1; P(:,n) = [-4.0d0, 1.5d0, 5.0d0*(1.0d0 + d(i))]
            n = n + 1; P(:,n) = [-4.0d0, 1.5d0, 5.0d0*(1.0d0 - d(i))]
            n = n + 1; P(:,n) = [6.0d0, -2.0d0, 10.0d0 + 10.0d0*d(i)]
            n = n + 1; P(:,n) = [6.0d0, -2.0d0, -10.0d0*d(i)*3]
         end do
         call alloc_case(c, 3, 1, 1)
         c%gpos(:,1) = 0; c%gpos(:,3) = [0.0_ReKi, 0.0_ReKi, 10.0_ReKi]
         if (ne == 2) then
            call line_member(c, 4, 1, 3, 1, 2, 1.0d0, 0.8d0)
         else
            c%gpos(:,2) = [0.0_ReKi, 0.0_ReKi, 10.0_ReKi]; c%gpos(:,3) = [9.0_ReKi, 9.0_ReKi, 9.0_ReKi]
            call add_member(c, 4, [1, 2], 1.0d0, 0.8d0, 1.0d0, 0.6d0, 0.1d0, 0.25d0)
         end if
         call set_wind(c); call set_points(c, P, 2)
         c%potent = 1; c%shadow = 1
         write(c%name,'(a,i0)') 'l0_gs_node_snap_e', ne
         call run_case(c)
      end do
   end subroutine

   ! #18: sentinels and guards
   subroutine fixed_guards()
      real(8), allocatable :: P(:,:)
      real(8) :: Q(3,8)
      call std_points(P)
      ! wind along the member axis (degenerate frame, both options), zero wind at some nodes, -0 initial inflow
      call std_member(c, 0); call set_points(c, P, 2)
      c%ginfl(:,1:4) = 0; c%ginfl(:,5) = [0.0_ReKi, 0.0_ReKi, 9.0_ReKi]; c%ginfl(:,6:7) = 0
      c%gvel(:,6) = [0.0_ReKi, 0.0_ReKi, -2.0_ReKi]
      c%m0(2,:,:) = -0.0_ReKi
      c%potent = 2; c%shadow = 1; c%name = 'l0_gs_guards_degenerate'
      call run_case(c)
      ! relative wind ALMOST along the axis: den tiny but nonzero, EqualRealNos(den, 0) true (DP: 1e-15; SP: 1e-7)
      call std_member(c, 0); call set_points(c, P, 2)
      c%ginfl(:,2) = [1e-15_ReKi, 0.0_ReKi, 9.0_ReKi]; c%ginfl(:,3) = [1e-7_ReKi, 0.0_ReKi, 9.0_ReKi]
      c%ginfl(:,4) = [0.0_ReKi, -3e-15_ReKi, 7.0_ReKi]; c%ginfl(:,5) = [2e-6_ReKi, 1e-6_ReKi, -9.0_ReKi]
      c%ginfl(:,1) = [1e-15_ReKi, 1e-15_ReKi, 4.0_ReKi]; c%ginfl(:,7) = [8e-6_ReKi, 0.0_ReKi, 4.0_ReKi]   ! top node (NearestPoint): SP den in (tol, 2 tol)
      c%ginfl(:,3) = [5e-6_ReKi, 0.0_ReKi, 9.0_ReKi]     ! SP: below EqualRealNos4's 5.96e-6
      c%ginfl(:,6) = [8e-6_ReKi, 0.0_ReKi, 9.0_ReKi]     ! SP: above it, below twice it
      c%m0(:,:,1) = 0                                    ! blade 1 starts from zero inflow: tiny deficits stay visible
      c%potent = 1; c%shadow = 2; c%name = 'l0_gs_guards_near_axial'
      call run_case(c)
      ! Powles |ybar| = denom exactly (:6802): vertical member R = 1 (2/D = 1), wind exactly +x, so xbar and ybar
      ! are the point's x and y; ybar = 2 and xbar the value next to sqrt(12) with sqrt(sqrt(x*x + 4)) == 2 in ReKi.
      ! The deficit at the boundary is cos(PiBy2)^2 ~ 1e-33 (DP), so that point's initial inflow is 0
      call alloc_case(c, 2, 1, 1)
      c%gpos(:,1) = 0; c%gpos(:,2) = [0.0_ReKi, 0.0_ReKi, 100.0_ReKi]
      call add_member(c, 1, [1, 2], 1.0d0, 1.0d0, 1.0d0, 1.0d0, 0.1d0, 0.1d0)
      c%ginfl(:,1) = [8.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%ginfl(:,2) = c%ginfl(:,1)
      Q = 0
      Q(:,1) = [exact_x(), 2.0d0, 50.0d0]; Q(:,2) = [exact_x(), -2.0d0, 40.0d0]
      Q(:,3) = [3.0d0, 2.0d0, 30.0d0]; Q(:,4) = [5.0d0, 1.0d0, 20.0d0]
      call set_points(c, Q(:,1:4), 1)
      c%m0(:,1:2,1) = 0
      c%potent = 0; c%shadow = 1; c%name = 'l0_gs_guards_powles_exact'
      call run_case(c)
      ! clearance exactly 20 D and 0.01 D (R = 50: D = 100, 0.01 D = 1, 20 D = 2000; both exact in both kinds)
      call alloc_case(c, 2, 1, 1)
      c%gpos(:,1) = 0; c%gpos(:,2) = [0.0_ReKi, 0.0_ReKi, 1000.0_ReKi]
      call add_member(c, 1, [1, 2], 50.0d0, 50.0d0, 1.0d0, 1.0d0, 0.1d0, 0.1d0)
      call set_wind(c)
      Q(:,1) = [2050.0d0, 0.0d0, 500.0d0]; Q(:,2) = [-2050.0d0, 0.0d0, 500.0d0]; Q(:,3) = [51.0d0, 0.0d0, 300.0d0]
      Q(:,4) = [0.0d0, 51.0d0, 300.0d0]; Q(:,5) = [2050.0d0*(1+1d-15), 0.0d0, 500.0d0]
      Q(:,6) = [51.5d0, 0.0d0, 300.0d0]; Q(:,7) = [0.0d0, -2049.0d0, 700.0d0]; Q(:,8) = [-51.0d0, 0.0d0, 10.0d0]
      call set_points(c, Q, 2)
      c%potent = 1; c%shadow = 1; c%name = 'l0_gs_guards_boundary'
      call run_case(c)
      ! Eames with TI = 0: NaN into max(u, -0.5)
      call std_member(c, 0); call set_points(c, P, 2)
      c%pg%Members(1)%TI = 0
      c%potent = 1; c%shadow = 2; c%name = 'l0_gs_guards_eames_ti0'
      call run_case(c)
      ! nonfinite blade positions; a second member with a NaN node (min(GSClrnc, NaN) both ways round)
      call std_member(c, 3)
      c%gpos(:,8) = [20.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%gpos(:,10) = [20.0_ReKi, 0.0_ReKi, 60.0_ReKi]
      call line_member(c, 12, 8, 10, 8, 2, 1.0d0, 1.0d0)
      c%gpos(:,9) = [ieee_nan(), 0.0_ReKi, 30.0_ReKi]
      c%pg%Members(2)%R = ieee_nan()          ! NaN clearance on member 2 for every point
      call set_wind(c)
      Q(:,1) = [1d30, 0.0d0, 3.0d0]; Q(:,2) = [1d200, 1.0d0, 3.0d0]; Q(:,3) = [5.0d0, 1d30, 40.0d0]
      Q(:,4) = [10.0d0, 1.0d0, 20.0d0]; Q(:,5) = [-5.0d0, 2.0d0, 70.0d0]; Q(:,6) = [8.0d0, 0.0d0, 30.0d0]
      Q(:,7) = [40.0d0, 0.0d0, -3.0d0]; Q(:,8) = [10.0d0, 0.0d0, 61.0d0]
      call set_points(c, Q, 2)
      if (ReKi == 8) c%bpos(1,2,1) = real(Q(1,2), ReKi)   ! 1e200 (DP only; Q(1,2) avoids a compile-time overflow in SP)
      c%bpos(2,3,2) = ieee_inf(); c%bpos(3,4,2) = ieee_nan()
      c%potent = 2; c%shadow = 2; c%name = 'l0_gs_guards_nonfinite'
      call run_case(c)
      c%pg%Members = c%pg%Members(2:1:-1)   ! NaN member first
      c%name = 'l0_gs_guards_nonfinite_rev'
      call run_case(c)
   end subroutine

   real(8) function exact_x()   ! x next to sqrt(12) with sqrt(sqrt(x*x + 2*2)) == 2 in ReKi (l0_gs_guards_powles_exact)
      real(ReKi) :: x, y, xu, xd
      integer :: k
      y = 2.0_ReKi; x = sqrt(12.0_ReKi); xu = x; xd = x
      do k = 1, 64
         if (sqrt(sqrt(xu*xu + y*y)) == y) then
            exact_x = real(xu, 8); return
         end if
         if (sqrt(sqrt(xd*xd + y*y)) == y) then
            exact_x = real(xd, 8); return
         end if
         xu = nearest(xu, 1.0_ReKi); xd = nearest(xd, -1.0_ReKi)
      end do
      stop 'l0_gs: no exact Powles boundary point'
   end function

   ! #19: GS strike: fatal on the first blade node (k, j order) with clearance <= 0 on any member; GSClrnc there
   ! = minimum over the members before the striking one; later nodes untouched
   subroutine fixed_strike()
      real(8) :: Q(3,6)
      integer :: is
      do is = 1, 3
         call alloc_case(c, 4, 1, 1)
         c%gpos(:,1) = 0; c%gpos(:,2) = [0.0_ReKi, 0.0_ReKi, 1000.0_ReKi]
         c%gpos(:,3) = [300.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%gpos(:,4) = [300.0_ReKi, 0.0_ReKi, 1000.0_ReKi]
         call add_member(c, 1, [1, 2], 50.0d0, 50.0d0, 1.0d0, 1.0d0, 0.1d0, 0.1d0)
         call add_member(c, 2, [3, 4], 50.0d0, 50.0d0, 1.0d0, 1.0d0, 0.1d0, 0.1d0)
         call set_wind(c)
         Q(:,1) = [-120.0d0, 3.0d0, 100.0d0]; Q(:,2) = [140.0d0, 20.0d0, 200.0d0]; Q(:,3) = [-90.0d0, 0.0d0, 300.0d0]
         select case (is)
         case (1); Q(:,4) = [10.0d0, 5.0d0, 400.0d0]      ! inside member 1: GSClrnc stays HUGE
         case (2); Q(:,4) = [290.0d0, 5.0d0, 400.0d0]     ! inside member 2: GSClrnc = member 1's clearance
         case (3); Q(:,4) = [50.0d0, 0.0d0, 400.0d0]      ! clearance exactly 0 on member 1
         end select
         Q(:,5) = [-150.0d0, 0.0d0, 500.0d0]; Q(:,6) = [12.0d0, 0.0d0, 600.0d0]
         call set_points(c, Q, 2)
         c%potent = 1; c%shadow = 1
         write(c%name,'(a,i0)') 'l0_gs_strike_', is
         call run_case(c)
      end do
   end subroutine

   ! CheckGSInfl: colocated consecutive nodes in two members (both messages), and 1e-17 apart
   subroutine fixed_check()
      real(8), allocatable :: P(:,:)
      integer :: k
      call std_points(P)
      do k = 1, 2
         call std_member(c, 4)
         c%gpos(:,8) = [10.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%gpos(:,9) = [10.0_ReKi, 0.0_ReKi, 30.0_ReKi]
         c%gpos(:,10) = [20.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%gpos(:,11) = [20.0_ReKi, 0.0_ReKi, 0.0_ReKi]
         call add_member(c, 7, [8, 9, 9], 1.0d0, 1.0d0, 1.0d0, 1.0d0, 0.1d0, 0.1d0)
         call add_member(c, 9, [10, 11], 1.0d0, 1.0d0, 1.0d0, 1.0d0, 0.1d0, 0.1d0)
         if (k == 2) c%gpos(:,11) = [20.0_ReKi, 0.0_ReKi, 1e-17_ReKi]
         call set_wind(c); call set_points(c, P, 2)
         c%potent = 1; c%shadow = 2
         write(c%name,'(a,i0)') 'l0_gs_check_', k
         call run_case(c)
      end do
   end subroutine

   ! r_GSBlade is the LAST on-element element's (:6992), the diameter the nearest one's (as tower #24)
   subroutine fixed_rlast()
      real(8) :: Q(3,40)
      integer :: i
      call alloc_case(c, 3, 1, 1)
      c%gpos(:,1) = 0; c%gpos(:,2) = [0.0_ReKi, 0.0_ReKi, 20.0_ReKi]; c%gpos(:,3) = [12.0_ReKi, 0.0_ReKi, 36.0_ReKi]
      call add_member(c, 3, [1, 2, 3], 2.0d0, 0.6d0, 1.0d0, 0.5d0, 0.1d0, 0.3d0)
      call set_wind(c)
      do i = 1, 40
         Q(:,i) = [-3.0d0 - 0.4d0*i, 0.3d0*mod(i,7), 12.0d0 + 0.5d0*i]
      end do
      call set_points(c, Q, 2)
      c%potent = 1; c%shadow = 1; c%name = 'l0_gs_rlast'
      call run_case(c)
   end subroutine

   ! #25: first minimum in both searches: two mirrored elements at exactly equal distance (both orders), two end
   ! nodes at exactly equal distance
   subroutine fixed_tie()
      real(8) :: Q(3,4)
      integer :: o
      do o = 1, 3
         call alloc_case(c, 3, 1, 1)
         c%gpos(:,1) = [-8.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%gpos(:,2) = [0.0_ReKi, 0.0_ReKi, 8.0_ReKi]
         c%gpos(:,3) = [8.0_ReKi, 0.0_ReKi, 0.0_ReKi]
         select case (o)
         case (1); call add_member(c, 1, [1, 2, 3], 1.0d0, 0.5d0, 1.0d0, 0.6d0, 0.1d0, 0.3d0)
         case (2); call add_member(c, 1, [3, 2, 1], 1.0d0, 0.5d0, 1.0d0, 0.6d0, 0.1d0, 0.3d0)
         case (3)   ! V opening upwards; points above it, off both elements, equidistant from nodes 1 and 3
            c%gpos(:,1) = [-8.0_ReKi, 0.0_ReKi, 8.0_ReKi]; c%gpos(:,2) = 0; c%gpos(:,3) = [8.0_ReKi, 0.0_ReKi, 8.0_ReKi]
            call add_member(c, 1, [1, 2, 3], 1.0d0, 0.5d0, 1.0d0, 0.6d0, 0.1d0, 0.3d0)
         end select
         call set_wind(c)
         c%ginfl(:,1) = [3.0_ReKi, 7.0_ReKi, 0.0_ReKi]
         if (o < 3) then   ! below the vertex: on both elements at exactly equal distance
            Q(:,1) = [0.0d0, 0.0d0, 2.0d0]; Q(:,2) = [0.0d0, 3.0d0, 1.0d0]; Q(:,3) = [0.0d0, -4.0d0, 6.0d0]
            Q(:,4) = [0.0d0, 6.0d0, -1.0d0]
         else
            Q(:,1) = [0.0d0, 0.0d0, 30.0d0]; Q(:,2) = [0.0d0, 3.0d0, 26.0d0]; Q(:,3) = [0.0d0, -4.0d0, 40.0d0]
            Q(:,4) = [0.0d0, 9.0d0, 23.0d0]
         end if
         call set_points(c, Q, 1)
         c%potent = 2; c%shadow = 1
         write(c%name,'(a,i0)') 'l0_gs_tie_order', o
         call run_case(c)
      end do
   end subroutine

   ! the |v|^6 blend and the root-sum-square: an X junction (4 members, one shared node), two parallel members,
   ! a member whose influence is zero (|zbar| >= 1); all potent/shadow pairs with both on
   subroutine fixed_blend()
      real(8) :: Q(3,90)
      integer :: i, ip, is
      do ip = 1, 2
         do is = 1, 2
            call alloc_case(c, 30, 1, 1)
            c%gpos(:,1) = [0.0_ReKi, 0.0_ReKi, 30.0_ReKi]           ! the junction
            c%gpos(:,2) = [0.0_ReKi, -20.0_ReKi, 10.0_ReKi]; c%gpos(:,3) = [0.0_ReKi, 20.0_ReKi, 10.0_ReKi]
            c%gpos(:,4) = [0.0_ReKi, -20.0_ReKi, 50.0_ReKi]; c%gpos(:,5) = [3.0_ReKi, 20.0_ReKi, 50.0_ReKi]
            call line_member(c, 21, 2, 1, 5, 3, 1.0d0, 0.8d0)
            call line_member(c, 22, 1, 3, 7, 3, 0.8d0, 1.0d0)
            call line_member(c, 23, 4, 1, 9, 2, 1.2d0, 0.8d0)
            call line_member(c, 24, 1, 5, 10, 4, 0.8d0, 0.5d0)
            c%gpos(:,14) = [10.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%gpos(:,15) = [10.0_ReKi, 0.0_ReKi, 60.0_ReKi]
            c%gpos(:,16) = [14.0_ReKi, 0.0_ReKi, 0.0_ReKi]; c%gpos(:,17) = [14.0_ReKi, 0.0_ReKi, 60.0_ReKi]
            call line_member(c, 25, 14, 15, 17, 3, 1.0d0, 1.0d0)
            call line_member(c, 26, 16, 17, 19, 3, 1.0d0, 1.0d0)
            c%gpos(:,22) = [-30.0_ReKi, 0.0_ReKi, 200.0_ReKi]; c%gpos(:,23) = [-30.0_ReKi, 0.0_ReKi, 220.0_ReKi]
            call add_member(c, 27, [22, 23], 1.0d0, 1.0d0, 1.0d0, 1.0d0, 0.1d0, 0.1d0)
            call set_wind(c)
            c%gdisp(1,:) = 0.013_R8Ki; c%gvel(2,:) = 0.21_ReKi
            do i = 1, 90
               Q(:,i) = [-6.0d0 + 0.25d0*i, -15.0d0 + 0.33d0*mod(7*i, 90), 5.0d0 + 0.5d0*mod(11*i, 97)]
            end do
            call set_points(c, Q, 3)
            c%potent = ip; c%shadow = is
            write(c%name,'(a,i0,a,i0)') 'l0_gs_blend_p', ip, 's', is
            call run_case(c)
         end do
      end do
   end subroutine

   ! ADGS_CalcOutput: shared nodes (accumulation order), a zero-length element (dl == 0 cycle), GSAero none
   subroutine fixed_load()
      real(8) :: Q(3,2)
      integer :: k
      Q(:,1) = [100.0d0, 0.0d0, 0.0d0]; Q(:,2) = [-100.0d0, 5.0d0, 0.0d0]
      do k = 1, 2
         call alloc_case(c, 9, 1, 1)
         c%gpos(:,1) = [0.0_ReKi, 0.0_ReKi, 30.0_ReKi]
         c%gpos(:,2) = [0.0_ReKi, -20.0_ReKi, 10.0_ReKi]; c%gpos(:,3) = [0.0_ReKi, 20.0_ReKi, 10.0_ReKi]
         c%gpos(:,4) = [5.0_ReKi, 0.0_ReKi, 0.0_ReKi]
         call line_member(c, 1, 2, 1, 4, 3, 1.0d0, 0.8d0)
         call line_member(c, 2, 1, 3, 6, 3, 0.8d0, 1.0d0)
         c%gpos(:,9) = c%gpos(:,1)
         call add_member(c, 3, [1, 9, 4], 0.7d0, 0.6d0, 1.1d0, 0.9d0, 0.1d0, 0.1d0)   ! a zero-length element
         call set_wind(c)
         c%gdisp(3,:) = 0.0031_R8Ki; c%gvel(1,:) = -0.4_ReKi
         c%pg%GSAero = merge(GSAero_noVIV, GSAero_none, k == 1); c%pg%Density = 1025.0_ReKi
         call set_points(c, Q, 1)
         c%potent = 1; c%shadow = 1
         write(c%name,'(a,i0)') 'l0_gs_load_', k
         call run_case(c)
      end do
   end subroutine

   ! A6 (two instances interleaved), A7 (content check: in-place R change at the same key, member order changed
   ! at the same key, a copy at a new key, a freed key reused), P6 (no allocation after the first call)
   subroutine fixed_handles()
      type(RotParameterType) :: pa
      type(GSParameterType) :: ga, gb
      type(RotInputType) :: ua, ub
      type(ElemInflowType) :: ia, ib
      type(RotMiscVarType) :: ma, mb
      type(RotOutputType) :: ya, yb
      type(CaseT) :: ca, cb
      real(8), allocatable :: P(:,:)
      integer :: it, v
      integer(c_long_long) :: na0, nr, nc, nd, na
      logical :: ok, hpath
      if (.not. want('l0_gs_handles')) return
      ncase = ncase + 1; ok = .true.
      call std_points(P)
      call std_member(ca, 0); call set_points(ca, P, 3); ca%potent = 1; ca%shadow = 1; ca%pg%GSAero = 1
      call std_member(cb, 3)
      cb%gpos(:,8) = [9.0_ReKi, 1.0_ReKi, 0.0_ReKi]; cb%gpos(:,10) = [9.0_ReKi, 1.0_ReKi, 50.0_ReKi]
      call line_member(cb, 12, 8, 10, 8, 2, 0.7d0, 0.7d0); call set_wind(cb)
      call set_points(cb, P(:,1:50), 2); cb%potent = 2; cb%shadow = 2; cb%pg%GSAero = 1
      do v = 1, NV
         call ofk_gs_set_variant(int(VMODE(v), c_int), VPAR(v), VNMIN(v))
         hpath = VPAR(v) == 0_c_long_long .or. VNMIN(v) > 0_c_long_long
         call build(ca, pa, ga, ua, ia, ma, ya)
         call build(cb, pa, gb, ub, ib, mb, yb)
         call ofk_gs_free(ga); call ofk_gs_free(gb)
         do it = 1, 6
            call one(ca, ga, ua, ia, ma, ya)
            call one(cb, gb, ub, ib, mb, yb)
            if (it == 1 .and. hpath) then
               if (ofk_gs_stats(ga, int(ReKi, c_int), na0, nr, nc, nd) /= 0) ok = .false.
            end if
            if (it == 3) then   ! A7: in-place change at the same key, then member order changed
               ga%Members(1)%R(2) = ga%Members(1)%R(2) * 1.5_ReKi
               ca%pg%Members(1)%R(2) = ga%Members(1)%R(2)
            end if
            if (it == 4) then
               gb%Members = gb%Members(2:1:-1); cb%pg%Members = gb%Members
            end if
         end do
         ! GPU-host fix: serial GSInfl calls and every ADGS_CalcOutput call take no handle (and do not start Kokkos);
         ! only the parallel_for and device variants use the handle, and only GSInfl calls are counted there
         if (hpath) then
            if (ofk_gs_stats(ga, int(ReKi, c_int), na, nr, nc, nd) /= 0) ok = .false.
            if (nr /= 2 .or. nc /= 6) then
               ok = .false.; write(*,'(a,a,2i6)') '  handles: refresh/calls ', trim(VNAME(v)), nr, nc
            end if
            if (na /= na0 .and. it > 1) then   ! P6: allocations only on the first call (refresh with same sizes)
               ok = .false.; write(*,'(a,a,2i6)') '  handles: allocations grew ', trim(VNAME(v)), na0, na
            end if
            if ((VNMIN(v) > 0) .neqv. (nd > 0)) ok = .false.
         else if (ofk_gs_stats(ga, int(ReKi, c_int), na, nr, nc, nd) == 0 .or. &
                  ofk_gs_stats(gb, int(ReKi, c_int), na, nr, nc, nd) == 0) then
            ok = .false.; write(*,'(a,a)') '  handles: serial variant created a handle ', trim(VNAME(v))
         end if
         call ofk_gs_free(ga)                             ! freed key reused with other content
         call one(cb, ga, ub, ib, mb, yb)
         ca%pg%Members(1)%R(2) = ca%pg%Members(1)%R(2) / 1.5_ReKi
         cb%pg%Members = cb%pg%Members(2:1:-1)
         call destroy(ua, ya); call destroy(ub, yb)
      end do
      call ofk_gs_set_variant(-1_c_int, -1_c_long_long, -1_c_long_long)
      if (.not. ok) nfail = nfail + 1
      write(*,'(a,l1)') 'case l0_gs_handles (A6/A7/P6): pass = ', ok
   contains
      subroutine one(cc, g, u, gi, m, y)   ! port vs oracle on this instance, GSInfl and loads
         type(CaseT), intent(in) :: cc
         type(GSParameterType), intent(inout) :: g
         type(RotInputType), intent(inout) :: u
         type(ElemInflowType), intent(inout) :: gi
         type(RotMiscVarType), intent(inout) :: m
         type(RotOutputType), intent(inout) :: y
         type(RotMiscVarType) :: mr
         real(ReKi), allocatable :: fr(:,:)
         integer(IntKi) :: e1, e2
         character(ErrMsgLen) :: s1, s2
         pa%NumBlades = cc%nBl; pa%NumBlNds = cc%nNd; pa%hasGSMod = .true.
         pa%GSPotent = cc%potent; pa%GSShadow = cc%shadow
         mr%DisturbedInflow = cc%m0; mr%GSClrnc = cc%c0
         m%DisturbedInflow = cc%m0; m%GSClrnc = cc%c0
         call GSInfl_ref(pa, g, u, gi, mr, e1, s1)
         call GSInfl_ofk(pa, g, u, gi, m, e2, s2)
         if (.not. same(size(m%DisturbedInflow), m%DisturbedInflow, mr%DisturbedInflow) .or. &
             .not. same(size(m%GSClrnc), m%GSClrnc, mr%GSClrnc) .or. e1 /= e2) then
            ok = .false.; write(*,'(a,a)') '  handles: GSInfl differs, variant ', trim(VNAME(v))
         end if
         call ADGS_CalcOutput_ref(g, u, gi, mr, y, e1, s1)
         fr = y%GSLoad%Force
         call ADGS_CalcOutput_ofk(g, u, gi, m, y, e2, s2)
         if (ndiff(size(fr), fr, y%GSLoad%Force) /= 0 .or. e1 /= e2) then
            ok = .false.; write(*,'(a,a)') '  handles: loads differ, variant ', trim(VNAME(v))
         end if
      end subroutine
      logical function same(n, a, b)   ! bitwise; on the device path with OFK_L0_RTOL > 0 (CUDA): the declared bound
         integer, intent(in) :: n
         real(ReKi), intent(in) :: a(n), b(n)
         if (VNMIN(v) > 0 .and. rtol > 0) then
            same = relerr(n, a, b) <= rtol
         else
            same = ndiff(n, a, b) == 0
         end if
      end function
   end subroutine

   ! ================================================================= random cases
   subroutine random_case(c, ic)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: ic
      integer :: nMem, im, ne, a, b, nG, i, k, j, nPts
      real(8) :: pa(3), dir(3), L, r1, r2, lo(3), hi(3)
      real(8), allocatable :: P(:,:)
      nMem = irand(1, 5)
      if (rnd() < 0.03d0) nMem = 0
      call alloc_case(c, 2 + 5*9, 1, 1)
      write(c%name,'(a,i0)') 'random_', ic
      nG = 1
      c%gpos(:,1) = real([urand(-5d0,5d0), urand(-5d0,5d0), urand(0d0,10d0)], ReKi)
      do im = 1, nMem
         ne = irand(1, 8)
         if (rnd() < 0.5d0) then
            a = irand(1, nG)                         ! start at an existing node (joint shared with a member)
         else
            nG = nG + 1; a = nG
            c%gpos(:,a) = real([urand(-30d0,30d0), urand(-30d0,30d0), urand(0d0,60d0)], ReKi)
         end if
         pa = real(c%gpos(:,a), 8)
         dir = [urand(-1d0,1d0), urand(-1d0,1d0), urand(-1d0,1d0) + merge(3d0, 0d0, rnd() < 0.5d0)]
         dir = dir / sqrt(sum(dir**2))
         L = urand(5d0, 40d0)
         nG = nG + 1; b = nG
         c%gpos(:,b) = real(pa + L*dir, ReKi)
         r1 = urand(0.3d0, 4d0); r2 = merge(r1, urand(0.3d0, 4d0), rnd() < 0.3d0)
         call line_member(c, 100 + im, a, b, nG, ne, r1, r2)
         nG = nG + ne - 1
         do j = 1, ne + 1
            c%pg%Members(im)%Cd(j) = real(urand(0.3d0, 1.5d0), ReKi)
            c%pg%Members(im)%TI(j) = real(urand(0.05d0, 0.3d0), ReKi)
         end do
         if (rnd() < 0.15d0) c%pg%Members(im)%NodeIndx = c%pg%Members(im)%NodeIndx(ne+1:1:-1)
      end do
      ! keep the nodes in use (nG) only
      c%nG = nG
      c%gpos = c%gpos(:,1:nG)
      deallocate(c%gvel, c%ginfl, c%f0, c%gdisp)
      allocate(c%gvel(3,nG), c%ginfl(3,nG), c%f0(3,nG), c%gdisp(3,nG))
      do i = 1, nG
         c%gdisp(:,i) = [urand(-0.5d0,0.5d0), urand(-0.5d0,0.5d0), urand(-0.2d0,0.2d0)]
         c%gvel(:,i) = real([urand(-1d0,1d0), urand(-1d0,1d0), urand(-0.3d0,0.3d0)], ReKi)
         c%ginfl(:,i) = real([urand(6d0,12d0), urand(-2d0,2d0), urand(-1d0,1d0)], ReKi)
         if (rnd() < 0.04d0) c%ginfl(:,i) = c%gvel(:,i)                ! zero relative wind
         if (rnd() < 0.04d0) c%ginfl(:,i) = c%gvel(:,i) + real([0d0, 0d0, urand(1d0,5d0)], ReKi)
         c%f0(:,i) = real([urand(-3d0,3d0), urand(-3d0,3d0), urand(-3d0,3d0)], ReKi)
      end do
      c%potent = irand(0, 2); c%shadow = irand(0, 2)
      c%hasGS = rnd() < 0.95d0
      c%pg%GSAero = merge(GSAero_noVIV, GSAero_none, rnd() < 0.7d0)
      c%pg%Density = real(merge(1.225d0, 1025.0d0, rnd() < 0.5d0), ReKi)
      ! points: in the bounding box of the structure, enlarged
      lo = minval(real(c%gpos, 8), dim=2) - 25d0; hi = maxval(real(c%gpos, 8), dim=2) + 25d0
      k = irand(1, 3); nPts = k * irand(1, 20)
      allocate(P(3, nPts))
      do i = 1, nPts
         P(:,i) = [urand(lo(1),hi(1)), urand(lo(2),hi(2)), urand(lo(3),hi(3))]
         if (rnd() < 0.1d0 .and. nG > 1) P(:,i) = real(c%gpos(:, irand(1,nG)), 8) + &
                  [urand(-6d0,6d0), urand(-6d0,6d0), urand(-6d0,6d0)]
      end do
      call set_points(c, P, k)
      do k = 1, c%nBl
         do j = 1, c%nNd
            c%bdisp(:,j,k) = [urand(-0.3d0,0.3d0), urand(-0.3d0,0.3d0), urand(-0.3d0,0.3d0)]
            c%m0(:,j,k) = real([urand(5d0,12d0), urand(-2d0,2d0), urand(-1d0,1d0)], ReKi)
         end do
      end do
   end subroutine

   ! ================================================================= timing (OFK_L0_PERF=1)
   ! GSInfl at the r-test sizes (ad_5MW_GSPotent: 1 member, 12 elements, 3 x 19 nodes, GSPotent 1;
   ! ad_AWT_GSShadow: 1 member, 10 elements, 2 x 12 nodes, GSShadow 1) and larger structures / point sets
   ! (4 members x 10 elements; 57 .. 30000 points), pin vs kernel serial / parallel_for / default; loads too.
   subroutine perf_main()
      real(8), allocatable :: P(:,:)
      integer :: icase, nm, ne, np, nbl, ip, isd, i
      character(16) :: tag
      write(*,'(a,i0)') 'perf: host threads (OMP_NUM_THREADS) ReKi ', ReKi
      do icase = 1, 8
         select case (icase)
         case (1); tag = '5MW'; nm = 1; ne = 12; np = 57; nbl = 3; ip = 1; isd = 0
         case (2); tag = 'AWT'; nm = 1; ne = 10; np = 24; nbl = 2; ip = 0; isd = 1
         case (3); tag = 'm4'; nm = 4; ne = 10; np = 57; nbl = 3; ip = 1; isd = 1
         case (4); tag = 'm4'; nm = 4; ne = 10; np = 300; nbl = 3; ip = 1; isd = 1
         case (5); tag = 'm4'; nm = 4; ne = 10; np = 3000; nbl = 3; ip = 1; isd = 1
         case (6); tag = 'm4'; nm = 4; ne = 10; np = 30000; nbl = 3; ip = 1; isd = 1
         case (7); tag = '5MW'; nm = 1; ne = 12; np = 300; nbl = 3; ip = 1; isd = 0
         case (8); tag = '5MW'; nm = 1; ne = 12; np = 3000; nbl = 3; ip = 1; isd = 0
         end select
         call alloc_case(c, nm*(ne+1), 1, 1)
         do i = 1, nm      ! nm vertical members of height 87.6 side by side, nodes a .. a+ne
            c%gpos(:,(i-1)*(ne+1)+1) = real([20.0d0*(i-1), 3.0d0*(i-1), 0.0d0], ReKi)
            c%gpos(:,i*(ne+1)) = real([20.0d0*(i-1), 3.0d0*(i-1), 87.6d0], ReKi)
            call line_member(c, i, (i-1)*(ne+1)+1, i*(ne+1), (i-1)*(ne+1)+1, ne, 3.0d0, 1.9d0)
         end do
         call set_wind(c)
         allocate(P(3,np))
         do i = 1, np
            ! upstream of every member (x <= -6, members at x >= 0 with R <= 3): no GS strike, so the pin runs
            ! every point (it returns at the first strike)
            P(:,i) = [-6.0d0 - 0.37d0*mod(i,29), 40.0d0*sin(0.11d0*i), 30.0d0 + 60.0d0*mod(i*0.618d0, 1.0d0)]
         end do
         call set_points(c, P, nbl)
         deallocate(P)
         c%potent = ip; c%shadow = isd; c%pg%GSAero = 1
         call perf_case(c, tag, nm, ne, np)
      end do
   end subroutine
   subroutine perf_case(c, tag, nm, ne, np)
      type(CaseT), intent(in) :: c
      character(*), intent(in) :: tag
      integer, intent(in) :: nm, ne, np
      type(RotParameterType) :: p
      type(GSParameterType) :: pg
      type(RotInputType) :: u
      type(ElemInflowType) :: gi
      type(RotMiscVarType) :: m
      type(RotOutputType) :: y
      real(8) :: t(6)
      integer(IntKi) :: es
      character(ErrMsgLen) :: em
      call build(c, p, pg, u, gi, m, y)
      call GSInfl_ref(p, pg, u, gi, m, es, em)
      if (es /= ErrID_None) write(*,'(a,a,i0,1x,a)') 'perf: WARNING pin GSInfl status ', tag, es, trim(em)
      t(1) = timeit(0)
      call ofk_gs_set_variant(0_c_int, BIG, 0_c_long_long);  t(2) = timeit(1)
      call ofk_gs_set_variant(0_c_int, 0_c_long_long, 0_c_long_long); t(3) = timeit(1)
      call ofk_gs_set_variant(-1_c_int, -1_c_long_long, -1_c_long_long); t(4) = timeit(1)
      t(5) = timeit(2)
      t(6) = timeit(3)
      write(*,'(a,a6,a,i2,a,i3,a,i6,6(a,f11.2))') 'perf ', tag, ' nMem ', nm, ' nElem ', ne, ' n ', np, &
         ' | GSInfl pin ', t(1), ' serial ', t(2), ' parfor ', t(3), ' default ', t(4), ' | load pin ', t(5), ' port ', t(6)
      call destroy(u, y)
   contains
      real(8) function timeit(what)   ! microseconds per call, best of 5 batches
         integer, intent(in) :: what
         integer :: rep, it, nit
         integer(8) :: c0, c1, cr
         real(8) :: best
         nit = max(3, min(2000, 200000 / max(np*nm*ne, 1)))
         best = huge(1.0d0)
         do rep = 1, 5
            call system_clock(c0, cr)
            do it = 1, nit
               select case (what)
               case (0); call GSInfl_ref(p, pg, u, gi, m, es, em)
               case (1); call GSInfl_ofk(p, pg, u, gi, m, es, em)
               case (2); call ADGS_CalcOutput_ref(pg, u, gi, m, y, es, em)
               case (3); call ADGS_CalcOutput_ofk(pg, u, gi, m, y, es, em)
               end select
            end do
            call system_clock(c1)
            best = min(best, real(c1 - c0, 8) / real(cr, 8) / nit * 1d6)
         end do
         timeit = best
      end function
   end subroutine
end module l0_gs_mod

program l0_gs
   use l0_gs_mod
   call l0_main()
end program l0_gs

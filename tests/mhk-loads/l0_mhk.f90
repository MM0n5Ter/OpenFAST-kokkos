! Unit mhk-loads, L0 (claim 1 + fast vs strict + device path): the pin's RotCalcBuoyantLoads and
! RotCalcAddedMassInertiaLoads (oracle AeroDyn_MHK_ref, extracted verbatim) against the shim blocks of mhk_shim_l0.f90
! over ofk_mhk_*. Each run builds the real ModMesh meshes and maps (as AD_Init does), calls buoyancy then added mass
! (RotCalcOutput's order), and compares every output bit for bit after each call: y%{Blade,Tower,Hub,Nacelle}Load,
! every m mesh and array (m starts at a stale value: overwrite checked; y starts nonzero: accumulate checked),
! ErrStat and ErrMsg.
!   OFK_L0_SEED (1), OFK_L0_CASES (300 random cases), OFK_L0_RTOL (0: device variants bitwise too; > 0: device
!   variants within RTOL relative to each array's max |value|, for CUDA), OFK_L0_DUMP (file: every port output, for
!   R7), OFK_L0_ONLY (run only the fixed case with this name), OFK_L0_SKIP (skip the case with this name), OFK_L0_INFO=1, OFK_L0_PERF=1 (timing).
module l0_mhk_mod
   use, intrinsic :: iso_c_binding, only: c_int, c_long_long
   use NWTC_Library
   use ad_mhk_types
   use AeroDyn_MHK_ref
   use mhk_shim_l0
   implicit none
   integer, parameter :: IK = merge(8, 4, ReKi == 8)
   integer, parameter :: NV = 4
   character(14), parameter :: VNAME(NV) = [character(14) :: 'strict-serial', 'fast-serial', 'strict-device', 'fast-device']
   integer, parameter :: VMODE(NV) = [0, 1, 0, 1]
   integer(c_long_long), parameter :: VNMIN(NV) = [0_c_long_long, 0_c_long_long, 1_c_long_long, 1_c_long_long]

   type :: CaseT
      character(48) :: name = ''
      integer :: nBl = 2, nNd = 4, nTw = 3, mhk = 1, twrAero = 1, xfer = 0   ! xfer 1/2: blade-1 / tower Transfer fails
      real(ReKi) :: msl = 0, wd = 50, rho = 1025, g = 9.80665_ReKi, volHub = 0, cenBx = 0, volNac = 0, nacCenB(3) = 0
      real(ReKi), allocatable :: bpos(:,:,:), bacc(:,:,:), bra(:,:,:), binf(:,:,:), bc(:,:,:), y0b(:,:,:,:)
      real(R8Ki), allocatable :: bdisp(:,:,:), bO(:,:,:,:)
      real(ReKi), allocatable :: tpos(:,:), tacc(:,:), tinf(:,:), tc(:,:), y0t(:,:,:)
      real(R8Ki), allocatable :: tdisp(:,:), tO(:,:,:)
      real(ReKi) :: hpos(3) = 0, npos(3) = 0, y0h(3,2) = 0, y0n(3,2) = 0
      real(R8Ki) :: hdisp(3) = 0, ndisp(3) = 0, hO(3,3) = 0, nO(3,3) = 0
      real(ReKi) :: mfill = 7.0_ReKi
   end type

   integer(8) :: rng
   integer :: seed, ncases, nfail, ncase, ndiff_total, nrefref, ic, iu, nseg, nserial_dev, nnanbits = 0
   integer :: segoff(129)
   character(16) :: segname(128)
   real(ReKi) :: rtol, worst_dev, gwd, gmsl
   logical :: info, dump, isdev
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
   write(*,'(a,i0,a,i0,a,es9.2,a,i0,a,i0)') 'l0_mhk: seed ', seed, ' random cases ', ncases, ' device rtol ', rtol, ' ReKi ', ReKi, &
        ' matmul_t_fma ', ofk_matmul_t_fma()
   nfail = 0; ncase = 0; ndiff_total = 0; nrefref = 0; worst_dev = 0; nserial_dev = 0
   call fixed_cases()
   if (len_trim(only) == 0) then
      do ic = 1, ncases
         rng = int(seed, 8) * 1000003_8 + int(ic, 8)
         call random_case(c, ic)
         call run_case(c)
      end do
   end if
   if (dump) close(iu)
   write(*,'(a,i0,a,i0,a,i0,a,i0,a,es10.3,a,i0,a,i0)') 'l0_mhk: cases ', ncase, ', failed ', nfail, ', differing values ', &
        ndiff_total, ', ref-vs-ref differences ', nrefref, ', worst device rel. error ', worst_dev, &
        ', serial variants that used the device path ', nserial_dev, ', NaN-vs-NaN with other bits ', nnanbits
   if (nfail == 0 .and. nrefref == 0 .and. nserial_dev == 0) then
      write(*,'(a)') 'l0_mhk: PASS (claim 1: every host variant bitwise vs the pin; device variants ' // &
                     merge('bitwise        ', 'within RTOL    ', rtol <= 0) // ')'
   else
      write(*,'(a)') 'l0_mhk: FAIL'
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
   real(ReKi) function ur(a, b)
      real(8), intent(in) :: a, b
      ur = real(urand(a, b), ReKi)
   end function
   integer function irand(a, b)
      integer, intent(in) :: a, b
      irand = min(b, a + int((b - a + 1) * rnd()))
   end function
   logical function want(name)
      character(*), intent(in) :: name
      character(64) :: skip
      call get_environment_variable('OFK_L0_SKIP', skip)
      want = (len_trim(only) == 0 .or. trim(only) == trim(name)) .and. trim(skip) /= trim(name)
   end function
   integer function ndiff(n, a, b)
      integer, intent(in) :: n
      real(ReKi), intent(in) :: a(n), b(n)
      integer :: i
      ndiff = 0
      do i = 1, n
         if (transfer(a(i), 0_IK) == transfer(b(i), 0_IK)) cycle
         if (a(i) /= a(i) .and. b(i) /= b(i)) then   ! both NaN, different sign/payload: counted, not a failure
            nnanbits = nnanbits + 1; cycle
         end if
         ndiff = ndiff + 1
      end do
   end function
   real(ReKi) function relerr(n, a, b)  ! max |a-b| / max |b| (NaN/Inf: 0 if the same bits, else huge)
      integer, intent(in) :: n
      real(ReKi), intent(in) :: a(n), b(n)
      real(ReKi) :: mx
      integer :: i
      relerr = 0; mx = 0
      do i = 1, n
         if (abs(b(i)) <= huge(mx)) mx = max(mx, abs(b(i)))
      end do
      do i = 1, n
         if (transfer(a(i), 0_IK) == transfer(b(i), 0_IK)) cycle
         if (.not. (abs(a(i) - b(i)) <= huge(mx))) then
            relerr = huge(mx); return
         end if
         relerr = max(relerr, abs(a(i) - b(i)) / max(mx, tiny(mx)))
      end do
   end function
   real(ReKi) function ieee_inf()
      ieee_inf = huge(1.0_ReKi); ieee_inf = ieee_inf * 4
   end function
   real(ReKi) function ieee_nan()
      real(ReKi) :: z
      z = ieee_inf(); ieee_nan = z - z
   end function
   function dcm(a, b, g) result(O)       ! Rx(g) Ry(b) Rz(a), double
      real(8), intent(in) :: a, b, g
      real(R8Ki) :: O(3,3), X(3,3), Y(3,3), Z(3,3)
      Z = reshape([cos(a), -sin(a), 0d0, sin(a), cos(a), 0d0, 0d0, 0d0, 1d0], [3,3])
      Y = reshape([cos(b), 0d0, sin(b), 0d0, 1d0, 0d0, -sin(b), 0d0, cos(b)], [3,3])
      X = reshape([1d0, 0d0, 0d0, 0d0, cos(g), -sin(g), 0d0, sin(g), cos(g)], [3,3])
      O = matmul(X, matmul(Y, Z))
   end function
   function rdcm(s) result(O)
      real(8), intent(in) :: s
      real(R8Ki) :: O(3,3)
      O = dcm(urand(-s, s), urand(-s/2, s/2), urand(-s, s))
   end function
   subroutine chk(es, em, what)
      integer(IntKi), intent(in) :: es
      character(*), intent(in) :: em, what
      if (es >= AbortErrLev) then
         write(*,'(a)') 'l0_mhk: setup error in '//what//': '//trim(em)
         stop 2
      end if
   end subroutine

   ! ================================================================= case generation
   subroutine alloc_case(c, nBl, nNd, nTw)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: nBl, nNd, nTw
      c%nBl = nBl; c%nNd = nNd; c%nTw = nTw
      if (allocated(c%bpos)) deallocate(c%bpos, c%bacc, c%bra, c%binf, c%bc, c%y0b, c%bdisp, c%bO, &
                                        c%tpos, c%tacc, c%tinf, c%tc, c%y0t, c%tdisp, c%tO)
      allocate(c%bpos(3,nNd,nBl), c%bacc(3,nNd,nBl), c%bra(3,nNd,nBl), c%binf(3,nNd,nBl), c%bc(nNd,nBl,11), &
               c%y0b(3,nNd,nBl,2), c%bdisp(3,nNd,nBl), c%bO(3,3,nNd,nBl))
      allocate(c%tpos(3,nTw), c%tacc(3,nTw), c%tinf(3,nTw), c%tc(nTw,6), c%y0t(3,nTw,2), c%tdisp(3,nTw), c%tO(3,3,nTw))
   end subroutine

   ! A valid MHK rotor below the free surface (gmsl) and above the seabed (-gwd): RM1-like dimensions, random values.
   ! bc(:,:,1..11) = BlCenBn BlCenBt BlTaper BlRad BlDL BlAxCent BlIN BlIT BlAN BlAT BlAM; tc(:,1..6) = TwrTaper
   ! TwrRad TwrDL TwrAxCent TwrIT TwrAT.
   subroutine gen_case(c, name, nBl, nNd, nTw, mhk)
      type(CaseT), intent(inout) :: c
      character(*), intent(in) :: name
      integer, intent(in) :: nBl, nNd, nTw, mhk
      real(8) :: H(3), az, r, zb, zt
      integer :: j, k
      call alloc_case(c, nBl, nNd, nTw)
      c%name = name; c%mhk = mhk; c%twrAero = 1; c%xfer = 0
      c%msl = real(gmsl, ReKi); c%wd = real(gwd, ReKi); c%rho = 1025.0_ReKi; c%g = 9.80665_ReKi
      c%volHub = 7.2_ReKi; c%cenBx = 0.2222_ReKi; c%volNac = 38.6_ReKi; c%nacCenB = [0.43_ReKi, 0.0_ReKi, 0.0_ReKi]
      H = [urand(-0.3d0, 0.3d0), urand(-0.3d0, 0.3d0), real(gmsl, 8) - 25d0 + urand(-1d0, 1d0)]
      do k = 1, nBl
         az = 6.283185307179586d0 * (k - 1) / nBl + urand(-0.1d0, 0.1d0)
         do j = 1, nNd
            r = 0.8d0 + 9.2d0 * (j - 1) / max(nNd - 1, 1)
            c%bpos(:,j,k) = real(H + [urand(-0.2d0, 0.2d0), r*cos(az), r*sin(az)], ReKi)
            c%bdisp(:,j,k) = [urand(-0.3d0, 0.3d0), urand(-0.3d0, 0.3d0), urand(-0.3d0, 0.3d0)]
            c%bO(:,:,j,k) = rdcm(3.0d0)
            c%bacc(:,j,k) = [ur(-5d0, 5d0), ur(-5d0, 5d0), ur(-5d0, 5d0)]
            c%bra(:,j,k) = [ur(-3d0, 3d0), ur(-3d0, 3d0), ur(-3d0, 3d0)]
            c%binf(:,j,k) = [ur(-2d0, 2d0), ur(-2d0, 2d0), ur(-2d0, 2d0)]
            c%bc(j,k,:) = [ur(-0.1d0, 0.1d0), ur(-0.1d0, 0.1d0), ur(-0.05d0, 0.05d0), ur(0.05d0, 0.6d0), &
                           ur(0.1d0, 0.5d0), ur(0.3d0, 0.7d0), ur(0d0, 800d0), ur(0d0, 800d0), ur(0d0, 800d0), &
                           ur(0d0, 800d0), ur(-50d0, 50d0)]
            c%y0b(:,j,k,1) = [ur(-1d3, 1d3), ur(-1d3, 1d3), ur(-1d3, 1d3)]
            c%y0b(:,j,k,2) = [ur(-1d3, 1d3), ur(-1d3, 1d3), ur(-1d3, 1d3)]
         end do
      end do
      zb = -real(gwd, 8); if (mhk == 2) zb = zb + 10d0
      zt = H(3) - 3d0
      do j = 1, nTw
         c%tpos(:,j) = real([urand(-0.05d0, 0.05d0), urand(-0.05d0, 0.05d0), zb + (zt - zb) * (j - 1) / max(nTw - 1, 1)], ReKi)
         c%tdisp(:,j) = [urand(-0.05d0, 0.05d0), urand(-0.05d0, 0.05d0), urand(-0.05d0, 0.05d0)]
         c%tO(:,:,j) = rdcm(0.1d0)
         c%tacc(:,j) = [ur(-2d0, 2d0), ur(-2d0, 2d0), ur(-2d0, 2d0)]
         c%tinf(:,j) = [ur(-1d0, 1d0), ur(-1d0, 1d0), ur(-1d0, 1d0)]
         c%tc(j,:) = [ur(-0.02d0, 0d0), ur(0.5d0, 1.5d0), real((zt - zb) / max(nTw - 1, 1), ReKi), ur(0.3d0, 0.7d0), &
                      ur(0d0, 3d3), ur(0d0, 3d3)]
         c%y0t(:,j,1) = [ur(-1d3, 1d3), ur(-1d3, 1d3), ur(-1d3, 1d3)]
         c%y0t(:,j,2) = [ur(-1d3, 1d3), ur(-1d3, 1d3), ur(-1d3, 1d3)]
      end do
      c%hpos = real(H + [-0.5d0, 0d0, 0d0], ReKi); c%hdisp = [urand(-0.1d0, 0.1d0), urand(-0.1d0, 0.1d0), urand(-0.1d0, 0.1d0)]
      c%hO = rdcm(3.0d0)
      c%npos = real([0d0, 0d0, zt + 1.5d0], ReKi); c%ndisp = [urand(-0.1d0, 0.1d0), urand(-0.1d0, 0.1d0), urand(-0.1d0, 0.1d0)]
      c%nO = rdcm(0.5d0)
      c%y0h = reshape([(ur(-1d3, 1d3), j = 1, 6)], [3,2])
      c%y0n = reshape([(ur(-1d3, 1d3), j = 1, 6)], [3,2])
      c%mfill = 7.0_ReKi
   end subroutine

   subroutine random_case(c, ic)
      type(CaseT), intent(inout) :: c
      integer, intent(in) :: ic
      character(48) :: nm
      integer :: sel, k, j
      gwd = 50; gmsl = 0
      if (rnd() < 0.3d0) gmsl = ur(-3d0, 3d0)
      if (rnd() < 0.2d0) gwd = ur(20d0, 60d0)
      sel = mod(ic, 5)
      write(nm, '(a,i0)') 'random_', ic
      if (sel <= 1) then
         call gen_case(c, nm, 2, 32, 13, 1)                              ! MHK_RM1_Fixed sizes
      else if (sel <= 3) then
         call gen_case(c, nm, 2, 32, 4, 2)                               ! MHK_RM1_Floating sizes
         c%volHub = 0.01_ReKi; c%cenBx = 0; c%volNac = 0; c%nacCenB = 0
      else
         call gen_case(c, nm, irand(1, 3), irand(2, 40), merge(0, irand(2, 15), rnd() < 0.15d0), irand(1, 2))
      end if
      if (rnd() < 0.5d0) c%twrAero = 0
      if (rnd() < 0.15d0) c%volHub = 0
      if (rnd() < 0.25d0) c%volNac = 0
      if (rnd() < 0.3d0) c%volNac = ur(1d0, 50d0)
      if (rnd() < 0.3d0) c%nacCenB = [ur(-1d0, 1d0), ur(-1d0, 1d0), ur(-1d0, 1d0)]
      if (rnd() < 0.05d0) c%xfer = irand(1, 2)
      if (c%nTw == 0 .and. c%xfer == 2) c%xfer = 0
      if (rnd() < 0.08d0) then                                           ! a body out of the water
         select case (irand(1, 4))
         case (1)
            k = irand(1, c%nBl); j = irand(1, c%nNd)
            c%bpos(3,j,k) = c%msl + merge(ur(0d0, 2d0), -c%wd - c%msl - ur(0d0, 2d0), rnd() < 0.5d0)
         case (2)
            if (c%nTw > 0) then
               j = irand(1, c%nTw); c%tpos(3,j) = c%msl + ur(0d0, 2d0)
            end if
         case (3)
            c%hpos(3) = c%msl + ur(0d0, 2d0)
         case (4)
            c%npos(3) = -c%wd - ur(0d0, 2d0)
         end select
      end if
   end subroutine

   ! ================================================================= build the AeroDyn data of one run (as AD_Init)
   subroutine build(c, p, u, m, y, ri)
      type(CaseT), intent(in) :: c
      type(RotParameterType), intent(inout) :: p
      type(RotInputType), intent(inout) :: u
      type(RotMiscVarType), intent(inout) :: m
      type(RotOutputType), intent(inout) :: y
      type(RotInflowType), intent(inout) :: ri
      integer(IntKi) :: es, j, k
      character(ErrMsgLen) :: em
      p%NumBlades = c%nBl; p%NumBlNds = c%nNd; p%NumTwrNds = c%nTw; p%MHK = c%mhk; p%TwrAero = c%twrAero
      p%AirDens = c%rho; p%Gravity = c%g; p%WtrDpth = c%wd; p%MSL2SWL = c%msl
      p%VolHub = c%volHub; p%HubCenBx = c%cenBx; p%VolNac = c%volNac; p%NacCenB = c%nacCenB
      p%BlCenBn = c%bc(:,:,1); p%BlCenBt = c%bc(:,:,2); p%BlTaper = c%bc(:,:,3); p%BlRad = c%bc(:,:,4)
      p%BlDL = c%bc(:,:,5); p%BlAxCent = c%bc(:,:,6); p%BlIN = c%bc(:,:,7); p%BlIT = c%bc(:,:,8)
      p%BlAN = c%bc(:,:,9); p%BlAT = c%bc(:,:,10); p%BlAM = c%bc(:,:,11)
      p%TwrTaper = c%tc(:,1); p%TwrRad = c%tc(:,2); p%TwrDL = c%tc(:,3); p%TwrAxCent = c%tc(:,4)
      p%TwrIT = c%tc(:,5); p%TwrAT = c%tc(:,6)
      allocate(u%BladeMotion(c%nBl), y%BladeLoad(c%nBl), m%BladeBuoyLoadPoint(c%nBl), m%BladeBuoyLoad(c%nBl), &
               m%B_P_2_B_L(c%nBl), ri%Blade(c%nBl))
      do k = 1, c%nBl
         call MeshCreate(BlankMesh=u%BladeMotion(k), IOS=COMPONENT_INPUT, Nnodes=c%nNd, ErrStat=es, ErrMess=em, &
                         Orientation=.true., TranslationDisp=.true., TranslationAcc=.true., RotationAcc=.true.)
         call chk(es, em, 'BladeMotion')
         call line_mesh(u%BladeMotion(k), c%bpos(:,:,k), c%nNd, 'BladeMotion')
         u%BladeMotion(k)%Orientation = c%bO(:,:,:,k); u%BladeMotion(k)%TranslationDisp = c%bdisp(:,:,k)
         u%BladeMotion(k)%TranslationAcc = c%bacc(:,:,k); u%BladeMotion(k)%RotationAcc = c%bra(:,:,k)
         call MeshCreate(BlankMesh=y%BladeLoad(k), IOS=COMPONENT_OUTPUT, Nnodes=c%nNd, ErrStat=es, ErrMess=em, &
                         Force=.true., Moment=.true.)
         call chk(es, em, 'BladeLoad')
         call line_mesh(y%BladeLoad(k), c%bpos(:,:,k), c%nNd, 'BladeLoad')
         y%BladeLoad(k)%Force = c%y0b(:,:,k,1); y%BladeLoad(k)%Moment = c%y0b(:,:,k,2)
         call MeshCreate(BlankMesh=m%BladeBuoyLoadPoint(k), IOS=COMPONENT_OUTPUT, Nnodes=c%nNd, ErrStat=es, ErrMess=em, &
                         Force=.true., Moment=.true.)
         call chk(es, em, 'BladeBuoyLoadPoint')
         call point_mesh(m%BladeBuoyLoadPoint(k), c%bpos(:,:,k), c%nNd, 'BladeBuoyLoadPoint')
         m%BladeBuoyLoadPoint(k)%Force = c%mfill; m%BladeBuoyLoadPoint(k)%Moment = c%mfill
         call MeshCreate(BlankMesh=m%BladeBuoyLoad(k), IOS=COMPONENT_OUTPUT, Nnodes=c%nNd, ErrStat=es, ErrMess=em, &
                         Force=.true., Moment=.true.)
         call chk(es, em, 'BladeBuoyLoad')
         call line_mesh(m%BladeBuoyLoad(k), c%bpos(:,:,k), c%nNd, 'BladeBuoyLoad')
         m%BladeBuoyLoad(k)%Force = c%mfill; m%BladeBuoyLoad(k)%Moment = c%mfill
         call MeshMapCreate(m%BladeBuoyLoadPoint(k), m%BladeBuoyLoad(k), m%B_P_2_B_L(k), es, em)
         call chk(es, em, 'B_P_2_B_L')
         ri%Blade(k)%InflowAcc = c%binf(:,:,k)
      end do
      if (c%nTw > 0) then
         call MeshCreate(BlankMesh=u%TowerMotion, IOS=COMPONENT_INPUT, Nnodes=c%nTw, ErrStat=es, ErrMess=em, &
                         Orientation=.true., TranslationDisp=.true., TranslationAcc=.true.)
         call chk(es, em, 'TowerMotion')
         call line_mesh(u%TowerMotion, c%tpos, c%nTw, 'TowerMotion')
         u%TowerMotion%Orientation = c%tO; u%TowerMotion%TranslationDisp = c%tdisp; u%TowerMotion%TranslationAcc = c%tacc
         call MeshCreate(BlankMesh=y%TowerLoad, IOS=COMPONENT_OUTPUT, Nnodes=c%nTw, ErrStat=es, ErrMess=em, &
                         Force=.true., Moment=.true.)
         call chk(es, em, 'TowerLoad')
         call line_mesh(y%TowerLoad, c%tpos, c%nTw, 'TowerLoad')
         y%TowerLoad%Force = c%y0t(:,:,1); y%TowerLoad%Moment = c%y0t(:,:,2)
         call MeshCreate(BlankMesh=m%TwrBuoyLoadPoint, IOS=COMPONENT_OUTPUT, Nnodes=c%nTw, ErrStat=es, ErrMess=em, &
                         Force=.true., Moment=.true.)
         call chk(es, em, 'TwrBuoyLoadPoint')
         call point_mesh(m%TwrBuoyLoadPoint, c%tpos, c%nTw, 'TwrBuoyLoadPoint')
         m%TwrBuoyLoadPoint%Force = c%mfill; m%TwrBuoyLoadPoint%Moment = c%mfill
         call MeshCreate(BlankMesh=m%TwrBuoyLoad, IOS=COMPONENT_OUTPUT, Nnodes=c%nTw, ErrStat=es, ErrMess=em, &
                         Force=.true., Moment=.true.)
         call chk(es, em, 'TwrBuoyLoad')
         call line_mesh(m%TwrBuoyLoad, c%tpos, c%nTw, 'TwrBuoyLoad')
         m%TwrBuoyLoad%Force = c%mfill; m%TwrBuoyLoad%Moment = c%mfill
         call MeshMapCreate(m%TwrBuoyLoadPoint, m%TwrBuoyLoad, m%T_P_2_T_L, es, em)
         call chk(es, em, 'T_P_2_T_L')
      end if
      ri%Tower%InflowAcc = c%tinf
      call one_node(u%HubMotion, COMPONENT_INPUT, c%hpos, 'HubMotion')
      u%HubMotion%Orientation(:,:,1) = c%hO; u%HubMotion%TranslationDisp(:,1) = c%hdisp
      call one_node(u%NacelleMotion, COMPONENT_INPUT, c%npos, 'NacelleMotion')
      u%NacelleMotion%Orientation(:,:,1) = c%nO; u%NacelleMotion%TranslationDisp(:,1) = c%ndisp
      call one_node(y%HubLoad, COMPONENT_OUTPUT, c%hpos, 'HubLoad')
      y%HubLoad%Force(:,1) = c%y0h(:,1); y%HubLoad%Moment(:,1) = c%y0h(:,2)
      call one_node(y%NacelleLoad, COMPONENT_OUTPUT, c%npos, 'NacelleLoad')
      y%NacelleLoad%Force(:,1) = c%y0n(:,1); y%NacelleLoad%Moment(:,1) = c%y0n(:,2)
      allocate(m%HubFB(3), m%HubMB(3), m%NacFB(3), m%NacMB(3), m%NacFi(3), m%NacMi(3))
      m%HubFB = c%mfill; m%HubMB = c%mfill; m%NacFB = c%mfill; m%NacMB = c%mfill; m%NacFi = c%mfill; m%NacMi = c%mfill
      allocate(m%BlFI(3,c%nNd,c%nBl), m%BlFA(3,c%nNd,c%nBl), m%BlMA(3,c%nNd,c%nBl), m%TwrFI(3,c%nTw), m%TwrFA(3,c%nTw))
      m%BlFI = c%mfill; m%BlFA = c%mfill; m%BlMA = c%mfill; m%TwrFI = c%mfill; m%TwrFA = c%mfill
      ! a Transfer_Point_to_Line2 that fails (ModMesh_Mapping.f90: 'Source mesh must have one or more Point elements.')
      if (c%xfer == 1) m%BladeBuoyLoadPoint(1)%ElemTable(ELEMENT_POINT)%nelem = 0
      if (c%xfer == 2) m%TwrBuoyLoadPoint%ElemTable(ELEMENT_POINT)%nelem = 0
   contains
      subroutine line_mesh(ms, P, n, what)
         type(MeshType), intent(inout) :: ms
         integer, intent(in) :: n
         real(ReKi), intent(in) :: P(3,n)
         character(*), intent(in) :: what
         integer :: jj
         do jj = 1, n
            call MeshPositionNode(ms, jj, P(:,jj), es, em); call chk(es, em, what)
         end do
         do jj = 1, n - 1
            call MeshConstructElement(ms, ELEMENT_LINE2, es, em, P1=jj, P2=jj+1); call chk(es, em, what)
         end do
         call MeshCommit(ms, es, em); call chk(es, em, what)
      end subroutine
      subroutine point_mesh(ms, P, n, what)
         type(MeshType), intent(inout) :: ms
         integer, intent(in) :: n
         real(ReKi), intent(in) :: P(3,n)
         character(*), intent(in) :: what
         integer :: jj
         do jj = 1, n
            call MeshPositionNode(ms, jj, P(:,jj), es, em); call chk(es, em, what)
            call MeshConstructElement(ms, ELEMENT_POINT, es, em, P1=jj); call chk(es, em, what)
         end do
         call MeshCommit(ms, es, em); call chk(es, em, what)
      end subroutine
      subroutine one_node(ms, ios, P, what)
         type(MeshType), intent(inout) :: ms
         integer, intent(in) :: ios
         real(ReKi), intent(in) :: P(3)
         character(*), intent(in) :: what
         if (ios == COMPONENT_INPUT) then
            call MeshCreate(BlankMesh=ms, IOS=ios, Nnodes=1, ErrStat=es, ErrMess=em, Orientation=.true., TranslationDisp=.true.)
         else
            call MeshCreate(BlankMesh=ms, IOS=ios, Nnodes=1, ErrStat=es, ErrMess=em, Force=.true., Moment=.true.)
         end if
         call chk(es, em, what)
         call point_mesh(ms, reshape(P, [3,1]), 1, what)
      end subroutine
   end subroutine build

   subroutine destroy(c, u, m, y)
      type(CaseT), intent(in) :: c
      type(RotInputType), intent(inout) :: u
      type(RotMiscVarType), intent(inout) :: m
      type(RotOutputType), intent(inout) :: y
      integer(IntKi) :: es, k
      character(ErrMsgLen) :: em
      if (c%xfer == 1) m%BladeBuoyLoadPoint(1)%ElemTable(ELEMENT_POINT)%nelem = c%nNd
      if (c%xfer == 2) m%TwrBuoyLoadPoint%ElemTable(ELEMENT_POINT)%nelem = c%nTw
      do k = 1, c%nBl
         call MeshDestroy(u%BladeMotion(k), es, em); call MeshDestroy(y%BladeLoad(k), es, em)
         call MeshDestroy(m%BladeBuoyLoadPoint(k), es, em); call MeshDestroy(m%BladeBuoyLoad(k), es, em)
         call NWTC_Library_DestroyMeshMapType(m%B_P_2_B_L(k), es, em)
      end do
      if (c%nTw > 0) then
         call MeshDestroy(u%TowerMotion, es, em); call MeshDestroy(y%TowerLoad, es, em)
         call MeshDestroy(m%TwrBuoyLoadPoint, es, em); call MeshDestroy(m%TwrBuoyLoad, es, em)
         call NWTC_Library_DestroyMeshMapType(m%T_P_2_T_L, es, em)
      end if
      call MeshDestroy(u%HubMotion, es, em); call MeshDestroy(u%NacelleMotion, es, em)
      call MeshDestroy(y%HubLoad, es, em); call MeshDestroy(y%NacelleLoad, es, em)
   end subroutine

   ! every output of the two routines, flattened; segment table in segname/segoff
   subroutine pack_out(c, m, y, buf)
      type(CaseT), intent(in) :: c
      type(RotMiscVarType), intent(in) :: m
      type(RotOutputType), intent(in) :: y
      real(ReKi), allocatable, intent(out) :: buf(:)
      integer :: k
      allocate(buf(0)); nseg = 0; segoff(1) = 0
      do k = 1, c%nBl
         call add('yBladeLoad%F', size(y%BladeLoad(k)%Force), y%BladeLoad(k)%Force)
         call add('yBladeLoad%M', size(y%BladeLoad(k)%Moment), y%BladeLoad(k)%Moment)
         call add('mBuoyPoint%F', size(m%BladeBuoyLoadPoint(k)%Force), m%BladeBuoyLoadPoint(k)%Force)
         call add('mBuoyPoint%M', size(m%BladeBuoyLoadPoint(k)%Moment), m%BladeBuoyLoadPoint(k)%Moment)
         call add('mBuoyLine%F', size(m%BladeBuoyLoad(k)%Force), m%BladeBuoyLoad(k)%Force)
         call add('mBuoyLine%M', size(m%BladeBuoyLoad(k)%Moment), m%BladeBuoyLoad(k)%Moment)
      end do
      if (c%nTw > 0) then
         call add('yTowerLoad%F', size(y%TowerLoad%Force), y%TowerLoad%Force)
         call add('yTowerLoad%M', size(y%TowerLoad%Moment), y%TowerLoad%Moment)
         call add('mTwrPoint%F', size(m%TwrBuoyLoadPoint%Force), m%TwrBuoyLoadPoint%Force)
         call add('mTwrPoint%M', size(m%TwrBuoyLoadPoint%Moment), m%TwrBuoyLoadPoint%Moment)
         call add('mTwrLine%F', size(m%TwrBuoyLoad%Force), m%TwrBuoyLoad%Force)
         call add('mTwrLine%M', size(m%TwrBuoyLoad%Moment), m%TwrBuoyLoad%Moment)
      end if
      call add('yHubLoad%F', 3, y%HubLoad%Force); call add('yHubLoad%M', 3, y%HubLoad%Moment)
      call add('yNacLoad%F', 3, y%NacelleLoad%Force); call add('yNacLoad%M', 3, y%NacelleLoad%Moment)
      call add('mHubFB', 3, m%HubFB); call add('mHubMB', 3, m%HubMB); call add('mNacFB', 3, m%NacFB)
      call add('mNacMB', 3, m%NacMB); call add('mNacFi', 3, m%NacFi); call add('mNacMi', 3, m%NacMi)
      call add('mBlFI', size(m%BlFI), m%BlFI); call add('mBlFA', size(m%BlFA), m%BlFA); call add('mBlMA', size(m%BlMA), m%BlMA)
      call add('mTwrFI', size(m%TwrFI), m%TwrFI); call add('mTwrFA', size(m%TwrFA), m%TwrFA)
   contains
      subroutine add(nm, n, a)
         character(*), intent(in) :: nm
         integer, intent(in) :: n
         real(ReKi), intent(in) :: a(n)
         buf = [buf, a]
         nseg = nseg + 1; segname(nseg) = nm; segoff(nseg + 1) = segoff(nseg) + n
      end subroutine
   end subroutine

   ! one run: build, buoyancy, pack, added mass, pack, destroy. which = 0 pin, 1 port
   subroutine run_one(c, which, bA, esA, emA, bB, esB, emB)
      type(CaseT), intent(in) :: c
      integer, intent(in) :: which
      real(ReKi), allocatable, intent(out) :: bA(:), bB(:)
      integer(IntKi), intent(out) :: esA, esB
      character(ErrMsgLen), intent(out) :: emA, emB
      type(RotParameterType) :: p
      type(RotInputType) :: u
      type(RotMiscVarType) :: m
      type(RotOutputType) :: y
      type(RotInflowType) :: ri
      call build(c, p, u, m, y, ri)
      if (which == 0) then
         call RotCalcBuoyantLoads_ref(u, p, m, y, esA, emA)
      else
         call RotCalcBuoyantLoads_ofk(u, p, m, y, esA, emA)
      end if
      call pack_out(c, m, y, bA)
      if (which == 0) then
         call RotCalcAddedMassInertiaLoads_ref(u, p, m, y, ri, esB, emB)
      else
         call RotCalcAddedMassInertiaLoads_ofk(u, p, m, y, ri, esB, emB)
      end if
      call pack_out(c, m, y, bB)
      call destroy(c, u, m, y)
   end subroutine

   ! ================================================================= run one case: every variant vs the oracle
   subroutine run_case(c)
      type(CaseT), intent(in) :: c
      real(ReKi), allocatable :: rA(:), rB(:), qA(:), qB(:), pA(:), pB(:)
      integer(IntKi) :: esrA, esrB, esqA, esqB, espA, espB
      character(ErrMsgLen) :: emrA, emrB, emqA, emqB, empA, empB
      integer :: v, nBad
      integer(c_long_long) :: ndev0
      character(300) :: why
      if (.not. want(c%name)) return
      ncase = ncase + 1; nBad = 0; why = ''
      call run_one(c, 0, rA, esrA, emrA, rB, esrB, emrB)
      call run_one(c, 0, qA, esqA, emqA, qB, esqB, emqB)                 ! ref vs ref first
      if (ndiff(size(rA), rA, qA) + ndiff(size(rB), rB, qB) /= 0 .or. esrA /= esqA .or. esrB /= esqB .or. &
          emrA /= emqA .or. emrB /= emqB) nrefref = nrefref + 1
      do v = 1, NV
         call ofk_mhk_set_variant(int(VMODE(v), c_int), VNMIN(v))
         isdev = VNMIN(v) > 0
         ndev0 = ofk_mhk_stats()
         call run_one(c, 1, pA, espA, empA, pB, espB, empB)
         if (.not. isdev .and. ofk_mhk_stats() /= ndev0) nserial_dev = nserial_dev + 1
         if (dump) write(iu) pA, pB, espA, espB
         call cmp_buf('buoy', rA, pA)
         call cmp_buf('am', rB, pB)
         if (espA /= esrA .or. empA /= emrA) then
            nBad = nBad + 1; why = trim(why)//' buoy-err('//trim(VNAME(v))//')'
            if (info) write(*,'(a,i0,a,i0,5a)') '  ref ', esrA, ' port ', espA, ' [', trim(emrA), '] [', trim(empA), ']'
         end if
         if (espB /= esrB .or. empB /= emrB) then
            nBad = nBad + 1; why = trim(why)//' am-err('//trim(VNAME(v))//')'
         end if
      end do
      call ofk_mhk_set_variant(-1_c_int, -1_c_long_long)
      if (nBad > 0) nfail = nfail + 1
      if (nBad > 0 .or. info) write(*,'(a,a,a,i0,a,a,i0)') 'case ', trim(c%name), ': ', nBad, &
         ' failing comparisons'//trim(why), ' ErrStat ', esrA
   contains
      subroutine cmp_buf(phase, a, b)
         character(*), intent(in) :: phase
         real(ReKi), intent(in) :: a(:), b(:)
         integer :: s, k, n, o
         real(ReKi) :: e
         do s = 1, nseg
            o = segoff(s); n = segoff(s + 1) - o
            k = ndiff(n, a(o+1:o+n), b(o+1:o+n))
            if (k == 0) cycle
            if (isdev .and. rtol > 0) then
               e = relerr(n, b(o+1:o+n), a(o+1:o+n))
               worst_dev = max(worst_dev, e)
               if (e <= rtol) cycle
            end if
            ndiff_total = ndiff_total + k
            nBad = nBad + 1
            if (info) then
               do n = o + 1, segoff(s + 1)
                  if (transfer(a(n), 0_IK) /= transfer(b(n), 0_IK) .and. .not. (a(n) /= a(n) .and. b(n) /= b(n))) exit
               end do
               write(*,'(4a,i0,a,i0,2(a,es26.17e3))') '  ', phase, ':', trim(segname(s)), n - o, ' of ', &
                  segoff(s + 1) - o, ' ref ', a(n), ' port ', b(n)
            end if
            if (len_trim(why) < 240) why = trim(why)//' '//phase//':'//trim(segname(s))//'('//trim(VNAME(v))//')'
         end do
      end subroutine
   end subroutine

   ! ================================================================= fixed cases (tests/mhk-loads/unit.md)
   subroutine fixed_cases()
      integer :: j, k
      real(8) :: sc(5)
      real(ReKi) :: nan, inf
      nan = ieee_nan(); inf = ieee_inf()
      gwd = 50; gmsl = 0
      ! ---- the r-test sizes, MHK 1 and 2
      rng = 101; call gen_case(c, 'l0_mhk_fixed_rm1', 2, 32, 13, 1); call run_case(c)
      rng = 102; call gen_case(c, 'l0_mhk_floating_rm1', 2, 32, 4, 2)
      c%volHub = 0.01_ReKi; c%cenBx = 0; c%volNac = 0; c%nacCenB = 0; call run_case(c)
      ! ---- accumulate vs overwrite (audit #9), one case per target; y starts nonzero in every case:
      !      blades ADD (buoyancy and added mass), tower ADD (TwrAero on) / SET (none) + added-mass ADD, hub SET, nacelle ADD
      rng = 103; call gen_case(c, 'l0_mhk_accum_twraero_on', 3, 6, 5, 1); call run_case(c)
      rng = 103; call gen_case(c, 'l0_mhk_accum_twraero_none', 3, 6, 5, 1); c%twrAero = 0; call run_case(c)
      rng = 104; call gen_case(c, 'l0_mhk_accum_hub_nacelle', 2, 5, 4, 2); c%volNac = 3.0_ReKi; call run_case(c)
      rng = 105; call gen_case(c, 'l0_mhk_accum_signed_zero', 2, 5, 4, 1)     ! y starts at -0; VolHub = VolNac = 0
      c%y0b = -0.0_ReKi; c%y0t = -0.0_ReKi; c%y0h = -0.0_ReKi; c%y0n = -0.0_ReKi; c%volHub = 0; c%volNac = 0
      c%bc(:,:,7:11) = -0.0_ReKi; c%tc(:,5:6) = -0.0_ReKi; c%mfill = -0.0_ReKi; call run_case(c)
      ! ---- buoyancy on/off per body
      rng = 106; call gen_case(c, 'l0_mhk_volhub0', 3, 8, 6, 1); c%volHub = 0; call run_case(c)
      rng = 106; call gen_case(c, 'l0_mhk_volnac0', 3, 8, 6, 1); c%volNac = 0; call run_case(c)
      rng = 106; call gen_case(c, 'l0_mhk_vol0_both', 3, 8, 6, 2); c%volHub = 0; c%volNac = -0.0_ReKi; call run_case(c)
      rng = 107; call gen_case(c, 'l0_mhk_notower', 3, 8, 0, 1); call run_case(c)
      rng = 107; call gen_case(c, 'l0_mhk_notower_floating', 2, 8, 0, 2); c%volNac = 2.5_ReKi; call run_case(c)
      rng = 108; call gen_case(c, 'l0_mhk_blade_rad0', 2, 8, 4, 1); c%bc(:,1,4) = 0; c%bc(:,2,3) = 0; call run_case(c)
      ! ---- end caps: one element per blade (root and tip on the same element), one blade, tower of 2 nodes
      rng = 109; call gen_case(c, 'l0_mhk_two_nodes', 3, 2, 2, 1); call run_case(c)
      rng = 110; call gen_case(c, 'l0_mhk_one_blade', 1, 7, 3, 2); call run_case(c)
      ! ---- tower base and top
      rng = 111; call gen_case(c, 'l0_mhk_base_clamp', 2, 6, 5, 1); c%tdisp(3,1) = -0.7d0; call run_case(c)
      rng = 111; call gen_case(c, 'l0_mhk_base_below_floating', 2, 6, 5, 2); c%tpos(3,1) = -c%wd; c%tdisp(3,1) = -0.7d0
      call run_case(c)
      rng = 111; call gen_case(c, 'l0_mhk_base_exact_floating', 2, 6, 5, 2); c%tpos(3,1) = -c%wd; c%tdisp(3,1) = 0
      call run_case(c)                                                    ! z == -WtrDpth: tower uses '<', no error
      rng = 111; call gen_case(c, 'l0_mhk_base_exact_fixed', 2, 6, 5, 1); c%tdisp(:,1) = 0; call run_case(c)
      ! ---- the seabed / free-surface checks (fatal errors, partial outputs)
      rng = 112; call gen_case(c, 'l0_mhk_err_blade2_mid', 3, 6, 4, 1); c%bpos(3,3,2) = 1.0_ReKi; call run_case(c)
      rng = 112; call gen_case(c, 'l0_mhk_err_blade1_seabed_exact', 3, 6, 4, 1)
      c%bpos(3,2,1) = -c%wd; c%bdisp(3,2,1) = 0; call run_case(c)        ! blades use '<=': error
      rng = 112; call gen_case(c, 'l0_mhk_err_surface_exact', 3, 6, 4, 2)
      c%bpos(3,6,3) = c%msl; c%bdisp(3,6,3) = 0; call run_case(c)
      rng = 112; call gen_case(c, 'l0_mhk_err_surface_disp', 3, 6, 4, 2)  ! only Position + TranslationDisp leaves
      c%bpos(3,4,1) = c%msl - 0.25_ReKi; c%bdisp(3,4,1) = 0.25d0; call run_case(c)
      rng = 113; call gen_case(c, 'l0_mhk_err_tower_top', 2, 6, 5, 1); c%tpos(3,5) = 0.5_ReKi; call run_case(c)
      rng = 113; call gen_case(c, 'l0_mhk_err_hub', 2, 6, 5, 1); c%hpos(3) = 2.0_ReKi; call run_case(c)
      rng = 113; call gen_case(c, 'l0_mhk_err_hub_vol0', 2, 6, 5, 1); c%hpos(3) = 2.0_ReKi; c%volHub = 0; call run_case(c)
      rng = 113; call gen_case(c, 'l0_mhk_err_nacelle', 2, 6, 5, 1); c%npos(3) = -c%wd - 1; call run_case(c)
      rng = 113; call gen_case(c, 'l0_mhk_err_nacelle_vol0', 2, 6, 5, 1); c%npos(3) = -c%wd - 1; c%volNac = 0
      call run_case(c)
      ! ---- an error left by Transfer_Point_to_Line2 (ErrStat overwritten by ModMesh)
      rng = 114; call gen_case(c, 'l0_mhk_xfer_blade', 3, 6, 4, 1); c%xfer = 1; call run_case(c)
      rng = 114; call gen_case(c, 'l0_mhk_xfer_blade_node1', 3, 6, 4, 1); c%xfer = 1; c%bpos(3,1,2) = 3.0_ReKi
      call run_case(c)                                                   ! pin: node 1 fails -> message appended
      rng = 114; call gen_case(c, 'l0_mhk_xfer_blade_node2', 3, 6, 4, 1); c%xfer = 1; c%bpos(3,2,2) = 3.0_ReKi
      call run_case(c)                                                   ! pin: returns at node 1, no message
      rng = 114; call gen_case(c, 'l0_mhk_xfer_tower', 3, 6, 4, 1); c%xfer = 2; call run_case(c)
      rng = 114; call gen_case(c, 'l0_mhk_xfer_tower_vol0', 3, 6, 4, 1); c%xfer = 2; c%volHub = 0; c%volNac = 0
      call run_case(c)
      ! ---- water depth and MSL2SWL
      gwd = 0; gmsl = 60
      rng = 115; call gen_case(c, 'l0_mhk_depth_zero', 2, 9, 5, 1); call run_case(c)
      gwd = -10; gmsl = 60
      rng = 115; call gen_case(c, 'l0_mhk_depth_negative', 2, 9, 5, 1); call run_case(c)
      rng = 115; call gen_case(c, 'l0_mhk_depth_negative_floating', 2, 9, 5, 2); call run_case(c)
      gwd = 50; gmsl = 3.5_ReKi
      rng = 115; call gen_case(c, 'l0_mhk_msl_offset', 2, 9, 5, 1); call run_case(c)
      gwd = 50; gmsl = 0
      ! ---- non-finite values and signed zeros
      rng = 116; call gen_case(c, 'l0_mhk_nonfinite', 2, 6, 4, 1)
      c%bdisp(1,4,1) = real(nan, R8Ki)                                   ! NaN position: checks false, NaN flows
      c%bO(2,3,2,2) = real(inf, R8Ki)                                    ! Inf DCM entry: 0*Inf in the matmuls
      c%tc(2,6) = nan; c%bc(3,1,11) = inf; c%binf(2,5,2) = inf
      c%hO(3,1) = real(inf, R8Ki); call run_case(c)
      rng = 117; call gen_case(c, 'l0_mhk_signed_zero', 2, 5, 3, 1)
      do k = 1, c%nBl
         do j = 1, c%nNd
            c%bO(:,:,j,k) = reshape([1d0, -0d0, 0d0, -0d0, -1d0, -0d0, 0d0, 0d0, -1d0], [3,3])
         end do
      end do
      c%bc(:,:,1:2) = -0.0_ReKi; c%bacc(1,:,:) = -0.0_ReKi; c%binf(2,:,:) = 0.0_ReKi; c%bra = -0.0_ReKi
      c%tO = 0; c%tO(1,1,:) = 1; c%tO(2,2,:) = 1; c%tO(3,3,:) = 1; c%tacc = -0.0_ReKi; c%nacCenB = -0.0_ReKi
      call run_case(c)
      ! ---- mixed kinds (audit #7): large Position + fractional TranslationDisp, a non-orthonormal DCM (SP rounding)
      rng = 118; call gen_case(c, 'l0_mhk_mixed_kind', 2, 12, 6, 2)
      c%bpos(1,:,:) = c%bpos(1,:,:) + 1234.567_ReKi; c%tpos(1,:) = c%tpos(1,:) + 1234.567_ReKi
      c%hpos(1) = c%hpos(1) + 1234.567_ReKi; c%npos(1) = c%npos(1) + 1234.567_ReKi
      c%bdisp = c%bdisp + 1.0d-7 / 3.0d0; c%tdisp = c%tdisp - 1.0d-7 / 7.0d0
      c%bO = c%bO * (1.0d0 + 1.0d-7); c%hO = c%hO * (1.0d0 - 3.0d-8); c%nO = c%nO * (1.0d0 + 3.0d-8)
      call run_case(c)
      ! ---- the moment polynomial (:2793-2795) with its T**4, T**3 terms dominant: large taper, tiny radius
      rng = 120; call gen_case(c, 'l0_mhk_moment_terms', 2, 9, 6, 1)
      do k = 1, c%nBl
         do j = 1, c%nNd
            c%bc(j,k,3) = ur(1.5d0, 3.0d0); c%bc(j,k,4) = ur(1d-3, 3d-3); c%bc(j,k,5) = ur(0.3d0, 0.5d0)
         end do
      end do
      c%tc(:,1) = 2.5_ReKi; c%tc(:,2) = 2.0e-3_ReKi
      call run_case(c)
      ! ---- matmul([BlCenBn, BlCenBt, 0], O) from +0 (:2778-2779): a blade along -x at y = -0 whose node 2 has
      !      CenBn = CenBt = -0 and O(:,2) = (+0, +0, -1): from +0 BlglobCB(2) = +0, from the first product -0; then
      !      dy = -0 - (+0) and atan2(-0, dx < 0) = -pi instead of +pi.
      rng = 121; call gen_case(c, 'l0_mhk_cb_signed_zero', 1, 4, 3, 1)
      do j = 1, c%nNd
         c%bpos(:,j,1) = [-real(j - 1, ReKi), -0.0_ReKi, -20.0_ReKi - 0.25_ReKi * (j - 1)]
         c%bdisp(:,j,1) = [0.0_R8Ki, -0.0_R8Ki, 0.0_R8Ki]
         c%bO(:,:,j,1) = reshape([1d0, 0d0, 0d0, 0d0, 0d0, -1d0, 0d0, 1d0, 0d0], [3,3])
         c%bc(j,1,1:2) = merge(0.0_ReKi, -0.0_ReKi, mod(j, 2) == 1)
      end do
      call run_case(c)
      ! ---- added-mass coefficient patterns
      rng = 119; call gen_case(c, 'l0_mhk_am_coef', 3, 7, 5, 1)
      c%bc(:,1,9:10) = 0; c%bc(:,2,7) = 0; c%bc(:,3,11) = -c%bc(:,3,11); c%tc(:,5) = 0
      call run_case(c)
      ! ---- libgfortran matmul(transpose(O), BlFItmp) fused vs plain, visible in SP (mutations 4, 44, 47): InflowAcc
      !      = (a1, 0, 0) and O(:,1) = (c1, c2, 0) give BlFItmp = (IN*f(c1*a1), IT*f(c2*a1), 0); IT ~ -IN*(c1/c2)**2 makes
      !      BlFI(1) = c1*v1 + c2*v2 cancel to ~1e-6 of its terms, so the rounding of the k = 2 product survives the
      !      rounding to float. Values from a search over float/double emulations of both sums (all three differ in SP).
      rng = 122; call gen_case(c, 'l0_mhk_sp_fused_matmul', 1, 3, 3, 1)
      do j = 1, c%nNd
         select case (j)
         case (1); sc = [0.7905369756575067d0, 0.7917379999185837d0, &
                        1.891280174255371d0, 146.1638946533203d0, -145.72088623046875d0]
         case (2); sc = [0.33672480266485355d0, 0.8236820076749707d0, &
                        1.9540519714355469d0, 446.36248779296875d0, -74.59654998779297d0]
         case default; sc = [0.6158012870234297d0, 0.4744551948752219d0, &
                        1.3479485511779785d0, 625.2581787109375d0, -1053.2952880859375d0]
         end select
         c%bO(:,:,j,1) = reshape([sc(1), sc(2), 0d0, 0d0, 0d0, 1d0, 1d0, 0d0, 0d0], [3,3])
         c%binf(:,j,1) = [real(sc(3), ReKi), 0.0_ReKi, 0.0_ReKi]
         c%bc(j,1,7) = real(sc(4), ReKi); c%bc(j,1,8) = real(sc(5), ReKi)
      end do
      call run_case(c)
   end subroutine

   ! ================================================================= timing (OFK_L0_PERF=1)
   subroutine perf_main()
      integer :: s
      integer, parameter :: NS = 3
      integer, parameter :: SBL(NS) = [2, 2, 3], SND(NS) = [32, 32, 64], STW(NS) = [13, 4, 30], SMHK(NS) = [1, 2, 1]
      character(24), parameter :: SNAME(NS) = [character(24) :: 'MHK_RM1_Fixed', 'MHK_RM1_Floating', '3x64 blades, 30 twr']
      gwd = 50; gmsl = 0
      do s = 1, NS
         rng = 1000 + s
         call gen_case(c, SNAME(s), SBL(s), SND(s), STW(s), SMHK(s))
         if (s == 2) then
            c%volHub = 0.01_ReKi; c%cenBx = 0; c%volNac = 0; c%nacCenB = 0
         end if
         call perf_case(c)
      end do
   end subroutine

   subroutine perf_case(c)
      type(CaseT), intent(in) :: c
      type(RotParameterType) :: p
      type(RotInputType) :: u
      type(RotMiscVarType) :: m
      type(RotOutputType) :: y
      type(RotInflowType) :: ri
      integer, parameter :: NREP = 5
      integer :: rep, it, nit, k, w
      integer(IntKi) :: es
      character(ErrMsgLen) :: em
      integer(8) :: t0, t1, rate
      real(8) :: best(7)
      character(12), parameter :: WN(7) = [character(12) :: 'buoy pin', 'buoy strict', 'buoy fast', 'xfer only', &
                                           'am pin', 'am strict', 'am fast']
      call build(c, p, u, m, y, ri)
      call system_clock(count_rate=rate)
      nit = 2000
      best = huge(1d0)
      do rep = 1, NREP
         do w = 1, 7
            if (w == 2 .or. w == 6) call ofk_mhk_set_variant(0_c_int, 0_c_long_long)
            if (w == 3 .or. w == 7) call ofk_mhk_set_variant(1_c_int, 0_c_long_long)
            y%NacelleLoad%Force = 0; y%NacelleLoad%Moment = 0
            call system_clock(t0)
            do it = 1, nit
               select case (w)
               case (1); call RotCalcBuoyantLoads_ref(u, p, m, y, es, em)
               case (2, 3); call RotCalcBuoyantLoads_ofk(u, p, m, y, es, em)
               case (4)
                  do k = 1, p%NumBlades
                     call Transfer_Point_to_Line2(m%BladeBuoyLoadPoint(k), m%BladeBuoyLoad(k), m%B_P_2_B_L(k), es, em, &
                                                  u%BladeMotion(k), u%BladeMotion(k))
                  end do
                  if (p%NumTwrNds > 0) call Transfer_Point_to_Line2(m%TwrBuoyLoadPoint, m%TwrBuoyLoad, m%T_P_2_T_L, es, em, &
                                                                    u%TowerMotion, u%TowerMotion)
               case (5); call RotCalcAddedMassInertiaLoads_ref(u, p, m, y, ri, es, em)
               case (6, 7); call RotCalcAddedMassInertiaLoads_ofk(u, p, m, y, ri, es, em)
               end select
            end do
            call system_clock(t1)
            if (es >= AbortErrLev) write(*,'(a,i0,a)') 'perf WARNING: ', w, ' ended with an error: '//trim(em)
            best(w) = min(best(w), real(t1 - t0, 8) / real(rate, 8) / nit * 1d6)
         end do
      end do
      call ofk_mhk_set_variant(-1_c_int, -1_c_long_long)
      write(*,'(a,a24,a,i0,a,i0,a,i0,7(a,a,f9.3))') 'perf ', c%name, ' nBl ', c%nBl, ' nNd ', c%nNd, ' nTw ', c%nTw, &
         (' | ', trim(WN(w))//' us', best(w), w = 1, 7)
      write(*,'(a,a24,a,f6.2,a,f6.2,a,f6.2,a,f6.2)') 'perf ', c%name, ' buoy pin/strict ', best(1)/best(2), &
         ' buoy pin/fast ', best(1)/best(3), ' am pin/strict ', best(5)/best(6), ' am pin/fast ', best(5)/best(7)
      write(*,'(a,a24,a,f9.3,a,f9.3)') 'perf ', c%name, ' buoy without Transfer: pin ', best(1) - best(4), &
         ' us, port strict ', best(2) - best(4)
      call destroy(c, u, m, y)
   end subroutine
end module l0_mhk_mod

program l0_mhk
   use l0_mhk_mod
   call l0_main()
end program l0_mhk

! Unit rotor-outputs, L0 (claim 1 + fast vs strict + device path): the pin's RotCavtCrit, SetOutputsFromBEMT,
! SetOutputsFromFVW, ADTwr_CalcOutput and RotCalcNacelleDrag (oracle AeroDyn_RO_ref, extracted verbatim) against the
! shim blocks of ro_shim_l0.f90 over ofk_ro_*. Each case builds one AeroDyn state (all rotors), then for each routine
! runs the pin twice (ref vs ref) and every port variant on copies of that state, and compares bit for bit EVERY
! output field of every rotor and wing (also the ones a routine must not touch), ErrStat, ErrMsg and the WrScr text
! (captured by -Wl,--wrap=__nwtc_io_MOD_wrscr, wrscr_capture.c). m starts at stale values and y nonzero: overwrite
! and accumulate are both checked.
!   OFK_L0_SEED (1), OFK_L0_CASES (300 random cases), OFK_L0_RTOL (0: device variants bitwise too; > 0: device
!   variants within RTOL relative to each array's max |value|, for CUDA), OFK_L0_DUMP (file: every port output, for
!   R7), OFK_L0_ONLY / OFK_L0_SKIP (fixed case name), OFK_L0_INFO=1, OFK_L0_PERF=1 (timing), OFK_L0_ECHO=1 (WrScr).
module l0_ro_mod
   use, intrinsic :: iso_c_binding, only: c_int, c_long_long
   use NWTC_Library
   use ro_types
   use AeroDyn_RO_ref
   use ro_shim_l0
   implicit none
   integer, parameter :: IK = merge(8, 4, ReKi == 8)
   integer, parameter :: NV = 4
   character(14), parameter :: VNAME(NV) = [character(14) :: 'strict-serial', 'fast-serial', 'strict-device', 'fast-device']
   integer, parameter :: VMODE(NV) = [0, 1, 0, 1]
   integer(c_long_long), parameter :: VNMIN(NV) = [0_c_long_long, 0_c_long_long, 1_c_long_long, 1_c_long_long]
   integer, parameter :: NR_ = 5
   character(6), parameter :: RNAME(NR_) = [character(6) :: 'bemt', 'twr', 'nac', 'fvw', 'cavit']

   interface
      subroutine ro_cap_reset() bind(C, name='ro_cap_reset')
      end subroutine
      integer(c_long_long) function ro_cap_hash() bind(C, name='ro_cap_hash')
         import :: c_long_long
      end function
      integer(c_long_long) function ro_cap_len() bind(C, name='ro_cap_len')
         import :: c_long_long
      end function
   end interface

   type :: Cfg
      character(48) :: name = ''
      integer :: nR = 1, nBl = 3, nNd = 19, nTw = 11, wake = 1, bem = 0, mhk = 0, twrAero = 1, afiErr = 0
      logical :: ua = .false., cavit = .true.
   end type

   type :: World
      type(AD_InputType) :: u
      type(AD_ParameterType) :: p
      type(AD_MiscVarType) :: m
      type(AD_OutputType) :: y
      type(RotInflowType), allocatable :: inflow(:)
      type(AD_ContinuousStateType) :: x
      type(AD_DiscreteStateType) :: xd
      type(AD_OtherStateType) :: os
      integer(IntKi) :: es = -7
      character(ErrMsgLen) :: em = 'stale'
      integer(c_long_long) :: caph = 0, capl = 0
   end type

   integer(8) :: rng
   integer :: seed, ncases, nfail, ncase, ndiff_total, nrefref, ic, iu, nserial_dev, nnanbits = 0, ncall(NR_) = 0
   real(ReKi) :: rtol, worst_dev
   logical :: info, dump, isdev, compare_ref
   character(64) :: only
   character(256) :: dumpfile
   real(DbKi), parameter :: tnow = 12.5_DbKi

contains
subroutine l0_main()
   type(Cfg) :: c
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
   write(*,'(a,i0,a,i0,a,es9.2,a,i0,a,i0)') 'l0_ro: seed ', seed, ' random cases ', ncases, ' device rtol ', rtol, ' ReKi ', ReKi, &
        ' matmul_t_fma ', ofk_matmul_t_fma()
   nfail = 0; ncase = 0; ndiff_total = 0; nrefref = 0; worst_dev = 0; nserial_dev = 0
   call fixed_cases()
   if (len_trim(only) == 0) then
      do ic = 1, ncases
         rng = int(seed, 8) * 1000003_8 + int(ic, 8)
         call random_cfg(c, ic)
         call run_case(c)
      end do
   end if
   if (dump) close(iu)
   write(*,'(a,i0,a,i0,a,i0,a,i0,a,es10.3,a,i0,a,i0)') 'l0_ro: cases ', ncase, ', failed ', nfail, ', differing values ', &
        ndiff_total, ', ref-vs-ref differences ', nrefref, ', worst device rel. error ', worst_dev, &
        ', serial variants that used the device path ', nserial_dev, ', NaN-vs-NaN with other bits ', nnanbits
   write(*,'(a,5(1x,a,"=",i0))') 'l0_ro: routine calls per variant:', (trim(RNAME(ic)), ncall(ic), ic = 1, NR_)
   if (nfail == 0 .and. nrefref == 0 .and. nserial_dev == 0) then
      write(*,'(a)') 'l0_ro: PASS (claim 1: every host variant bitwise vs the pin; device variants ' // &
                     merge('bitwise        ', 'within RTOL    ', rtol <= 0) // ')'
   else
      write(*,'(a)') 'l0_ro: FAIL'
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
   real(ReKi) function ur(a, b)
      real(8), intent(in) :: a, b
      ur = real(a + (b - a) * rnd(), ReKi)
   end function
   integer function irand(a, b)
      integer, intent(in) :: a, b
      irand = min(b, a + int((b - a + 1) * rnd()))
   end function
   logical function want(name)
      character(*), intent(in) :: name
      character(64) :: skip
      call get_environment_variable('OFK_L0_SKIP', skip)
      want = (len_trim(only) == 0 .or. trim(only) == trim(name)) .and. &
             .not. (len_trim(skip) > 0 .and. index(name, trim(skip)) == 1)     ! OFK_L0_SKIP: a name prefix
   end function
   subroutine fill(a, lo, hi)
      real(ReKi), intent(inout) :: a(:)
      real(8), intent(in) :: lo, hi
      integer :: i
      do i = 1, size(a)
         a(i) = ur(lo, hi)
      end do
   end subroutine
   subroutine fill2(a, lo, hi)
      real(ReKi), intent(inout) :: a(:,:)
      real(8), intent(in) :: lo, hi
      integer :: j
      do j = 1, size(a, 2)
         call fill(a(:,j), lo, hi)
      end do
   end subroutine
   subroutine fill_dcm(O)            ! random entries, sometimes exact identity / signed-zero patterns
      real(R8Ki), intent(inout) :: O(:,:,:)
      integer :: j, i, k
      real(8) :: r
      do j = 1, size(O, 3)
         r = rnd()
         if (r < 0.05d0) then
            O(:,:,j) = 0.0_R8Ki
            do i = 1, 3
               O(i,i,j) = 1.0_R8Ki
            end do
         else
            do k = 1, 3
               do i = 1, 3
                  O(i,k,j) = 2.0_R8Ki * rnd() - 1.0_R8Ki
               end do
            end do
         end if
      end do
   end subroutine
   ! ================================================================= the state of one case
   subroutine make_world(c, w)
      type(Cfg), intent(in) :: c
      type(World), intent(out) :: w
      integer :: iR, k, j, iW, nB, nN, nT
      nB = c%nBl; nN = c%nNd; nT = c%nTw
      w%p%Wake_Mod = c%wake
      w%p%UA_Flag = c%ua
      allocate(w%p%rotors(c%nR), w%u%rotors(c%nR), w%m%rotors(c%nR), w%y%rotors(c%nR), w%inflow(c%nR))
      allocate(w%p%AFI(3))
      do k = 1, 3
         w%p%AFI(k)%a0 = ur(-0.1d0, 0.1d0); w%p%AFI(k)%cla = ur(5.0d0, 7.0d0); w%p%AFI(k)%cd0 = ur(0.005d0, 0.02d0)
         w%p%AFI(k)%cm0 = ur(-0.1d0, 0.0d0); w%p%AFI(k)%errMode = c%afiErr
      end do
      do iR = 1, c%nR
         associate(p => w%p%rotors(iR), u => w%u%rotors(iR), m => w%m%rotors(iR), y => w%y%rotors(iR), fl => w%inflow(iR))
         p%NumBlades = nB; p%NumBlNds = nN; p%NumTwrNds = nT; p%TwrAero = c%twrAero; p%MHK = c%mhk
         p%AirDens = merge(ur(1000.0d0, 1030.0d0), ur(1.0d0, 1.3d0), c%mhk /= 0)
         p%KinVisc = ur(1.0d-6, 2.0d-5); p%Gravity = ur(9.7d0, 9.9d0); p%Patm = ur(1.0d5, 1.02d5); p%Pvap = ur(1.5d3, 2.5d3)
         p%MSL2SWL = ur(0.0d0, 5.0d0)
         allocate(p%TwrDiam(nT), p%TwrCd(nT)); call fill(p%TwrDiam, 1.0d0, 8.0d0); call fill(p%TwrCd, 0.3d0, 1.2d0)
         call fill(p%NacArea, 0.0d0, 20.0d0); call fill(p%NacCd, 0.0d0, 2.0d0); call fill(p%NacDragAC, -5.0d0, 5.0d0)
         p%CavitCheck = c%cavit
         p%BEMT%BEM_Mod = c%bem
         allocate(p%BEMT%chord(nN, nB)); call fill2(p%BEMT%chord, 0.1d0, 5.0d0)
         ! inputs
         allocate(u%BladeMotion(nB))
         do k = 1, nB
            allocate(u%BladeMotion(k)%Position(3,nN), u%BladeMotion(k)%TranslationDisp(3,nN), &
                     u%BladeMotion(k)%Orientation(3,3,nN), u%BladeMotion(k)%TranslationVel(3,nN))
            call fill2(u%BladeMotion(k)%Position, -40.0d0, 40.0d0)
            do j = 1, nN
               u%BladeMotion(k)%TranslationDisp(:,j) = [rnd() - 0.5d0, rnd() - 0.5d0, rnd() - 0.5d0]
            end do
            call fill_dcm(u%BladeMotion(k)%Orientation)
            call fill2(u%BladeMotion(k)%TranslationVel, -5.0d0, 5.0d0)
         end do
         allocate(u%TowerMotion%TranslationVel(3,nT), u%TowerMotion%Orientation(3,3,nT))
         call fill2(u%TowerMotion%TranslationVel, -2.0d0, 2.0d0); call fill_dcm(u%TowerMotion%Orientation)
         allocate(u%NacelleMotion%TranslationVel(3,1), u%NacelleMotion%Orientation(3,3,1))
         call fill2(u%NacelleMotion%TranslationVel, -2.0d0, 2.0d0); call fill_dcm(u%NacelleMotion%Orientation)
         allocate(fl%Tower%InflowVel(3,nT)); call fill2(fl%Tower%InflowVel, -20.0d0, 20.0d0)
         call fill2(fl%InflowOnNacelle, -20.0d0, 20.0d0)
         ! misc: BEMT outputs (inputs of these routines), stale outputs
         allocate(m%BEMT_y%AOA(nN,nB), m%BEMT_y%cl(nN,nB), m%BEMT_y%cd(nN,nB), m%BEMT_y%cm(nN,nB), m%BEMT_y%Vrel(nN,nB), &
                  m%BEMT_y%cx(nN,nB), m%BEMT_y%cy(nN,nB), m%BEMT_y%cz(nN,nB), m%BEMT_y%Cmx(nN,nB), m%BEMT_y%Cmy(nN,nB), &
                  m%BEMT_y%Cmz(nN,nB), m%BEMT_y%Cpmin(nN,nB))
         call fill2(m%BEMT_y%AOA, -3.2d0, 3.2d0); call fill2(m%BEMT_y%cl, -2.0d0, 2.0d0); call fill2(m%BEMT_y%cd, 0.0d0, 1.0d0)
         call fill2(m%BEMT_y%cm, -0.3d0, 0.3d0); call fill2(m%BEMT_y%Vrel, 0.5d0, 60.0d0); call fill2(m%BEMT_y%cx, -2.0d0, 2.0d0)
         call fill2(m%BEMT_y%cy, -2.0d0, 2.0d0); call fill2(m%BEMT_y%cz, -0.5d0, 0.5d0); call fill2(m%BEMT_y%Cmx, -0.3d0, 0.3d0)
         call fill2(m%BEMT_y%Cmy, -0.3d0, 0.3d0); call fill2(m%BEMT_y%Cmz, -0.3d0, 0.3d0); call fill2(m%BEMT_y%Cpmin, -6.0d0, 0.0d0)
         allocate(m%DisturbedInflow(3,nN,nB)); m%DisturbedInflow = 0
         do k = 1, nB
            call fill2(m%DisturbedInflow(:,:,k), -15.0d0, 15.0d0)
         end do
         allocate(m%orientationAnnulus(3,3,nN,nB))
         do k = 1, nB
            call fill_dcm(m%orientationAnnulus(:,:,:,k))
         end do
         allocate(m%W_Twr(nT), m%X_Twr(nT), m%Y_Twr(nT)); m%W_Twr = 7; m%X_Twr = 7; m%Y_Twr = 7
         allocate(m%X(nN,nB), m%Y(nN,nB), m%Z(nN,nB), m%M(nN,nB), m%Mx(nN,nB), m%My(nN,nB), m%Mz(nN,nB))
         m%X = 7; m%Y = 7; m%Z = 7; m%M = 7; m%Mx = 7; m%My = 7; m%Mz = 7
         allocate(m%SigmaCavitCrit(nN,nB), m%SigmaCavit(nN,nB), m%CavitWarnSet(nN,nB))
         m%SigmaCavitCrit = 7; m%SigmaCavit = 7
         do k = 1, nB
            do j = 1, nN
               m%CavitWarnSet(j,k) = rnd() < 0.3d0
            end do
         end do
         allocate(m%NacDragF(3), m%NacDragM(3), m%NacFi(3), m%NacMi(3)); m%NacDragF = 7; m%NacDragM = 7; m%NacFi = 7; m%NacMi = 7
         if (c%mhk /= 0) then
            allocate(m%BlFI(3,nN,nB), m%BlFA(3,nN,nB), m%BlMA(3,nN,nB), m%BladeBuoyLoad(nB))
            do k = 1, nB
               call fill2(m%BlFI(:,:,k), -500.0d0, 500.0d0); call fill2(m%BlFA(:,:,k), -500.0d0, 500.0d0)
               call fill2(m%BlMA(:,:,k), -50.0d0, 50.0d0)
               allocate(m%BladeBuoyLoad(k)%Force(3,nN), m%BladeBuoyLoad(k)%Moment(3,nN))
               call fill2(m%BladeBuoyLoad(k)%Force, -800.0d0, 800.0d0); call fill2(m%BladeBuoyLoad(k)%Moment, -80.0d0, 80.0d0)
            end do
         end if
         ! outputs start nonzero (overwrite / accumulate both visible)
         allocate(y%BladeLoad(nB))
         do k = 1, nB
            allocate(y%BladeLoad(k)%Force(3,nN), y%BladeLoad(k)%Moment(3,nN))
            call fill2(y%BladeLoad(k)%Force, -9.0d0, 9.0d0); call fill2(y%BladeLoad(k)%Moment, -9.0d0, 9.0d0)
         end do
         allocate(y%TowerLoad%Force(3,nT), y%TowerLoad%Moment(3,nT))
         call fill2(y%TowerLoad%Force, -9.0d0, 9.0d0); call fill2(y%TowerLoad%Moment, -9.0d0, 9.0d0)
         allocate(y%NacelleLoad%Force(3,1), y%NacelleLoad%Moment(3,1))
         call fill2(y%NacelleLoad%Force, -900.0d0, 900.0d0); call fill2(y%NacelleLoad%Moment, -900.0d0, 900.0d0)
         end associate
      end do
      ! FVW: one wing per (rotor, blade), Bld2Wings injective
      w%p%FVW%nWings = c%nR * nB
      allocate(w%p%FVW%W(max(w%p%FVW%nWings,0)), w%p%FVW%Bld2Wings(c%nR, max(nB,1)))
      allocate(w%m%FVW%W(w%p%FVW%nWings), w%m%FVW_y%W(w%p%FVW%nWings))
      allocate(w%x%FVW%UA(w%p%FVW%nWings), w%xd%FVW%UA(w%p%FVW%nWings), w%os%FVW%UA(w%p%FVW%nWings))
      iW = 0
      do iR = 1, c%nR
         do k = 1, nB
            iW = iW + 1
            w%p%FVW%Bld2Wings(iR,k) = iW
            allocate(w%p%FVW%W(iW)%chord_LL(nN), w%p%FVW%W(iW)%AFindx(nN,1))
            call fill(w%p%FVW%W(iW)%chord_LL, 0.1d0, 5.0d0)
            do j = 1, nN
               w%p%FVW%W(iW)%AFindx(j,1) = irand(1, 3)
            end do
            associate(mw => w%m%FVW%W(iW))
            allocate(mw%PitchAndTwist(nN), mw%u_UA(nN,2))
            call fill(mw%PitchAndTwist, -0.3d0, 0.3d0)
            mw%p_UA%k = ur(0.0d0, 0.01d0)
            allocate(mw%BN_AxInd(nN), mw%BN_TanInd(nN), mw%BN_Vrel(nN), mw%BN_alpha(nN), mw%BN_phi(nN), mw%BN_Re(nN), &
                     mw%BN_UrelWind_s(3,nN), mw%BN_Cl_Static(nN), mw%BN_Cd_Static(nN), mw%BN_Cm_Static(nN), mw%BN_Cpmin(nN), &
                     mw%BN_Cl(nN), mw%BN_Cd(nN), mw%BN_Cm(nN), mw%BN_Cx(nN), mw%BN_Cy(nN))
            mw%BN_AxInd = 7; mw%BN_TanInd = 7; mw%BN_alpha = 7; mw%BN_phi = 7; mw%BN_Re = 7; mw%BN_UrelWind_s = 7
            mw%BN_Cl_Static = 7; mw%BN_Cd_Static = 7; mw%BN_Cm_Static = 7; mw%BN_Cl = 7; mw%BN_Cd = 7; mw%BN_Cm = 7
            mw%BN_Cx = 7; mw%BN_Cy = 7
            call fill(mw%BN_Vrel, 0.5d0, 60.0d0); call fill(mw%BN_Cpmin, -6.0d0, 0.0d0)   ! RotCavtCrit's FVW inputs
            end associate
            allocate(w%m%FVW_y%W(iW)%Vind(3,nN))
            do j = 1, nN
               w%m%FVW_y%W(iW)%Vind(:,j) = [ur(0.5d0, 60.0d0), ur(-1.5d0, 1.5d0), ur(-0.5d0, 1.5d0)]
            end do
            w%x%FVW%UA(iW)%s = ur(-0.1d0, 0.1d0); w%xd%FVW%UA(iW)%s = ur(-0.1d0, 0.1d0); w%os%FVW%UA(iW)%s = ur(-0.1d0, 0.1d0)
         end do
      end do
   end subroutine make_world
   ! ================================================================= the routines (pin / port), per rotor where the pin is
   subroutine call_ref(r, w)
      integer, intent(in) :: r
      type(World), intent(inout) :: w
      integer :: iR
      call ro_cap_reset()
      select case (r)
      case (1)
         do iR = 1, size(w%p%rotors)
            call SetOutputsFromBEMT_ref(w%p%rotors(iR), w%u%rotors(iR), w%m%rotors(iR), w%y%rotors(iR))
         end do
      case (2)
         do iR = 1, size(w%p%rotors)
            if (w%p%rotors(iR)%TwrAero /= TwrAero_none) &   ! RotCalcOutput:2475
               call ADTwr_CalcOutput_ref(w%p%rotors(iR), w%u%rotors(iR), w%inflow(iR), w%m%rotors(iR), w%y%rotors(iR), w%es, w%em)
         end do
      case (3)
         do iR = 1, size(w%p%rotors)
            call RotCalcNacelleDrag_ref(w%u%rotors(iR), w%p%rotors(iR), w%m%rotors(iR), w%y%rotors(iR), w%inflow(iR), w%es, w%em)
         end do
      case (4)
         call SetOutputsFromFVW_ref(tnow, w%u, w%p, w%os, w%x, w%xd, w%m, w%y, w%es, w%em)
      case (5)
         call RotCavtCrit_ref(w%u, w%p, w%m, w%es, w%em)
      end select
      w%caph = ro_cap_hash(); w%capl = ro_cap_len()
   end subroutine
   subroutine call_port(r, w)
      integer, intent(in) :: r
      type(World), intent(inout) :: w
      integer :: iR
      call ro_cap_reset()
      select case (r)
      case (1)
         do iR = 1, size(w%p%rotors)
            if (.not. SetOutputsFromBEMT_ofk(w%p%rotors(iR), w%u%rotors(iR), w%m%rotors(iR), w%y%rotors(iR))) w%es = -99
         end do
      case (2)
         do iR = 1, size(w%p%rotors)
            if (w%p%rotors(iR)%TwrAero /= TwrAero_none) &
               call ADTwr_CalcOutput_ofk(w%p%rotors(iR), w%u%rotors(iR), w%inflow(iR), w%m%rotors(iR), w%y%rotors(iR), w%es, w%em)
         end do
      case (3)
         do iR = 1, size(w%p%rotors)
            call RotCalcNacelleDrag_ofk(w%u%rotors(iR), w%p%rotors(iR), w%m%rotors(iR), w%y%rotors(iR), w%inflow(iR), w%es, w%em)
         end do
      case (4)
         call SetOutputsFromFVW_ofk(tnow, w%u, w%p, w%os, w%x, w%xd, w%m, w%y, w%es, w%em)
      case (5)
         call RotCavtCrit_ofk(w%u, w%p, w%m, w%es, w%em)
      end select
      w%caph = ro_cap_hash(); w%capl = ro_cap_len()
   end subroutine
   ! ================================================================= comparison (every output of the state)
   subroutine cmpa(tag, a, b, nd)   ! allocatable fields: allocation status, then size, then values
      character(*), intent(in) :: tag
      real(ReKi), allocatable, intent(in) :: a(:), b(:)
      integer, intent(inout) :: nd
      if (allocated(a) .neqv. allocated(b)) then
         print '(a,2l2)', '    '//tag//': allocated ', allocated(a), allocated(b); nd = nd + 1
      else if (allocated(a)) then
         call cmp1(tag, a, b, nd)
      end if
   end subroutine cmpa
   subroutine cmp1(tag, a, b, nd)
      character(*), intent(in) :: tag
      real(ReKi), intent(in) :: a(:), b(:)
      integer, intent(inout) :: nd
      integer :: i, d
      real(ReKi) :: mx, e
      if (dump .and. .not. compare_ref .and. size(b) > 0) write(iu) b
      d = 0
      if (size(a) /= size(b)) then
         print '(a,i0,a,i0)', '    '//tag//': size ', size(a), ' vs ', size(b); nd = nd + 1; return
      end if
      if (isdev .and. rtol > 0) then
         mx = 0
         do i = 1, size(a)
            if (abs(a(i)) <= huge(a(i))) mx = max(mx, abs(a(i)))
         end do
         do i = 1, size(a)
            if (transfer(a(i), 0_IK) == transfer(b(i), 0_IK)) cycle
            if (a(i) /= a(i) .and. b(i) /= b(i)) cycle
            if (abs(a(i)) > huge(a(i)) .or. abs(b(i)) > huge(b(i)) .or. a(i) /= a(i) .or. b(i) /= b(i)) then
               d = d + 1; cycle
            end if
            e = abs(a(i) - b(i)) / max(mx, tiny(mx))
            worst_dev = max(worst_dev, e)
            if (e > rtol) d = d + 1
         end do
      else
         do i = 1, size(a)
            if (transfer(a(i), 0_IK) == transfer(b(i), 0_IK)) cycle
            if (a(i) /= a(i) .and. b(i) /= b(i)) then   ! both NaN, other sign/payload: counted, not a failure
               if (.not. compare_ref) nnanbits = nnanbits + 1
               cycle
            end if
            d = d + 1
         end do
      end if
      if (d > 0 .and. info) write(*,'(4x,a,a,i0,a,i0)') trim(tag), ': ', d, ' of ', size(a)
      nd = nd + d
   end subroutine
   subroutine cmp2(tag, a, b, nd)
      character(*), intent(in) :: tag
      real(ReKi), intent(in) :: a(:,:), b(:,:)
      integer, intent(inout) :: nd
      call cmp1(tag, reshape(a, [size(a)]), reshape(b, [size(b)]), nd)
   end subroutine
   subroutine cmpi(tag, a, b, nd)
      character(*), intent(in) :: tag
      integer(8), intent(in) :: a, b
      integer, intent(inout) :: nd
      if (dump .and. .not. compare_ref) write(iu) b
      if (a /= b) then
         nd = nd + 1
         if (info) write(*,'(4x,a,a,i0,a,i0)') trim(tag), ': ', a, ' vs ', b
      end if
   end subroutine
   integer function compare(a, b) result(nd)
      type(World), intent(in) :: a, b
      integer :: iR, k, iW, j
      nd = 0
      call cmpi('ErrStat', int(a%es, 8), int(b%es, 8), nd)
      if (a%em /= b%em) then
         nd = nd + 1
         if (info) write(*,'(4x,a/6x,a/6x,a)') 'ErrMsg', trim(a%em), trim(b%em)
      end if
      call cmpi('WrScr hash', int(a%caph, 8), int(b%caph, 8), nd)
      call cmpi('WrScr length', int(a%capl, 8), int(b%capl, 8), nd)
      do iR = 1, size(a%p%rotors)
         associate(ma => a%m%rotors(iR), mb => b%m%rotors(iR), ya => a%y%rotors(iR), yb => b%y%rotors(iR))
         do k = 1, size(ya%BladeLoad)
            call cmp2('BladeLoad%Force', ya%BladeLoad(k)%Force, yb%BladeLoad(k)%Force, nd)
            call cmp2('BladeLoad%Moment', ya%BladeLoad(k)%Moment, yb%BladeLoad(k)%Moment, nd)
         end do
         call cmp2('TowerLoad%Force', ya%TowerLoad%Force, yb%TowerLoad%Force, nd)
         call cmp2('TowerLoad%Moment', ya%TowerLoad%Moment, yb%TowerLoad%Moment, nd)
         call cmp2('NacelleLoad%Force', ya%NacelleLoad%Force, yb%NacelleLoad%Force, nd)
         call cmp2('NacelleLoad%Moment', ya%NacelleLoad%Moment, yb%NacelleLoad%Moment, nd)
         call cmp2('m%X', ma%X, mb%X, nd); call cmp2('m%Y', ma%Y, mb%Y, nd); call cmp2('m%Z', ma%Z, mb%Z, nd)
         call cmp2('m%M', ma%M, mb%M, nd); call cmp2('m%Mx', ma%Mx, mb%Mx, nd); call cmp2('m%My', ma%My, mb%My, nd)
         call cmp2('m%Mz', ma%Mz, mb%Mz, nd)
         call cmp1('m%W_Twr', ma%W_Twr, mb%W_Twr, nd); call cmp1('m%X_Twr', ma%X_Twr, mb%X_Twr, nd)
         call cmp1('m%Y_Twr', ma%Y_Twr, mb%Y_Twr, nd)
         call cmp2('m%SigmaCavit', ma%SigmaCavit, mb%SigmaCavit, nd)
         call cmp2('m%SigmaCavitCrit', ma%SigmaCavitCrit, mb%SigmaCavitCrit, nd)
         call cmpi('m%CavitWarnSet', int(count(ma%CavitWarnSet .neqv. mb%CavitWarnSet), 8), 0_8, nd)
         call cmpa('m%NacDragF', ma%NacDragF, mb%NacDragF, nd); call cmpa('m%NacDragM', ma%NacDragM, mb%NacDragM, nd)
         call cmpa('m%NacFi', ma%NacFi, mb%NacFi, nd); call cmpa('m%NacMi', ma%NacMi, mb%NacMi, nd)
         end associate
      end do
      do iW = 1, size(a%m%FVW%W)
         associate(wa => a%m%FVW%W(iW), wb => b%m%FVW%W(iW))
         call cmp1('BN_AxInd', wa%BN_AxInd, wb%BN_AxInd, nd); call cmp1('BN_TanInd', wa%BN_TanInd, wb%BN_TanInd, nd)
         call cmp1('BN_Vrel', wa%BN_Vrel, wb%BN_Vrel, nd); call cmp1('BN_alpha', wa%BN_alpha, wb%BN_alpha, nd)
         call cmp1('BN_phi', wa%BN_phi, wb%BN_phi, nd); call cmp1('BN_Re', wa%BN_Re, wb%BN_Re, nd)
         call cmp2('BN_UrelWind_s', wa%BN_UrelWind_s, wb%BN_UrelWind_s, nd)
         call cmp1('BN_Cl_Static', wa%BN_Cl_Static, wb%BN_Cl_Static, nd); call cmp1('BN_Cd_Static', wa%BN_Cd_Static, wb%BN_Cd_Static, nd)
         call cmp1('BN_Cm_Static', wa%BN_Cm_Static, wb%BN_Cm_Static, nd); call cmp1('BN_Cpmin', wa%BN_Cpmin, wb%BN_Cpmin, nd)
         call cmp1('BN_Cl', wa%BN_Cl, wb%BN_Cl, nd); call cmp1('BN_Cd', wa%BN_Cd, wb%BN_Cd, nd); call cmp1('BN_Cm', wa%BN_Cm, wb%BN_Cm, nd)
         call cmp1('BN_Cx', wa%BN_Cx, wb%BN_Cx, nd); call cmp1('BN_Cy', wa%BN_Cy, wb%BN_Cy, nd)
         do j = 1, size(wa%u_UA, 1)
            call cmp1('u_UA', [wa%u_UA(j,1)%alpha, wa%u_UA(j,1)%U, wa%u_UA(j,1)%Re, wa%u_UA(j,1)%v_ac], &
                              [wb%u_UA(j,1)%alpha, wb%u_UA(j,1)%U, wb%u_UA(j,1)%Re, wb%u_UA(j,1)%v_ac], nd)
         end do
         call cmp1('y_UA', [wa%y_UA%Cl, wa%y_UA%Cd, wa%y_UA%Cm], [wb%y_UA%Cl, wb%y_UA%Cd, wb%y_UA%Cm], nd)
         call cmpi('m_UA%ncall', int(wa%m_UA%ncall, 8), int(wb%m_UA%ncall, 8), nd)
         end associate
      end do
   end function
   ! ================================================================= one case: every routine, ref twice + 4 variants
   subroutine run_case(c)
      type(Cfg), intent(in) :: c
      type(World) :: w0, ra, rb, pw
      integer :: r, v, nd, ncfail
      integer(c_long_long) :: s0
      integer(8) :: rng_save
      call make_world(c, w0)
      call special(c%name, w0)
      rng_save = rng
      ncase = ncase + 1
      ncfail = 0
      do r = 1, NR_
         if (r == 4 .and. c%wake /= WakeMod_FVW) cycle
         ra = w0; call call_ref(r, ra)
         rb = w0; call call_ref(r, rb)
         compare_ref = .true.; isdev = .false.
         nd = compare(ra, rb)
         nrefref = nrefref + nd
         if (nd > 0) write(*,'(a,a,a,a,a,i0)') 'case ', trim(c%name), ' routine ', trim(RNAME(r)), ': ref vs ref differences ', nd
         compare_ref = .false.
         do v = 1, NV
            call ofk_ro_set_variant(int(VMODE(v), c_int), VNMIN(v))
            isdev = VNMIN(v) > 0
            s0 = ofk_ro_stats()
            pw = w0; call call_port(r, pw)
            if (.not. isdev .and. ofk_ro_stats() /= s0) nserial_dev = nserial_dev + 1
            nd = compare(ra, pw)
            if (v == 1) ncall(r) = ncall(r) + 1
            if (nd > 0) then
               write(*,'(a,a,a,a,a,a,a,i0)') 'case ', trim(c%name), ' routine ', trim(RNAME(r)), ' variant ', trim(VNAME(v)), &
                    ': differing values ', nd
               ndiff_total = ndiff_total + nd
               ncfail = ncfail + 1
            end if
         end do
         call ofk_ro_set_variant(-1_c_int, -1_c_long_long)
      end do
      if (ncfail > 0) nfail = nfail + 1
      if (info) write(*,'(a,a,a,i0,a,i0)') 'case ', trim(c%name), ' ErrStat(cavit) ', rb%es, ' WrScr bytes ', rb%capl
      rng = rng_save
   end subroutine
   ! ================================================================= case configurations
   subroutine random_cfg(c, i)
      type(Cfg), intent(out) :: c
      integer, intent(in) :: i
      integer :: s, k
      real(8) :: dummy
      write(c%name, '(a,i0)') 'random_', i
      do k = 1, 6          ! decorrelate the first draws of consecutive seeds (Park-Miller)
         dummy = rnd()
      end do
      s = mod(i, 4)
      select case (s)
      case (0)      ! 5MW (ad_5MW_*: 3 x 19, 11 tower nodes)
         c%nR = 1; c%nBl = 3; c%nNd = 19; c%nTw = 11; c%mhk = 0
      case (1)      ! AWT27 (2 x 12)
         c%nR = 1; c%nBl = 2; c%nNd = 12; c%nTw = 9; c%mhk = 0
      case (2)      ! MHK_RM1 (2 x 32, 13 tower nodes, MHK 1)
         c%nR = 1; c%nBl = 2; c%nNd = 32; c%nTw = 13; c%mhk = 1
      case default  ! random sizes, 1-2 rotors
         c%nR = irand(1, 2); c%nBl = irand(1, 4); c%nNd = irand(1, 40); c%nTw = irand(0, 20); c%mhk = irand(0, 2)
      end select
      c%wake = merge(WakeMod_FVW, WakeMod_BEMT, rnd() < 0.35d0)
      if (rnd() < 0.08d0) c%wake = WakeMod_none
      c%bem = merge(BEMMod_2D, 0, rnd() < 0.5d0)
      c%twrAero = irand(0, 2)
      c%ua = rnd() < 0.5d0
      c%cavit = rnd() < 0.7d0
      c%afiErr = merge(1, 0, rnd() < 0.3d0)
   end subroutine
   subroutine fixed_cases()
      type(Cfg) :: c
      rng = 77_8
      call fx('l0_ro_bemt_2d_5mw',      nR=1, nBl=3, nNd=19, nTw=11, wake=1, bem=BEMMod_2D)
      call fx('l0_ro_bemt_other_5mw',   nR=1, nBl=3, nNd=19, nTw=11, wake=1, bem=0)
      call fx('l0_ro_bemt_2d_rm1',      nR=1, nBl=2, nNd=32, nTw=13, wake=1, bem=BEMMod_2D, mhk=1)
      call fx('l0_ro_twr_viv',          nR=1, nBl=3, nNd=19, nTw=11, wake=1, twr=2)
      call fx('l0_ro_twr_none',         nR=1, nBl=3, nNd=19, nTw=11, wake=1, twr=0)
      call fx('l0_ro_twr_zero_wind',    nR=1, nBl=2, nNd=4, nTw=6, wake=1)
      call fx('l0_ro_twr_one_node',     nR=1, nBl=1, nNd=1, nTw=1, wake=1)
      call fx('l0_ro_nac_angles',       nR=1, nBl=2, nNd=4, nTw=3, wake=1)
      call fx('l0_ro_nac_neg_angles',   nR=1, nBl=2, nNd=4, nTw=3, wake=1)
      call fx('l0_ro_nac_zero_wind',    nR=1, nBl=2, nNd=4, nTw=3, wake=1)
      call fx('l0_ro_nac_wrap',         nR=1, nBl=2, nNd=4, nTw=3, wake=1)
      call fx('l0_ro_sp_nac_fused',     nR=1, nBl=2, nNd=4, nTw=3, wake=1)
      call fx('l0_ro_nac_unalloc',      nR=1, nBl=2, nNd=4, nTw=3, wake=1)
      call fx('l0_ro_nac_badsize',      nR=1, nBl=2, nNd=4, nTw=3, wake=1)
      call fx('l0_ro_cavit_bemt',       nR=1, nBl=3, nNd=19, nTw=11, wake=1)
      call fx('l0_ro_cavit_fvw',        nR=1, nBl=3, nNd=19, nTw=11, wake=3)
      call fx('l0_ro_cavit_wake0',      nR=1, nBl=3, nNd=19, nTw=11, wake=0)
      call fx('l0_ro_cavit_off_rotor1', nR=2, nBl=3, nNd=8, nTw=5, wake=1)
      call fx('l0_ro_cavit_vrel0_mid',  nR=2, nBl=3, nNd=8, nTw=5, wake=1)
      call fx('l0_ro_cavit_vrel0_fvw',  nR=1, nBl=3, nNd=8, nTw=5, wake=3)
      call fx('l0_ro_cavit_tol_in',     nR=1, nBl=2, nNd=5, nTw=3, wake=1)
      call fx('l0_ro_cavit_tol_neg',    nR=1, nBl=2, nNd=5, nTw=3, wake=1)
      call fx('l0_ro_cavit_tol_out',    nR=1, nBl=2, nNd=5, nTw=3, wake=1)
      call fx('l0_ro_matmul_order',     nR=1, nBl=2, nNd=6, nTw=3, wake=1, bem=BEMMod_2D)
      call fx('l0_ro_cavit_equal',      nR=1, nBl=2, nNd=6, nTw=3, wake=1)
      call fx('l0_ro_cavit_all_warn',   nR=1, nBl=2, nNd=6, nTw=3, wake=1)
      call fx('l0_ro_fvw_mhk0',         nR=1, nBl=3, nNd=19, nTw=11, wake=3, mhk=0)
      call fx('l0_ro_fvw_mhk1',         nR=1, nBl=2, nNd=32, nTw=13, wake=3, mhk=1)
      call fx('l0_ro_fvw_mhk2_ua',      nR=1, nBl=2, nNd=32, nTw=4, wake=3, mhk=2, ua=.true.)
      call fx('l0_ro_fvw_ua',           nR=2, nBl=3, nNd=10, nTw=5, wake=3, ua=.true.)
      call fx('l0_ro_fvw_errors',       nR=1, nBl=3, nNd=10, nTw=5, wake=3, ua=.true., afi=1)
      call fx('l0_ro_fvw_mhk_cancel',   nR=1, nBl=2, nNd=8, nTw=3, wake=3, mhk=1)
      call fx('l0_ro_order',            nR=1, nBl=2, nNd=32, nTw=13, wake=1, bem=BEMMod_2D, mhk=1)
      call fx('l0_ro_mixed_kind',       nR=1, nBl=3, nNd=19, nTw=11, wake=3, mhk=1, ua=.true.)
      call fx('l0_ro_mixed_kind_bemt',  nR=1, nBl=3, nNd=19, nTw=11, wake=1, bem=0)
      call fx('l0_ro_nonfinite',        nR=1, nBl=3, nNd=12, nTw=8, wake=3, mhk=1, ua=.true.)
      call fx('l0_ro_nonfinite_bemt',   nR=1, nBl=3, nNd=12, nTw=8, wake=1, bem=BEMMod_2D)
      call fx('l0_ro_signed_zero',      nR=1, nBl=3, nNd=12, nTw=8, wake=1, bem=0)
      call fx('l0_ro_signed_zero_fvw',  nR=1, nBl=3, nNd=12, nTw=8, wake=3, mhk=1)
      call fx('l0_ro_two_rotors_fvw',   nR=2, nBl=3, nNd=19, nTw=11, wake=3, mhk=1, ua=.true.)
      call fx('l0_ro_empty',            nR=1, nBl=0, nNd=0, nTw=0, wake=3)
      call fx('l0_ro_empty_bemt',       nR=1, nBl=0, nNd=0, nTw=0, wake=1)
   contains
      subroutine fx(name, nR, nBl, nNd, nTw, wake, bem, mhk, twr, ua, afi)
         character(*), intent(in) :: name
         integer, intent(in) :: nR, nBl, nNd, nTw, wake
         integer, intent(in), optional :: bem, mhk, twr, afi
         logical, intent(in), optional :: ua
         if (.not. want(name)) return
         c = Cfg()
         c%name = name; c%nR = nR; c%nBl = nBl; c%nNd = nNd; c%nTw = nTw; c%wake = wake
         if (present(bem)) c%bem = bem
         if (present(mhk)) c%mhk = mhk
         if (present(twr)) c%twrAero = twr
         if (present(ua)) c%ua = ua
         if (present(afi)) c%afiErr = afi
         call run_case(c)
      end subroutine
   end subroutine fixed_cases
   ! ================================================================= edge values of the fixed cases
   subroutine special(name, w)
      character(*), intent(in) :: name
      type(World), intent(inout) :: w
      integer :: iR, k, j, iW
      real(ReKi) :: tol, nan, inf
      real(R8Ki) :: dnan, dinf
      type(World) :: tmp
      tol = 100.0_ReKi * epsilon(1.0_ReKi) / 2.0_ReKi
      nan = transfer(-1_IK, 0.0_ReKi); inf = huge(1.0_ReKi); inf = inf * 2
      dnan = transfer(-1_8, 0.0_R8Ki); dinf = huge(1.0_R8Ki); dinf = dinf * 2
      select case (trim(name))
      case ('l0_ro_twr_zero_wind')
         associate(p => w%p%rotors(1), u => w%u%rotors(1), fl => w%inflow(1))
         fl%Tower%InflowVel = u%TowerMotion%TranslationVel           ! V_rel = 0 at every node: W = 0, q = 0
         fl%Tower%InflowVel(1,2) = fl%Tower%InflowVel(1,2) + 1       ! node 2: V along x only
         u%TowerMotion%Orientation(:,:,3) = 0; u%TowerMotion%Orientation(3,3,3) = -1   ! node 3: xTower = yTower = 0
         p%TwrCd(4) = 0; p%TwrDiam(5) = -0.0_ReKi
         u%TowerMotion%Orientation(1,:,6) = [-0.5_R8Ki, -0.25_R8Ki, -0.75_R8Ki]   ! node 6: V = 0, products -0: DOT_PRODUCT's +0
         end associate
      case ('l0_ro_nac_angles', 'l0_ro_nac_neg_angles')   ! yaw = +-pi, tilt = +-0, atan2 of a -0 wind component
         associate(u => w%u%rotors(1), fl => w%inflow(1))
         u%NacelleMotion%Orientation(:,:,1) = 0
         u%NacelleMotion%Orientation(1,1,1) = -1
         if (name == 'l0_ro_nac_neg_angles') then
            u%NacelleMotion%Orientation(1,2,1) = -0.0_R8Ki; u%NacelleMotion%Orientation(1,3,1) = -0.0_R8Ki
         end if
         u%NacelleMotion%Orientation(2,2,1) = -1; u%NacelleMotion%Orientation(3,3,1) = 1
         u%NacelleMotion%TranslationVel(:,1) = 0
         fl%InflowOnNacelle(:,1) = [-7.0_ReKi, 0.0_ReKi, 1.0_ReKi]
         if (name == 'l0_ro_nac_neg_angles') fl%InflowOnNacelle(2,1) = -0.0_ReKi
         end associate
      case ('l0_ro_nac_zero_wind')
         w%inflow(1)%InflowOnNacelle(:,1) = w%u%rotors(1)%NacelleMotion%TranslationVel(:,1)
      case ('l0_ro_nac_wrap')    ! totalAngle near +-pi and exactly 0 after MPi2Pi; yaw from a rotated DCM
         associate(u => w%u%rotors(1), fl => w%inflow(1))
         u%NacelleMotion%Orientation(1,1,1) = cos(3.0_R8Ki); u%NacelleMotion%Orientation(1,2,1) = sin(3.0_R8Ki)
         u%NacelleMotion%Orientation(1,3,1) = -0.25_R8Ki
         u%NacelleMotion%TranslationVel(:,1) = 0
         fl%InflowOnNacelle(:,1) = [real(cos(-3.1_R8Ki), ReKi), real(sin(-3.1_R8Ki), ReKi), 0.0_ReKi] * 9
         end associate
      case ('l0_ro_nac_unalloc')    ! as AD_Init leaves them: the pin allocates on assignment (:8469-8472)
         deallocate(w%m%rotors(1)%NacDragF, w%m%rotors(1)%NacDragM, w%m%rotors(1)%NacFi, w%m%rotors(1)%NacMi)
      case ('l0_ro_nac_badsize')    ! allocated with another size: assignment reallocates to 3
         associate(m => w%m%rotors(1))
         deallocate(m%NacDragF, m%NacDragM, m%NacFi, m%NacMi)
         allocate(m%NacDragF(5), m%NacDragM(1), m%NacFi(0), m%NacMi(2))
         m%NacDragF = 7; m%NacDragM = 7; m%NacMi = 7
         end associate
      case ('l0_ro_sp_nac_fused')   ! libgfortran matmul(transpose(O), force) fused vs plain, visible in SP (mutations 27, 50):
         ! yaw = tilt = 0 (O(1,2) = O(1,3) = 0), force = (f0, f1, +0); O(2,1) ~ -f0/f1 makes NacDragF(1) = f0 + O(2,1)*f1
         ! cancel to ~1e-6 of its terms, so the rounding of the k = 2 product survives the rounding to float. Values from a
         ! search over a float emulation of the pin's nacelle drag (glibc atan2f/cosf/sinf through ctypes).
         associate(p => w%p%rotors(1), u => w%u%rotors(1), fl => w%inflow(1))
         p%AirDens = 1.225_ReKi; p%NacArea = [9.0_ReKi, 7.5_ReKi, 6.0_ReKi]; p%NacCd = [1.0_ReKi, 0.8_ReKi, 0.6_ReKi]
         u%NacelleMotion%Orientation(:,:,1) = 0
         u%NacelleMotion%Orientation(1,1,1) = 1; u%NacelleMotion%Orientation(2,1,1) = -3.578941685570132_R8Ki
         u%NacelleMotion%Orientation(2,2,1) = 1; u%NacelleMotion%Orientation(3,3,1) = 1
         u%NacelleMotion%TranslationVel(:,1) = 0
         fl%InflowOnNacelle(:,1) = [real(4.118819236755371d0, ReKi), real(1.150848388671875d0, ReKi), 0.0_ReKi]
         end associate
      case ('l0_ro_cavit_bemt', 'l0_ro_cavit_fvw', 'l0_ro_cavit_all_warn')   ! cavitation at some nodes, deep and shallow
         do iR = 1, size(w%p%rotors)
            w%p%rotors(iR)%CavitCheck = .true.
            do k = 1, w%p%rotors(iR)%NumBlades
               do j = 1, w%p%rotors(iR)%NumBlNds
                  if (mod(j + k, 3) == 0 .or. name == 'l0_ro_cavit_all_warn') then
                     w%m%rotors(iR)%BEMT_y%Cpmin(j,k) = -1.0e5_ReKi; w%m%FVW%W(w%p%FVW%Bld2Wings(iR,k))%BN_Cpmin(j) = -1.0e5_ReKi
                  end if
                  w%u%rotors(iR)%BladeMotion(k)%Position(3,j) = -real(j, ReKi) * 1.5_ReKi
               end do
            end do
            if (name == 'l0_ro_cavit_all_warn') w%m%rotors(iR)%CavitWarnSet = .false.
         end do
      case ('l0_ro_matmul_order')      ! products 1, -1, 2^-60: the k order of MATMUL(v, O) decides 2^-60 vs 0 (also in SP)
         associate(p => w%p%rotors(1), m => w%m%rotors(1))
         p%AirDens = 2
         do k = 1, p%NumBlades
            do j = 1, p%NumBlNds, 2
               m%BEMT_y%Vrel(j,k) = 1; p%BEMT%chord(j,k) = 1
               m%BEMT_y%cx(j,k) = 1; m%BEMT_y%cy(j,k) = 1; m%BEMT_y%cz(j,k) = 2.0_ReKi**(-30)
               m%orientationAnnulus(:,1 + mod(j, 3),j,k) = [1.0_R8Ki, 1.0_R8Ki, 2.0_R8Ki**(-30)]
            end do
         end do
         end associate
      case ('l0_ro_fvw_mhk_cancel')    ! buoyancy +2^30, inertia -2^30, small matmul: the double sum order decides (also SP)
         associate(m => w%m%rotors(1))
         do k = 1, w%p%rotors(1)%NumBlades
            do j = 1, w%p%rotors(1)%NumBlNds, 2
               m%BladeBuoyLoad(k)%Force(:,j) = 2.0_ReKi**30; m%BlFI(:,j,k) = -2.0_ReKi**30; m%BlFA(:,j,k) = 0   ! SP: no large last term
               m%BladeBuoyLoad(k)%Moment(:,j) = -2.0_ReKi**30; m%BlMA(:,j,k) = 2.0_ReKi**30
               w%m%FVW_y%W(w%p%FVW%Bld2Wings(1,k))%Vind(1,j) = 1.0e-3_ReKi   ! Vrel: tiny loads
            end do
         end do
         end associate
      case ('l0_ro_cavit_equal')       ! SigmaCavitCrit == SigmaCavit exactly at every node: no warning (strict <)
         w%p%rotors(1)%CavitCheck = .true.; w%m%rotors(1)%CavitWarnSet = .false.
         tmp = w
         call RotCavtCrit_ref(tmp%u, tmp%p, tmp%m, tmp%es, tmp%em)
         w%m%rotors(1)%BEMT_y%Cpmin = -tmp%m%rotors(1)%SigmaCavitCrit
      case ('l0_ro_cavit_off_rotor1')
         w%p%rotors(1)%CavitCheck = .false.; w%p%rotors(2)%CavitCheck = .true.
         w%m%rotors(1)%BEMT_y%Vrel(3,1) = 0   ! not checked: no error
      case ('l0_ro_cavit_vrel0_mid')
         w%p%rotors(:)%CavitCheck = .true.
         w%m%rotors(2)%BEMT_y%Cpmin = -1.0e5_ReKi
         w%m%rotors(2)%CavitWarnSet = .false.
         w%m%rotors(2)%BEMT_y%Vrel(5,2) = -0.0_ReKi   ! rotor 2, blade 2, node 5: fatal; partial outputs
      case ('l0_ro_cavit_vrel0_fvw')
         w%p%rotors(1)%CavitCheck = .true.
         w%m%FVW%W(w%p%FVW%Bld2Wings(1,3))%BN_Vrel(2) = 0
         w%m%rotors(1)%BEMT_y%Cpmin = -1.0e5_ReKi; w%m%rotors(1)%CavitWarnSet = .false.
         do iW = 1, size(w%m%FVW%W)
            w%m%FVW%W(iW)%BN_Cpmin = -1.0e5_ReKi
         end do
      case ('l0_ro_cavit_tol_in')      ! |Vrel| = Tol: EqualRealNos true (<=)
         w%p%rotors(1)%CavitCheck = .true.; w%m%rotors(1)%BEMT_y%Vrel(4,2) = tol
      case ('l0_ro_cavit_tol_neg')
         w%p%rotors(1)%CavitCheck = .true.; w%m%rotors(1)%BEMT_y%Vrel(1,1) = -tol
      case ('l0_ro_cavit_tol_out')     ! just above Tol: no error, a huge SigmaCavitCrit
         w%p%rotors(1)%CavitCheck = .true.; w%m%rotors(1)%BEMT_y%Vrel(4,2) = nearest(tol, 1.0_ReKi)
         w%m%rotors(1)%BEMT_y%Vrel(2,1) = nearest(-tol, -1.0_ReKi)
      case ('l0_ro_fvw_errors')        ! warnings from all three library calls, in different nodes
         do iW = 1, size(w%m%FVW%W)
            w%m%FVW_y%W(iW)%Vind(3,2) = 1.6_ReKi + w%m%FVW%W(iW)%PitchAndTwist(2)   ! alpha > 1: AFI warning (overwrites ErrStat)
            w%m%FVW_y%W(iW)%Vind(1,4) = 2000                                     ! U > 1000: UA warning
         end do
         w%m%rotors(1)%DisturbedInflow(3,6,2) = -1000                            ! FVW_AeroOuts warning
         w%m%rotors(1)%DisturbedInflow(3,9,1) = -1000                            ! then AFI ok at the same node
      case ('l0_ro_mixed_kind', 'l0_ro_mixed_kind_bemt')   ! values that round differently in single precision (audit #7)
         do iR = 1, size(w%p%rotors)
            do k = 1, w%p%rotors(iR)%NumBlades
               w%m%rotors(iR)%orientationAnnulus(:,:,:,k) = w%m%rotors(iR)%orientationAnnulus(:,:,:,k) * (1.0_R8Ki + 1.0e-7_R8Ki)
               w%u%rotors(iR)%BladeMotion(k)%Orientation = w%u%rotors(iR)%BladeMotion(k)%Orientation * (1.0_R8Ki - 3.0e-8_R8Ki)
               w%m%rotors(iR)%BEMT_y%Vrel(:,k) = w%m%rotors(iR)%BEMT_y%Vrel(:,k) * 1234.567_ReKi
               w%u%rotors(iR)%BladeMotion(k)%Position = w%u%rotors(iR)%BladeMotion(k)%Position + 1234.567_ReKi
               w%u%rotors(iR)%BladeMotion(k)%TranslationDisp = w%u%rotors(iR)%BladeMotion(k)%TranslationDisp * 1.0e-3_R8Ki + 0.1_R8Ki
            end do
            w%u%rotors(iR)%TowerMotion%Orientation = w%u%rotors(iR)%TowerMotion%Orientation * (1.0_R8Ki + 7.0e-8_R8Ki)
            w%u%rotors(iR)%NacelleMotion%Orientation = w%u%rotors(iR)%NacelleMotion%Orientation * (1.0_R8Ki + 7.0e-8_R8Ki)
            if (allocated(w%m%rotors(iR)%BlFI)) w%m%rotors(iR)%BlFI = w%m%rotors(iR)%BlFI * 1.0e4_ReKi
            w%p%rotors(iR)%CavitCheck = .true.
         end do
      case ('l0_ro_nonfinite', 'l0_ro_nonfinite_bemt')
         associate(m => w%m%rotors(1), u => w%u%rotors(1), fl => w%inflow(1), p => w%p%rotors(1))
         m%BEMT_y%AOA(2,1) = inf; m%BEMT_y%cl(3,1) = nan; m%BEMT_y%Vrel(4,2) = inf; m%BEMT_y%cx(5,2) = -inf
         m%BEMT_y%Cmz(6,3) = nan
         m%orientationAnnulus(2,3,7,1) = dinf; m%orientationAnnulus(1,1,8,2) = dnan
         u%BladeMotion(2)%Orientation(3,1,9) = dinf
         fl%Tower%InflowVel(2,3) = nan; u%TowerMotion%Orientation(1,2,4) = dinf
         fl%InflowOnNacelle(1,1) = inf
         p%CavitCheck = .true.; m%BEMT_y%Cpmin(2,2) = nan
         if (allocated(m%BlFI)) m%BlFI(1,3,1) = inf
         if (allocated(m%BladeBuoyLoad)) m%BladeBuoyLoad(2)%Moment(3,5) = nan
         w%m%FVW_y%W(1)%Vind(1,2) = inf; w%m%FVW_y%W(2)%Vind(2,3) = nan
         end associate
      case ('l0_ro_signed_zero', 'l0_ro_signed_zero_fvw')   ! -0 coefficients; DCMs of +-0 and +-1 (matmul from +0)
         do iR = 1, size(w%p%rotors)
            associate(m => w%m%rotors(iR), u => w%u%rotors(iR))
            do k = 1, w%p%rotors(iR)%NumBlades
               do j = 1, w%p%rotors(iR)%NumBlNds
                  call pm_dcm(m%orientationAnnulus(:,:,j,k), j + k)
                  call pm_dcm(u%BladeMotion(k)%Orientation(:,:,j), j + 2 * k)
                  if (mod(j, 2) == 0) then
                     m%BEMT_y%cl(j,k) = -0.0_ReKi; m%BEMT_y%cd(j,k) = -0.0_ReKi; m%BEMT_y%cz(j,k) = -0.0_ReKi
                     m%BEMT_y%Cmx(j,k) = -0.0_ReKi; m%BEMT_y%AOA(j,k) = -0.0_ReKi
                  end if
                  if (mod(j, 3) == 0) m%BEMT_y%cx(j,k) = -0.0_ReKi
               end do
               if (allocated(m%BlFI)) then
                  m%BlFI(:,:,k) = -0.0_ReKi; m%BlFA(:,:,k) = 0.0_ReKi; m%BlMA(:,:,k) = -0.0_ReKi
                  m%BladeBuoyLoad(k)%Force = -0.0_ReKi; m%BladeBuoyLoad(k)%Moment = -0.0_ReKi
               end if
            end do
            do j = 1, size(u%TowerMotion%Orientation, 3)
               call pm_dcm(u%TowerMotion%Orientation(:,:,j), j)
            end do
            call pm_dcm(u%NacelleMotion%Orientation(:,:,1), 5)
            end associate
         end do
         do iW = 1, size(w%m%FVW_y%W)
            do j = 1, size(w%m%FVW_y%W(iW)%Vind, 2)
               if (mod(j, 2) == 0) w%m%FVW_y%W(iW)%Vind(2,j) = -0.0_ReKi      ! phi = -0
            end do
         end do
      end select
   end subroutine special
   subroutine pm_dcm(O, s)      ! a signed permutation pattern: entries in {-1, -0, +0, +1}
      real(R8Ki), intent(inout) :: O(3,3)
      integer, intent(in) :: s
      integer :: i, k
      do k = 1, 3
         do i = 1, 3
            O(i,k) = merge(-0.0_R8Ki, 0.0_R8Ki, mod(s + i + 2 * k, 2) == 0)
         end do
      end do
      O(1,1 + mod(s, 3)) = merge(-1.0_R8Ki, 1.0_R8Ki, mod(s, 2) == 0)
      O(2,1 + mod(s + 1, 3)) = 1.0_R8Ki
      O(3,1 + mod(s + 2, 3)) = merge(1.0_R8Ki, -1.0_R8Ki, mod(s, 4) < 2)
   end subroutine
   ! ================================================================= timing (OFK_L0_PERF=1)
   subroutine perf_main()
      type(Cfg) :: c
      integer :: s, r, rep
      character(24) :: sname(4)
      sname = [character(24) :: '5MW (3x19, 11 twr)', 'AWT27 (2x12, 9 twr)', 'RM1 (2x32, 13 twr, MHK)', 'large (3x100, 50 twr)']
      rep = env_int('OFK_L0_PERF_REP', 2000)
      info = .false.; dump = .false.
      write(*,'(a,i0)') 'perf: microseconds per call, best of 5 x calls ', rep
      do s = 1, 4
         rng = 99_8 + s
         c = Cfg()
         select case (s)
         case (1); c%nBl = 3; c%nNd = 19; c%nTw = 11
         case (2); c%nBl = 2; c%nNd = 12; c%nTw = 9
         case (3); c%nBl = 2; c%nNd = 32; c%nTw = 13; c%mhk = 1
         case (4); c%nBl = 3; c%nNd = 100; c%nTw = 50
         end select
         c%cavit = .true.; c%ua = .true.
         do r = 1, NR_
            call perf_one(c, r, sname(s), rep)
         end do
      end do
   end subroutine
   subroutine perf_one(c0, r, sname, rep)
      type(Cfg), intent(in) :: c0
      integer, intent(in) :: r, rep
      character(*), intent(in) :: sname
      type(Cfg) :: c
      type(World) :: w0, w
      real(8) :: t(3)
      integer :: v, k, i
      integer(8) :: c1, c2, cr
      c = c0
      c%wake = merge(WakeMod_FVW, WakeMod_BEMT, r == 4)
      if (r == 1) c%bem = BEMMod_2D
      call make_world(c, w0)
      do v = 1, 3        ! pin, strict, fast (serial host path)
         if (v > 1) call ofk_ro_set_variant(int(v - 2, c_int), 0_c_long_long)
         t(v) = huge(1.0d0)
         do k = 1, 5
            w = w0
            call system_clock(c1, cr)
            do i = 1, rep
               if (v == 1) then
                  call call_ref(r, w)
               else
                  call call_port(r, w)
               end if
            end do
            call system_clock(c2)
            t(v) = min(t(v), real(c2 - c1, 8) / real(cr, 8) / rep * 1.0d6)
         end do
      end do
      call ofk_ro_set_variant(-1_c_int, -1_c_long_long)
      write(*,'(a,a24,1x,a6,3(1x,f10.3),a,i0)') 'perf ', sname, RNAME(r), t, '   (pin strict fast) ErrStat ', w%es
   end subroutine
end module l0_ro_mod

program l0_ro
   use l0_ro_mod
   call l0_main()
end program l0_ro

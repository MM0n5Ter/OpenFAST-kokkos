!> L0 differential test of unit wake-convection (tests/wake-convection/unit.md).
!! Every case runs the routine on copies of the same inputs four times: the pin (side 0), the pin again (side 1,
!! ref vs ref), the port in strict mode (side 2) and in fast mode (side 3). Outputs compared bit for bit (NaN = NaN
!! counted apart): the state x, the dxdt argument, m%dxdt, m%W(:)%{Vind,Vwnd}_{NW,FW}, m%r_wind, ErrStat, ErrMsg.
!! FakeGroundEffect's warnings go to stdout after a "@@G <case> <side>" marker; run_l0.sh compares them.
!! Env: OFK_L0_SEED (1), OFK_L0_CASES (300 random cases), OFK_L0_DUMP (file: port outputs, for R7).
program l0_wc
   use, intrinsic :: iso_c_binding, only: c_int
   use, intrinsic :: ieee_arithmetic, only: ieee_is_nan, ieee_value, ieee_quiet_nan, ieee_positive_inf
   use NWTC_Library
   use FVW_Types
   use l0_wc_stub, only: stub_fail
   use FVW_Subs_ref, only: Prop_r => PropagateWake, Ground_r => FakeGroundEffect, Pack_r => SetRequestedWindPoints, &
                           Unpack_r => DistributeRequestedWind_NWFW
   use FVW_Subs, only: Prop_p => PropagateWake, Ground_p => FakeGroundEffect, Pack_p => SetRequestedWindPoints, &
                       Unpack_p => DistributeRequestedWind_NWFW
   use wc_fvw_ref, only: CCSD_r => FVW_CalcContStateDeriv, Interp_r => FVW_ContStates_Interp, Euler_r => FVW_Euler1, &
                         RK4_r => FVW_RK4
   use wc_fvw_port, only: CCSD_p => FVW_CalcContStateDeriv, Interp_p => FVW_ContStates_Interp, Euler_p => FVW_Euler1, &
                          RK4_p => FVW_RK4
   implicit none
   interface
      subroutine ofk_set_mode(mm) bind(C, name='ofk_set_mode')
         import :: c_int
         integer(c_int), value :: mm
      end subroutine ofk_set_mode
   end interface
   integer, parameter :: IK = ReKi   ! an integer kind of ReKi's size (1_ReKi is valid Fortran, as the pin shows)
   character(*), parameter :: OPN(10) = [character(10) :: 'ccsd', 'euler', 'rk4', 'interp', 'propagate', 'ground', &
                                         'windpack', 'windunpk', 'prop2', 'interp_sh']

   type :: cfg_t
      integer :: nW = 1, nS(3) = [4, 3, 5], nNWMax = 6, nFWMax = 3, nNWFree = 6, nFWFree = 3, nNW = 4, nFW = 2
      integer :: iNWStart = 2, reg = 3, mhk = 0, nGrid = 0, nPnl = 0, tmode = 2, dalloc = 2
      ! tmode: t vs FreeWakeStart 1 below, 2 at, 3 above, 4 never free;  dalloc: CCSD dxdt arg 0 unallocated W,
      ! 1 W allocated without Eps, 2 everything allocated
      logical :: epsZero = .false., groundEdge = .false., badTimes = .false., wivFail = .false., errIn = .false.
      character(40) :: name = ''
   end type

   ! inputs of the current case
   type(FVW_ParameterType)       :: p
   type(FVW_ContinuousStateType) :: x0, d0, st0(2)
   type(FVW_MiscVarType)         :: m0
   type(FVW_InputType)           :: u0(1)
   type(FVW_DiscreteStateType)   :: xd
   type(FVW_ConstraintStateType) :: z
   type(FVW_OtherStateType)      :: os
   real(ReKi), allocatable       :: Vw0(:,:)
   real(DbKi)                    :: t0, times0(2), utimes(1)
   ! outputs of side 0
   type(FVW_ContinuousStateType) :: xR, dR
   type(FVW_MiscVarType)         :: mR
   integer(IntKi)                :: eR
   character(ErrMsgLen)          :: msgR
   ! bookkeeping
   integer(8) :: rng = 88172645463325252_8
   integer    :: nCase = 0, seed = 1, nRand = 300, dumpU = 0
   logical    :: doDump = .false.
   integer(8) :: nVal(0:3) = 0, nBad(0:3) = 0, nNaN(0:3) = 0, opCount(10) = 0
   real(R8Ki) :: worst(0:3) = 0
   character(256) :: env
   integer :: i, op, st
   type(cfg_t) :: c

   call NWTC_Init()
   call get_environment_variable('OFK_L0_SEED', env, status=st);  if (st == 0) read(env, *) seed
   call get_environment_variable('OFK_L0_CASES', env, status=st); if (st == 0) read(env, *) nRand
   call get_environment_variable('OFK_L0_DUMP', env, status=st)
   if (st == 0 .and. len_trim(env) > 0) then
      open(newunit=dumpU, file=trim(env), access='stream', form='unformatted', status='replace'); doDump = .true.
   endif
   rng = rng + 7919_8 * int(seed, 8)
   do i = 1, 8; op = int(rnd01()*2); enddo   ! discard correlated first draws

   ! ---------------- fixed cases (audit list C1-C27 of the card; names in the log)
   call fixed()
   ! ---------------- random cases
   do i = 1, nRand
      call random_cfg(c)
      op = 1 + int(rnd01()*10.0_R8Ki); op = min(op, 10)
      write(c%name, '(A,I0)') 'random_', i
      call run_case(c, op)
   enddo

   write(*, '(A,I0,A,I0)') 'L0 wake-convection: cases ', nCase, ', ReKi bytes ', ReKi
   write(*, '(A,10(1X,A,"=",I0))') 'ops:', (trim(OPN(i)), opCount(i), i = 1, 10)
   write(*, '(A,I0,A,I0,A,I0,A,ES10.3)') 'ref vs ref : values ', nVal(1), ' differing ', nBad(1), ' both-NaN ', nNaN(1), &
         ' worst ', worst(1)
   write(*, '(A,I0,A,I0,A,I0,A,ES10.3)') 'strict     : values ', nVal(2), ' differing ', nBad(2), ' both-NaN ', nNaN(2), &
         ' worst ', worst(2)
   write(*, '(A,I0,A,I0,A,I0,A,ES10.3)') 'fast       : values ', nVal(3), ' differing ', nBad(3), ' both-NaN ', nNaN(3), &
         ' worst ', worst(3)
   if (doDump) close(dumpU)
   if (nBad(1) + nBad(2) + nBad(3) == 0 .and. nVal(2) > 0) then
      write(*, '(A)') 'L0 VERDICT: PASS'
   else
      write(*, '(A)') 'L0 VERDICT: FAIL'
      call exit(1)
   endif

contains

   ! ------------------------------------------------------------------ random numbers (xorshift64*)
   real(R8Ki) function rnd01()
      rng = ieor(rng, ishft(rng, -12)); rng = ieor(rng, ishft(rng, 25)); rng = ieor(rng, ishft(rng, -27))
      rnd01 = real(ishft(rng * 2685821657736338717_8, -11), R8Ki) / 9007199254740992.0_R8Ki
      if (rnd01 < 0) rnd01 = rnd01 + 1.0_R8Ki
   end function
   integer function irnd(a, b)   ! uniform in a..b
      integer, intent(in) :: a, b
      irnd = a + min(int(rnd01() * (b - a + 1)), b - a)
   end function
   real(ReKi) function rr(a, b)
      real(R8Ki), intent(in) :: a, b
      rr = real(a + (b - a) * rnd01(), ReKi)
   end function
   subroutine fill3(a, lo, hi)
      real(ReKi), intent(inout) :: a(:,:,:)
      real(R8Ki), intent(in) :: lo, hi
      integer :: i, j, k
      do k = 1, size(a,3); do j = 1, size(a,2); do i = 1, size(a,1); a(i,j,k) = rr(lo, hi); enddo; enddo; enddo
   end subroutine
   subroutine fill2(a, lo, hi)
      real(ReKi), intent(inout) :: a(:,:)
      real(R8Ki), intent(in) :: lo, hi
      integer :: i, j
      do j = 1, size(a,2); do i = 1, size(a,1); a(i,j) = rr(lo, hi); enddo; enddo
   end subroutine

   ! ------------------------------------------------------------------ fixed cases
   subroutine fixed()
      type(cfg_t) :: c
      integer :: k, o
      ! K1 FVW_CalcContStateDeriv
      c = cfg_t(name='ccsd_regage');            call run_case(c, 1)                 ! C1
      c = cfg_t(name='ccsd_regconst', reg=1);   call run_case(c, 1)
      c = cfg_t(name='ccsd_regstretch', reg=2); call run_case(c, 1)
      c = cfg_t(name='ccsd_regbad', reg=7);     call run_case(c, 1)
      c = cfg_t(name='ccsd_frozen_one_row', nNWMax=6, nNWFree=5, nNW=6); call run_case(c, 1)   ! C4
      c = cfg_t(name='ccsd_frozen', nNWMax=9, nNWFree=3, nNW=8);         call run_case(c, 1)   ! C5
      c = cfg_t(name='ccsd_nofrozen', nNWMax=6, nNWFree=6);              call run_case(c, 1)   ! C6
      c = cfg_t(name='ccsd_means_lt22', nW=2, nNWMax=30, nNWFree=30, nNW=10); call run_case(c, 1) ! C7
      c = cfg_t(name='ccsd_means_gt22', nW=3, nNWMax=30, nNWFree=28, nNW=29); call run_case(c, 1)
      c = cfg_t(name='ccsd_nofw', nFWFree=0, nNWFree=6);                 call run_case(c, 1)   ! C8
      c = cfg_t(name='ccsd_nofw_frozen', nFWFree=0, nNWFree=2);          call run_case(c, 1)
      c = cfg_t(name='ccsd_nofw_nw1', nFWFree=0, nNW=1);                 call run_case(c, 1)
      c = cfg_t(name='ccsd_nfwmax0', nFWMax=0, nFWFree=0, nFW=0);        call run_case(c, 1)   ! C9
      c = cfg_t(name='ccsd_inactive_rows', nNWMax=9, nNW=2, nFWMax=6, nFW=1); call run_case(c, 1) ! C10
      c = cfg_t(name='ccsd_eps_fullrange', nNW=2, epsZero=.true.);       call run_case(c, 1)   ! C11
      c = cfg_t(name='ccsd_eps_fullrange_const', nNW=2, epsZero=.true., reg=1); call run_case(c, 1)
      c = cfg_t(name='ccsd_inwstart1', iNWStart=1);                      call run_case(c, 1)   ! C12
      c = cfg_t(name='ccsd_inwstart2', iNWStart=2);                      call run_case(c, 1)
      do k = 1, 4                                                                              ! C13
         c = cfg_t(name='ccsd_freewakestart', tmode=k); call run_case(c, 1)
      enddo
      c = cfg_t(name='ccsd_nnw0', nNW=0, nFW=0);                         call run_case(c, 1)
      c = cfg_t(name='ccsd_nnw1', nNW=1);                                call run_case(c, 1)
      c = cfg_t(name='ccsd_nnwfree1', nNWFree=1);                        call run_case(c, 1)
      c = cfg_t(name='ccsd_dxdt_unalloc', dalloc=0);                     call run_case(c, 1)
      c = cfg_t(name='ccsd_dxdt_noeps', dalloc=1);                       call run_case(c, 1)
      c = cfg_t(name='ccsd_wiv_fail', wivFail=.true.);                   call run_case(c, 1)
      c = cfg_t(name='ccsd_ragged_wings', nW=3, nS=[2, 7, 4]);           call run_case(c, 1)   ! C24
      c = cfg_t(name='ccsd_nnwmax1', nNWMax=1, nNWFree=1, nNW=1, iNWStart=1); call run_case(c, 1)  ! nNWPanels = 0
      ! K2 / K3
      c = cfg_t(name='euler_nfw0', nFW=0);                               call run_case(c, 2)   ! C14
      c = cfg_t(name='euler', nW=2);                                     call run_case(c, 2)
      c = cfg_t(name='euler_const_ragged', nW=3, reg=1);                 call run_case(c, 2)
      c = cfg_t(name='euler_notfree', tmode=4);                          call run_case(c, 2)
      c = cfg_t(name='euler_wiv_fail', wivFail=.true.);                  call run_case(c, 2)
      c = cfg_t(name='rk4_nfw0', nFW=0);                                 call run_case(c, 3)   ! C15, C16
      c = cfg_t(name='rk4', nW=2, nNWMax=8, nNWFree=5, nNW=7);           call run_case(c, 3)
      c = cfg_t(name='rk4_ragged_const', nW=3, reg=1, iNWStart=1);       call run_case(c, 3)
      c = cfg_t(name='rk4_wiv_fail', wivFail=.true.);                    call run_case(c, 3)
      ! K4
      c = cfg_t(name='interp', nW=2);                                    call run_case(c, 4)   ! C2, C3
      c = cfg_t(name='interp_bad_times', badTimes=.true.);               call run_case(c, 4)   ! C23
      c = cfg_t(name='interp_nfwmax0', nFWMax=0, nFWFree=0, nFW=0);      call run_case(c, 4)
      c = cfg_t(name='interp_shape_mismatch', nW=2);                     call run_case(c, 10)
      ! K5
      c = cfg_t(name='propagate', nW=2);                                 call run_case(c, 5)   ! C17, C18
      c = cfg_t(name='propagate_fw_gamma', nFWMax=4);                    call run_case(c, 5)   ! C19
      c = cfg_t(name='propagate_nfwmax0', nFWMax=0, nFWFree=0, nFW=0);   call run_case(c, 5)
      c = cfg_t(name='propagate_nnwmax1', nNWMax=1, nNWFree=1, nNW=1, iNWStart=1);   call run_case(c, 5)
      c = cfg_t(name='propagate_inwstart1', iNWStart=1);                 call run_case(c, 5)
      c = cfg_t(name='propagate_twice', nW=3);                           call run_case(c, 9)   ! C20
      ! K6
      do o = 0, 1                                                                              ! C21, C27
         c = cfg_t(name='ground', groundEdge=.true., mhk=o, nW=2);       call run_case(c, 6)
      enddo
      c = cfg_t(name='ground_nfw0', groundEdge=.true., nFW=0);           call run_case(c, 6)
      c = cfg_t(name='ground_none');                                     call run_case(c, 6)
      c = cfg_t(name='ground_errstat', groundEdge=.true., errIn=.true.); call run_case(c, 6)   ! C22
      ! K7
      c = cfg_t(name='windpack', nW=2, nGrid=2, nPnl=3);                 call run_case(c, 7)   ! C26
      c = cfg_t(name='windpack_nfwmax0', nFWMax=0, nFWFree=0, nFW=0, nGrid=1); call run_case(c, 7)
      c = cfg_t(name='windunpack', nW=3, nGrid=1, nPnl=2);               call run_case(c, 8)
      c = cfg_t(name='windunpack_nfwmax0', nFWMax=0, nFWFree=0, nFW=0);  call run_case(c, 8)
   end subroutine fixed

   subroutine random_cfg(c)
      type(cfg_t), intent(out) :: c
      integer :: i
      c%nW = irnd(1, 3)
      do i = 1, 3; c%nS(i) = irnd(1, 7); enddo
      c%nNWMax = irnd(1, 30); c%nFWMax = irnd(0, 8)
      ! the pin's domain (FVW.f90:96-99): nNWMax = nNWPanels+1 >= 1, nNWFree = nNWPanelsFree+1 in 1..nNWMax
      c%nNWFree = irnd(1, c%nNWMax); c%nFWFree = irnd(0, c%nFWMax)
      if (rnd01() < 0.4) c%nNWFree = c%nNWMax
      if (rnd01() < 0.2) c%nNWFree = max(c%nNWMax - 1, 1)
      c%nNW = irnd(0, c%nNWMax); c%nFW = irnd(0, c%nFWMax)
      c%iNWStart = irnd(1, 2); c%reg = merge(1, 3, rnd01() < 0.3)
      if (c%nNWMax == 1) c%iNWStart = 1   ! nNWPanels = 0 with WakeAtTE: the pin writes out of bounds (audit C28)
      c%mhk = irnd(0, 1); c%nGrid = irnd(0, 2); c%nPnl = irnd(0, 2)
      c%tmode = irnd(1, 4); c%dalloc = merge(2, irnd(0, 1), rnd01() < 0.7)
      c%epsZero = rnd01() < 0.2; c%groundEdge = rnd01() < 0.6; c%badTimes = rnd01() < 0.1
      c%wivFail = rnd01() < 0.03; c%errIn = rnd01() < 0.2
   end subroutine

   ! ------------------------------------------------------------------ build the inputs of a case
   subroutine build(c)
      type(cfg_t), intent(in) :: c
      integer :: iW, nS, iG, ncol, e, j
      character(ErrMsgLen) :: msg
      real(ReKi) :: g
      call FVW_DestroyParam(p, e, msg); call FVW_DestroyContState(x0, e, msg); call FVW_DestroyContState(d0, e, msg)
      call FVW_DestroyMisc(m0, e, msg); call FVW_DestroyContState(st0(1), e, msg); call FVW_DestroyContState(st0(2), e, msg)
      call FVW_DestroyInput(u0(1), e, msg)
      p%nWings = c%nW; allocate(p%W(c%nW))
      do iW = 1, c%nW; p%W(iW)%nSpan = c%nS(iW); enddo
      p%nNWMax = c%nNWMax; p%nFWMax = c%nFWMax; p%nNWFree = c%nNWFree; p%nFWFree = c%nFWFree
      p%iNWStart = c%iNWStart; p%WakeRegMethod = c%reg
      p%kFrozenNWStart = rr(0.5_R8Ki, 1.0_R8Ki); p%kFrozenNWEnd = rr(0.0_R8Ki, 0.5_R8Ki)
      p%CoreSpreadEddyVisc = rr(1.0_R8Ki, 500.0_R8Ki); p%KinVisc = rr(1.0e-5_R8Ki, 2.0e-5_R8Ki)
      p%FreeWakeStart = rr(0.0_R8Ki, 1.0_R8Ki); p%DTfvw = 0.01_DbKi + 0.1_DbKi * rnd01()
      p%zGround = rr(-1.0_R8Ki, 1.0_R8Ki); p%MHK = c%mhk; p%WtrDpth = rr(0.0_R8Ki, 30.0_R8Ki)
      if (rnd01() < 0.5) p%zGroundPush = rr(0.0_R8Ki, 0.5_R8Ki)   ! else the registry default (C27)
      p%nGridOut = c%nGrid
      p%SrcPnl%n = c%nPnl
      allocate(p%SrcPnl%Pcent(3, max(c%nPnl, 1))); call fill2(p%SrcPnl%Pcent, -5.0_R8Ki, 5.0_R8Ki)
      select case (c%tmode)
      case (1); t0 = nearest(real(p%FreeWakeStart, DbKi), -1.0_DbKi)
      case (2); t0 = real(p%FreeWakeStart, DbKi)
      case (3); t0 = nearest(real(p%FreeWakeStart, DbKi), 1.0_DbKi)
      case default; p%FreeWakeStart = 99999.0_ReKi; t0 = 1.0_DbKi
      end select
      ! continuous states
      allocate(x0%W(c%nW))
      do iW = 1, c%nW
         nS = c%nS(iW)
         allocate(x0%W(iW)%r_NW(3, nS+1, c%nNWMax+1), x0%W(iW)%r_FW(3, 2, c%nFWMax+1))
         allocate(x0%W(iW)%Eps_NW(3, nS, c%nNWMax), x0%W(iW)%Eps_FW(3, 1, c%nFWMax))
         allocate(x0%W(iW)%Gamma_NW(nS, c%nNWMax), x0%W(iW)%Gamma_FW(1, c%nFWMax))
         call fill3(x0%W(iW)%r_NW, -20.0_R8Ki, 20.0_R8Ki); call fill3(x0%W(iW)%r_FW, -40.0_R8Ki, 40.0_R8Ki)
         call fill3(x0%W(iW)%Eps_NW, 0.01_R8Ki, 1.0_R8Ki); call fill3(x0%W(iW)%Eps_FW, 0.01_R8Ki, 2.0_R8Ki)
         call fill2(x0%W(iW)%Gamma_NW, -3.0_R8Ki, 3.0_R8Ki); call fill2(x0%W(iW)%Gamma_FW, -3.0_R8Ki, 3.0_R8Ki)
         if (c%epsZero .and. c%nNWMax >= 1) then
            x0%W(iW)%Eps_NW(:, 1, c%nNWMax) = 0.0_ReKi          ! inactive row: Inf rates (C11)
            x0%W(iW)%Eps_NW(2, nS, c%nNWMax) = -0.0_ReKi
            if (c%nFWMax >= 1) x0%W(iW)%Eps_FW(3, 1, c%nFWMax) = 0.0_ReKi
         endif
         if (c%groundEdge) then
            g = 1.e-4_ReKi + p%zGround
            if (p%MHK /= MHK_None) g = g - p%WtrDpth
            do j = 1, min(c%nNW+1, c%nNWMax+1)
               x0%W(iW)%r_NW(3, 1, j) = g
               x0%W(iW)%r_NW(3, nS+1, j) = nearest(g, -1.0_ReKi)
            enddo
            x0%W(iW)%r_NW(3, 1, c%nNWMax+1) = g - 1.0_ReKi    ! below, but maybe inactive
            x0%W(iW)%r_FW(3, 1, :) = g
            x0%W(iW)%r_FW(3, 2, :) = nearest(g, -1.0_ReKi)
            x0%W(iW)%r_FW(3, 2, 1) = g - 2.0_ReKi
         endif
      enddo
      ! misc
      m0%nNW = c%nNW; m0%nFW = c%nFW
      allocate(m0%W(c%nW), m0%dxdt%W(c%nW))
      do iW = 1, c%nW
         nS = c%nS(iW)
         allocate(m0%W(iW)%CP(3, nS)); call fill2(m0%W(iW)%CP, -10.0_R8Ki, 10.0_R8Ki)
         allocate(m0%W(iW)%Vind_NW(3, nS+1, c%nNWMax+1), m0%W(iW)%Vwnd_NW(3, nS+1, c%nNWMax+1))
         allocate(m0%W(iW)%Vind_FW(3, 2, c%nFWMax+1), m0%W(iW)%Vwnd_FW(3, 2, c%nFWMax+1))
         call fill3(m0%W(iW)%Vind_NW, -2.0_R8Ki, 2.0_R8Ki); call fill3(m0%W(iW)%Vwnd_NW, 5.0_R8Ki, 12.0_R8Ki)
         call fill3(m0%W(iW)%Vind_FW, -2.0_R8Ki, 2.0_R8Ki); call fill3(m0%W(iW)%Vwnd_FW, 5.0_R8Ki, 12.0_R8Ki)
         allocate(m0%dxdt%W(iW)%r_NW(3, nS+1, c%nNWMax+1), m0%dxdt%W(iW)%r_FW(3, 2, c%nFWMax+1))
         allocate(m0%dxdt%W(iW)%Eps_NW(3, nS, c%nNWMax), m0%dxdt%W(iW)%Eps_FW(3, 1, c%nFWMax))
         call fill3(m0%dxdt%W(iW)%r_NW, -9.0_R8Ki, 9.0_R8Ki); call fill3(m0%dxdt%W(iW)%r_FW, -9.0_R8Ki, 9.0_R8Ki)
         m0%dxdt%W(iW)%r_NW(:, :, c%nNW+2:) = -999999_ReKi    ! never-written rows keep the init sentinel (C10)
         call fill3(m0%dxdt%W(iW)%Eps_NW, -1.0_R8Ki, 1.0_R8Ki); call fill3(m0%dxdt%W(iW)%Eps_FW, -1.0_R8Ki, 1.0_R8Ki)
      enddo
      allocate(m0%GridOutputs(c%nGrid))
      do iG = 1, c%nGrid
         m0%GridOutputs(iG)%nx = irnd(1, 3); m0%GridOutputs(iG)%ny = irnd(1, 3); m0%GridOutputs(iG)%nz = irnd(1, 2)
         allocate(m0%GridOutputs(iG)%xPts(m0%GridOutputs(iG)%nx), m0%GridOutputs(iG)%yPts(m0%GridOutputs(iG)%ny), &
                  m0%GridOutputs(iG)%zPts(m0%GridOutputs(iG)%nz))
         m0%GridOutputs(iG)%xPts = [(rr(-5.0_R8Ki, 5.0_R8Ki), j = 1, m0%GridOutputs(iG)%nx)]
         m0%GridOutputs(iG)%yPts = [(rr(-5.0_R8Ki, 5.0_R8Ki), j = 1, m0%GridOutputs(iG)%ny)]
         m0%GridOutputs(iG)%zPts = [(rr(-5.0_R8Ki, 5.0_R8Ki), j = 1, m0%GridOutputs(iG)%nz)]
      enddo
      ncol = 0
      do iW = 1, c%nW; ncol = ncol + c%nS(iW) + (c%nS(iW)+1)*(c%nNWMax+1); enddo
      if (c%nFWMax > 0) ncol = ncol + c%nW*2*(c%nFWMax+1)
      do iG = 1, c%nGrid
         ncol = ncol + m0%GridOutputs(iG)%nx * m0%GridOutputs(iG)%ny * m0%GridOutputs(iG)%nz
      enddo
      ncol = ncol + c%nPnl + 2                                  ! two spare columns: their sentinels must survive
      allocate(m0%r_wind(3, ncol)); m0%r_wind = -77.0_ReKi
      if (allocated(Vw0)) deallocate(Vw0)
      allocate(Vw0(3, ncol)); call fill2(Vw0, -15.0_R8Ki, 15.0_R8Ki)
      ! dxdt argument of CCSD
      if (c%dalloc >= 1) then
         allocate(d0%W(c%nW))
         do iW = 1, c%nW
            nS = c%nS(iW)
            allocate(d0%W(iW)%r_NW(3, nS+1, c%nNWMax+1), d0%W(iW)%r_FW(3, 2, c%nFWMax+1))
            call fill3(d0%W(iW)%r_NW, -9.0_R8Ki, 9.0_R8Ki); call fill3(d0%W(iW)%r_FW, -9.0_R8Ki, 9.0_R8Ki)
            if (c%dalloc == 2) then
               allocate(d0%W(iW)%Eps_NW(3, nS, c%nNWMax), d0%W(iW)%Eps_FW(3, 1, c%nFWMax))
               call fill3(d0%W(iW)%Eps_NW, -1.0_R8Ki, 1.0_R8Ki); call fill3(d0%W(iW)%Eps_FW, -1.0_R8Ki, 1.0_R8Ki)
            endif
         enddo
      endif
      ! interpolation states and times
      call FVW_CopyContState(x0, st0(1), MESH_NEWCOPY, e, msg)
      call FVW_CopyContState(x0, st0(2), MESH_NEWCOPY, e, msg)
      do iW = 1, c%nW
         call fill3(st0(2)%W(iW)%r_NW, -20.0_R8Ki, 20.0_R8Ki); call fill3(st0(2)%W(iW)%Eps_FW, 0.01_R8Ki, 2.0_R8Ki)
         call fill2(st0(2)%W(iW)%Gamma_NW, -3.0_R8Ki, 3.0_R8Ki)
      enddo
      times0 = [t0 - 0.05_DbKi, t0 + 0.05_DbKi * rnd01()]
      if (c%badTimes) times0 = [t0 + 0.05_DbKi, merge(t0 + 0.05_DbKi, t0 - 0.01_DbKi, rnd01() < 0.5)]
      ! RK4 input
      allocate(u0(1)%V_wind(3, 2)); u0(1)%V_wind = 1.0_ReKi
      utimes(1) = t0
   end subroutine build

   ! ------------------------------------------------------------------ one case, four sides
   subroutine run_case(c, op)
      type(cfg_t), intent(in) :: c
      integer, intent(in) :: op
      type(FVW_ContinuousStateType) :: xs, ds, sts(2)
      type(FVW_MiscVarType) :: ms
      integer(IntKi) :: es
      character(ErrMsgLen) :: msg
      integer :: side, e, iW
      character(ErrMsgLen) :: m2
      nCase = nCase + 1; opCount(op) = opCount(op) + 1
      call build(c)
      do side = 0, 3
         call FVW_CopyContState(x0, xs, MESH_NEWCOPY, e, m2)
         call FVW_CopyContState(d0, ds, MESH_NEWCOPY, e, m2)
         call FVW_CopyMisc(m0, ms, MESH_NEWCOPY, e, m2)
         call FVW_CopyContState(st0(1), sts(1), MESH_NEWCOPY, e, m2)
         call FVW_CopyContState(st0(2), sts(2), MESH_NEWCOPY, e, m2)
         if (op == 10) then   ! x with other shapes than the states: the port must take the pin's statements
            do iW = 1, c%nW
               deallocate(xs%W(iW)%r_NW); allocate(xs%W(iW)%r_NW(3, 1, 1)); xs%W(iW)%r_NW = 5.0_ReKi
               deallocate(xs%W(iW)%Gamma_FW)
            enddo
         endif
         if (side >= 2) call ofk_set_mode(int(side - 2, c_int))
         stub_fail = c%wivFail
         es = ErrID_None; msg = ''
         if (c%errIn) then; es = ErrID_Warn; msg = 'caller warning'; endif
         select case (op)
         case (1)
            if (side < 2) then; call CCSD_r(t0, u0(1), p, xs, xd, z, os, ms, ds, es, msg)
            else;              call CCSD_p(t0, u0(1), p, xs, xd, z, os, ms, ds, es, msg); endif
         case (2)
            if (side < 2) then; call Euler_r(t0, u0(1), p, xs, xd, z, os, ms, es, msg)
            else;              call Euler_p(t0, u0(1), p, xs, xd, z, os, ms, es, msg); endif
         case (3)
            if (side < 2) then; call RK4_r(t0, u0, utimes, p, xs, xd, z, os, ms, es, msg)
            else;              call RK4_p(t0, u0, utimes, p, xs, xd, z, os, ms, es, msg); endif
         case (4, 10)
            if (side < 2) then; call Interp_r(t0, sts, times0, p, xs, es, msg)
            else;              call Interp_p(t0, sts, times0, p, xs, es, msg); endif
         case (5, 9)
            if (side < 2) then; call Prop_r(p, ms, z, xs, es, msg)
            else;              call Prop_p(p, ms, z, xs, es, msg); endif
            if (op == 9) then   ! overcycling: m%x1 propagated too, so m%dxdt is shifted twice (C20)
               if (side < 2) then; call Prop_r(p, ms, z, sts(1), es, msg)
               else;              call Prop_p(p, ms, z, sts(1), es, msg); endif
            endif
         case (6)
            write(*, '(A,I0,1X,I0)') '@@G ', nCase, side
            if (side < 2) then; call Ground_r(p, xs, ms, es, msg)
            else;              call Ground_p(p, xs, ms, es, msg); endif
         case (7)
            if (side < 2) then; call Pack_r(ms%r_wind, xs, p, ms)
            else;              call Pack_p(ms%r_wind, xs, p, ms); endif
         case (8)
            if (side < 2) then; call Unpack_r(Vw0, p, ms)
            else;              call Unpack_p(Vw0, p, ms); endif
         end select
         stub_fail = .false.
         if (side == 0) then
            call FVW_DestroyContState(xR, e, m2); call FVW_DestroyContState(dR, e, m2); call FVW_DestroyMisc(mR, e, m2)
            call FVW_CopyContState(xs, xR, MESH_NEWCOPY, e, m2)
            call FVW_CopyContState(ds, dR, MESH_NEWCOPY, e, m2)
            call FVW_CopyMisc(ms, mR, MESH_NEWCOPY, e, m2)
            eR = es; msgR = msg
         else
            call cmpx(xs, xR, side, .false.)
            call cmpx(ds, dR, side, .false.)
            call cmpm(ms, mR, side)
            nVal(side) = nVal(side) + 1
            if (es /= eR .or. msg /= msgR) then
               nBad(side) = nBad(side) + 1
               write(*, '(A,I0,1X,A,A,I0,A,I0,3A)') 'DIFF case ', nCase, trim(c%name), ' side ', side, ' ErrStat ', es, &
                     ' msg "', trim(msg), '"'
            endif
            if (side >= 2 .and. doDump) call dumpx(xs, ds, ms, es)
         endif
         call ofk_set_mode(-1_c_int)
      enddo
      call FVW_DestroyContState(xs, e, m2); call FVW_DestroyContState(ds, e, m2); call FVW_DestroyMisc(ms, e, m2)
      call FVW_DestroyContState(sts(1), e, m2); call FVW_DestroyContState(sts(2), e, m2)
   end subroutine run_case

   ! ------------------------------------------------------------------ comparison (bit patterns; NaN = NaN)
   subroutine cmpa(a, b, side, tag)
      real(ReKi), intent(in) :: a(:), b(:)
      integer, intent(in) :: side
      character(*), intent(in) :: tag
      integer :: i, nb
      nb = 0
      do i = 1, size(a)
         nVal(side) = nVal(side) + 1
         if (transfer(a(i), 0_IK) == transfer(b(i), 0_IK)) cycle
         if (ieee_is_nan(a(i)) .and. ieee_is_nan(b(i))) then
            nNaN(side) = nNaN(side) + 1; cycle
         endif
         nb = nb + 1
         if (.not. (ieee_is_nan(a(i)) .or. ieee_is_nan(b(i)))) worst(side) = max(worst(side), real(abs(a(i) - b(i)), R8Ki))
      enddo
      if (nb > 0) then
         nBad(side) = nBad(side) + nb
         write(*, '(A,I0,A,I0,A,A,I0)') 'DIFF case ', nCase, ' side ', side, tag, ' n=', nb
      endif
   end subroutine
   subroutine cmp3(a, b, side, tag)
      real(ReKi), allocatable, intent(in) :: a(:,:,:), b(:,:,:)
      integer, intent(in) :: side
      character(*), intent(in) :: tag
      if (allocated(a) .neqv. allocated(b)) then
         nBad(side) = nBad(side) + 1; write(*, '(A,I0,2A)') 'DIFF allocation case ', nCase, ' ', tag; return
      endif
      if (.not. allocated(a)) return
      if (any(shape(a) /= shape(b)) .or. any(lbound(a) /= lbound(b))) then
         nBad(side) = nBad(side) + 1; write(*, '(A,I0,2A)') 'DIFF shape case ', nCase, ' ', tag; return
      endif
      call cmpa(reshape(a, [size(a)]), reshape(b, [size(b)]), side, tag)
   end subroutine
   subroutine cmp2(a, b, side, tag)
      real(ReKi), allocatable, intent(in) :: a(:,:), b(:,:)
      integer, intent(in) :: side
      character(*), intent(in) :: tag
      if (allocated(a) .neqv. allocated(b)) then
         nBad(side) = nBad(side) + 1; write(*, '(A,I0,2A)') 'DIFF allocation case ', nCase, ' ', tag; return
      endif
      if (.not. allocated(a)) return
      if (any(shape(a) /= shape(b)) .or. any(lbound(a) /= lbound(b))) then
         nBad(side) = nBad(side) + 1; write(*, '(A,I0,2A)') 'DIFF shape case ', nCase, ' ', tag; return
      endif
      call cmpa(reshape(a, [size(a)]), reshape(b, [size(b)]), side, tag)
   end subroutine
   subroutine cmpx(a, b, side, onlyDiffers)
      type(FVW_ContinuousStateType), intent(in) :: a, b
      integer, intent(in) :: side
      logical, intent(in) :: onlyDiffers   ! .true.: b is an input, only report (used for the 2nd propagation)
      integer :: iW
      if (onlyDiffers) return
      if (allocated(a%W) .neqv. allocated(b%W)) then
         nBad(side) = nBad(side) + 1; write(*, '(A,I0)') 'DIFF x%W allocation case ', nCase; return
      endif
      if (.not. allocated(a%W)) return
      do iW = 1, size(a%W)
         call cmp3(a%W(iW)%r_NW, b%W(iW)%r_NW, side, ' r_NW')
         call cmp3(a%W(iW)%r_FW, b%W(iW)%r_FW, side, ' r_FW')
         call cmp3(a%W(iW)%Eps_NW, b%W(iW)%Eps_NW, side, ' Eps_NW')
         call cmp3(a%W(iW)%Eps_FW, b%W(iW)%Eps_FW, side, ' Eps_FW')
         call cmp2(a%W(iW)%Gamma_NW, b%W(iW)%Gamma_NW, side, ' Gamma_NW')
         call cmp2(a%W(iW)%Gamma_FW, b%W(iW)%Gamma_FW, side, ' Gamma_FW')
      enddo
   end subroutine
   subroutine cmpm(a, b, side)
      type(FVW_MiscVarType), intent(in) :: a, b
      integer, intent(in) :: side
      integer :: iW
      call cmpx(a%dxdt, b%dxdt, side, .false.)
      do iW = 1, size(a%W)
         call cmp3(a%W(iW)%Vind_NW, b%W(iW)%Vind_NW, side, ' Vind_NW')
         call cmp3(a%W(iW)%Vind_FW, b%W(iW)%Vind_FW, side, ' Vind_FW')
         call cmp3(a%W(iW)%Vwnd_NW, b%W(iW)%Vwnd_NW, side, ' Vwnd_NW')
         call cmp3(a%W(iW)%Vwnd_FW, b%W(iW)%Vwnd_FW, side, ' Vwnd_FW')
      enddo
      call cmp2(a%r_wind, b%r_wind, side, ' r_wind')
   end subroutine

   ! ------------------------------------------------------------------ R7 dump of the port's outputs
   subroutine dumpx(xs, ds, ms, es)
      type(FVW_ContinuousStateType), intent(in) :: xs, ds
      type(FVW_MiscVarType), intent(in) :: ms
      integer(IntKi), intent(in) :: es
      integer :: iW
      write(dumpU) nCase, es
      do iW = 1, size(xs%W)
         if (allocated(xs%W(iW)%r_NW)) write(dumpU) xs%W(iW)%r_NW
         write(dumpU) xs%W(iW)%r_FW, xs%W(iW)%Eps_NW, xs%W(iW)%Eps_FW, xs%W(iW)%Gamma_NW
         write(dumpU) ms%dxdt%W(iW)%r_NW, ms%dxdt%W(iW)%r_FW, ms%dxdt%W(iW)%Eps_NW, ms%dxdt%W(iW)%Eps_FW
         write(dumpU) ms%W(iW)%Vind_NW, ms%W(iW)%Vind_FW, ms%W(iW)%Vwnd_NW, ms%W(iW)%Vwnd_FW
      enddo
      if (allocated(ds%W)) then
         do iW = 1, size(ds%W)
            write(dumpU) ds%W(iW)%r_NW, ds%W(iW)%r_FW
            if (allocated(ds%W(iW)%Eps_NW)) write(dumpU) ds%W(iW)%Eps_NW, ds%W(iW)%Eps_FW
         enddo
      endif
      write(dumpU) ms%r_wind
   end subroutine
end program l0_wc

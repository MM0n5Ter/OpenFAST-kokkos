! Unit bemt-inputs, L0 (claim 1 + fast vs strict + A6/A7/P6): the pin's StorePitchAndAzimuth,
! Calculate_MeshOrientation_{NoSweepPitchTwist,LiftingLine,Rel2Hub}, TwistToeCant_FromLocalPolar and
! SetSectAvgInflow, DiskAvgValues (K3) and SetInputsForBEMT (K4) (oracle AeroDyn_BI_ref, OPENMP=OFF) against the
! shim bodies of bi_shim_l0.f90 over ofk_bi_*. Every output compared bit for bit (whole arrays; allocatable fields by
! allocation status and shape first), plus ErrStat and ErrMsg.
!   OFK_L0_SEED (1), OFK_L0_CASES (300), OFK_L0_ONLY (one fixed case), OFK_L0_INFO=1, OFK_L0_DUMP (file: every
!   port output of the strict variant, for R7), OFK_L0_PERF=1 (timing instead).
module l0_bi_mod
   use, intrinsic :: iso_c_binding, only: c_int, c_long_long
   use NWTC_Library
   use ad_bi_types
   use bi_stubs
   use AeroDyn_BI_ref
   use bi_shim_l0
   implicit none
   integer, parameter :: IK = merge(8, 4, ReKi == 8)
   real(R8Ki), parameter :: TOL8 = 100.0_R8Ki*epsilon(1.0_R8Ki)/2.0_R8Ki   ! NWTC_Num EqualRealNos8
   real(ReKi), parameter :: TOLR = 100.0_ReKi*epsilon(1.0_ReKi)/2.0_ReKi   ! EqualRealNos of ReKi
   ! variants: mode (0 strict, 1 fast), gemm (0 blas, 1 fma, 2 plain); claim-1 variants first
   integer, parameter :: NV = 4
   character(12), parameter :: VNAME(NV) = [character(12) :: 'strict', 'fast-blas', 'fast-fma', 'fast-plain']
   integer, parameter :: VMODE(NV) = [0, 1, 1, 1], VGEMM(NV) = [0, 0, 1, 2]
   logical :: VBITWISE(NV) = [.true., .true., .false., .false.]   ! (3): OFK_L0_FMA_BITWISE=1

   integer(8) :: rng
   integer :: seed, ncases, nfail, ncase, iu
   integer :: nbit(NV) = 0, nval(NV) = 0, nwrap(NV) = 0
   real(R8Ki) :: worst(NV) = 0
   character(48) :: worst_case(NV) = ''
   logical :: info, dump
   character(64) :: only
   character(256) :: dumpfile
   character(48) :: cname
   logical :: apm_on(3) = .true.     ! AeroProjMod values run_case runs SetInputsForBEMT with

   type(RotParameterType) :: p
   type(AD_ParameterType) :: pAD
   type(RotInputType) :: u
   type(RotInflowType) :: ri
   type(RotMiscVarType) :: m0
   type(FlowFieldType), target :: FF
   type(SeaSt_WaveFieldType), target :: WF
contains
   integer function env_int(name, dflt)
      character(*), intent(in) :: name
      integer, intent(in) :: dflt
      character(32) :: s
      integer :: st
      call get_environment_variable(name, s, status=st)
      env_int = dflt
      if (st == 0 .and. len_trim(s) > 0) read(s, *) env_int
   end function
   real(8) function rnd()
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

   ! ---------------------------------------------------------------- comparison
   subroutine cmp8(iv, what, a, b)       ! a = port, b = pin (R8Ki)
      integer, intent(in) :: iv
      character(*), intent(in) :: what
      real(R8Ki), intent(in) :: a(:), b(:)
      integer :: i, nd
      real(R8Ki) :: e
      nd = 0
      do i = 1, size(a)
         if (transfer(a(i), 0_8) /= transfer(b(i), 0_8)) then
            nd = nd + 1
            if (abs(a(i) - b(i)) <= huge(1.0_R8Ki)) then
               e = wrapped(real(a(i), R8Ki), real(b(i), R8Ki), iv)
            else
               e = huge(1.0_R8Ki)
            end if
            if (e > worst(iv)) then
               worst(iv) = e; worst_case(iv) = trim(cname) // ':' // what
            end if
         end if
      end do
      call tally(iv, what, nd, size(a))
      if (dump .and. iv == 1) write(iu) a
   end subroutine
   subroutine cmpr(iv, what, a, b)       ! ReKi
      integer, intent(in) :: iv
      character(*), intent(in) :: what
      real(ReKi), intent(in) :: a(:), b(:)
      integer :: i, nd
      real(R8Ki) :: e
      nd = 0
      do i = 1, size(a)
         if (transfer(a(i), 0_IK) /= transfer(b(i), 0_IK)) then
            nd = nd + 1
            if (abs(a(i) - b(i)) <= huge(1.0_ReKi)) then
               e = wrapped(real(a(i), R8Ki), real(b(i), R8Ki), iv)
            else
               e = huge(1.0_R8Ki)
            end if
            if (e > worst(iv)) then
               worst(iv) = e; worst_case(iv) = trim(cname) // ':' // what
            end if
         end if
      end do
      call tally(iv, what, nd, size(a))
      if (dump .and. iv == 1) write(iu) a
   end subroutine
   ! relative difference; an angle that moved by 2*pi (atan2 on the -pi/pi cut) counts as a wrap, with its residual
   real(R8Ki) function wrapped(a, b, iv)
      real(R8Ki), intent(in) :: a, b
      integer, intent(in) :: iv
      real(R8Ki) :: d
      d = abs(a - b)
      if (abs(d - TwoPi_D) < 1d-5) then
         nwrap(iv) = nwrap(iv) + 1; d = abs(d - TwoPi_D)
      end if
      wrapped = d / max(1.0_R8Ki, abs(b))
   end function
   subroutine tally(iv, what, nd, n)
      integer, intent(in) :: iv, nd, n
      character(*), intent(in) :: what
      nval(iv) = nval(iv) + n; nbit(iv) = nbit(iv) + nd
      if (nd > 0 .and. VBITWISE(iv)) then
         nfail = nfail + 1
         write(*,'(a,a,a,a,a,a,i0,a,i0)') 'FAIL ', trim(cname), ' [', trim(VNAME(iv)), '] ', what, nd, ' of ', n
      end if
   end subroutine
   subroutine cmpstat(iv, what, es1, em1, es2, em2)
      integer, intent(in) :: iv
      character(*), intent(in) :: what, em1, em2
      integer(IntKi), intent(in) :: es1, es2
      if (es1 /= es2 .or. em1 /= em2) then
         nfail = nfail + 1
         write(*,'(6a,i0,a,i0)') 'FAIL ', trim(cname), ' [', trim(VNAME(iv)), '] status ', what, es1, ' vs ', es2
         write(*,'(4a)') '   port: ', trim(em1), ' | pin: ', trim(em2)
      end if
   end subroutine

   ! allocatable fields (audit A-alloc): allocation status and shape first, then the values
   subroutine cmpa2(iv, what, a, b, skip)
      integer, intent(in) :: iv
      character(*), intent(in) :: what
      real(ReKi), allocatable, intent(in) :: a(:,:), b(:,:)
      logical, intent(in), optional :: skip
      if (allocated(a) .neqv. allocated(b)) then
         nfail = nfail + 1; write(*,'(5a)') 'FAIL ', trim(cname), ' [', trim(VNAME(iv)), '] allocation status ' // what; return
      end if
      if (.not. allocated(a)) return
      if (any(shape(a) /= shape(b))) then
         nfail = nfail + 1; write(*,'(5a)') 'FAIL ', trim(cname), ' [', trim(VNAME(iv)), '] shape ' // what; return
      end if
      if (present(skip)) then
         if (skip) return
      end if
      call cmpr(iv, what, reshape(a, [size(a)]), reshape(b, [size(b)]))
   end subroutine
   subroutine cmpa1(iv, what, a, b)
      integer, intent(in) :: iv
      character(*), intent(in) :: what
      real(ReKi), allocatable, intent(in) :: a(:), b(:)
      if (allocated(a) .neqv. allocated(b)) then
         nfail = nfail + 1; write(*,'(5a)') 'FAIL ', trim(cname), ' [', trim(VNAME(iv)), '] allocation status ' // what; return
      end if
      if (.not. allocated(a)) return
      if (size(a) /= size(b)) then
         nfail = nfail + 1; write(*,'(5a)') 'FAIL ', trim(cname), ' [', trim(VNAME(iv)), '] size ' // what; return
      end if
      call cmpr(iv, what, a, b)
   end subroutine
   subroutine cmp_disk(iv, what, a, b)       ! the misc fields DiskAvgValues writes
      integer, intent(in) :: iv
      character(*), intent(in) :: what
      type(RotMiscVarType), intent(in) :: a, b
      call cmpr(iv, what // ':AvgDiskVel', a%AvgDiskVel, b%AvgDiskVel)
      call cmpr(iv, what // ':AvgDiskVelDist', a%AvgDiskVelDist, b%AvgDiskVelDist)
      call cmpr(iv, what // ':V_diskAvg', a%V_diskAvg, b%V_diskAvg)
      call cmpr(iv, what // ':V_dot_x', [a%V_dot_x], [b%V_dot_x])
   end subroutine
   ! everything SetInputsForBEMT can write: the misc fields and both levels of m%BEMT_u
   subroutine cmp_bemt(iv, what, a, b, skipDrdz)
      integer, intent(in) :: iv
      character(*), intent(in) :: what
      type(RotMiscVarType), intent(in) :: a, b
      logical, intent(in) :: skipDrdz    ! polar with 1 node: the pin reads drdz(2,k) past the column (undefined)
      integer :: i
      character(2) :: lv
      call cmp_disk(iv, what, a, b)
      call cmpr(iv, what // ':yaw', [a%yaw], [b%yaw]); call cmpr(iv, what // ':tilt', [a%tilt], [b%tilt])
      call cmp8(iv, what // ':oriAnn', reshape(a%orientationAnnulus, [size(a%orientationAnnulus)]), &
                reshape(b%orientationAnnulus, [size(b%orientationAnnulus)]))
      call cmpa2(iv, what // ':Toe', a%Toe, b%Toe); call cmpa2(iv, what // ':Cant', a%Cant, b%Cant)
      call cmpr(iv, what // ':AllOuts', a%AllOuts, b%AllOuts)
      call cmpr(iv, what // ':hub_theta_x_root', a%hub_theta_x_root, b%hub_theta_x_root)
      do i = 1, 2
         write(lv, '(a,i1)') 'u', i
         associate (p1 => a%BEMT_u(i), p2 => b%BEMT_u(i))
            call cmpa2(iv, what // ':' // lv // ':theta', p1%theta, p2%theta)
            call cmpr(iv, what // ':' // lv // ':scalars', [p1%chi0, p1%psiSkewOffset, p1%omega, p1%TSR, p1%Un_disk], &
                      [p2%chi0, p2%psiSkewOffset, p2%omega, p2%TSR, p2%Un_disk])
            call cmpa1(iv, what // ':' // lv // ':psi_s', p1%psi_s, p2%psi_s)
            call cmpa2(iv, what // ':' // lv // ':Vx', p1%Vx, p2%Vx); call cmpa2(iv, what // ':' // lv // ':Vy', p1%Vy, p2%Vy)
            call cmpa2(iv, what // ':' // lv // ':Vz', p1%Vz, p2%Vz)
            call cmpa2(iv, what // ':' // lv // ':omega_z', p1%omega_z, p2%omega_z)
            call cmpa2(iv, what // ':' // lv // ':xVelCorr', p1%xVelCorr, p2%xVelCorr)
            call cmpa2(iv, what // ':' // lv // ':rLocal', p1%rLocal, p2%rLocal)
            call cmpr(iv, what // ':' // lv // ':V0', p1%V0, p2%V0); call cmp8(iv, what // ':' // lv // ':x_hat_disk', p1%x_hat_disk, p2%x_hat_disk)
            call cmpa2(iv, what // ':' // lv // ':UserProp', p1%UserProp, p2%UserProp)
            call cmpa2(iv, what // ':' // lv // ':CantAngle', p1%CantAngle, p2%CantAngle)
            call cmpa2(iv, what // ':' // lv // ':drdz', p1%drdz, p2%drdz, skipDrdz)
            call cmpa2(iv, what // ':' // lv // ':toeAngle', p1%toeAngle, p2%toeAngle)
         end associate
      end do
   end subroutine

   ! ---------------------------------------------------------------- case construction
   subroutine dcm(th, M)           ! a DCM from three angles (NWTC EulerConstruct), optionally perturbed
      real(R8Ki), intent(in) :: th(3)
      real(R8Ki), intent(out) :: M(3,3)
      M = EulerConstruct(th)
   end subroutine
   subroutine rand_dcm(M, kind)
      real(R8Ki), intent(out) :: M(3,3)
      integer, intent(in) :: kind     ! 0 random, 1 small angles, 2 perturbed (not orthonormal), 3 special
      real(R8Ki) :: th(3), sp(5)
      integer :: i
      sp = [0.0d0, PiBy2_D, -PiBy2_D, Pi_D, 0.0d0]
      select case (kind)
      case (1)
         th = [urand(-0.1d0, 0.1d0), urand(-0.1d0, 0.1d0), urand(-0.3d0, 0.3d0)]
      case (3)
         do i = 1, 3
            th(i) = sp(irand(1, 5))
         end do
      case default
         th = [urand(-3.1d0, 3.1d0), urand(-1.5d0, 1.5d0), urand(-3.1d0, 3.1d0)]
      end select
      call dcm(th, M)
      if (kind == 2) M = M + reshape([(urand(-1d-6, 1d-6), i = 1, 9)], [3, 3])
   end subroutine

   subroutine mk_mesh(Mh, n)
      type(MeshType), intent(inout) :: Mh
      integer, intent(in) :: n
      integer(IntKi) :: es, j
      character(ErrMsgLen) :: em
      call MeshCreate(BlankMesh=Mh, IOS=COMPONENT_INPUT, Nnodes=n, ErrStat=es, ErrMess=em, &
                      Orientation=.true., TranslationDisp=.true., TranslationVel=.true., RotationVel=.true.)
      do j = 1, n
         call MeshPositionNode(Mh, j, real(j, ReKi)*[0.0_ReKi, 0.0_ReKi, 1.0_ReKi], es, em)
         if (j > 1) call MeshConstructElement(Mh, ELEMENT_LINE2, es, em, P1=j-1, P2=j)
      end do
      if (n == 1) call MeshConstructElement(Mh, ELEMENT_POINT, es, em, P1=1)
      if (n > 0) call MeshCommit(Mh, es, em)
      if (es >= AbortErrLev) then
         write(*,*) 'mk_mesh: ', trim(em); stop 1
      end if
   end subroutine

   ! a rotor of nB blades x nN nodes: hub at H, blades radial in the rotor plane (with cone, prebend, noise)
   subroutine build(nB, nN, kind, nHubTheta)
      integer, intent(in) :: nB, nN, kind, nHubTheta
      integer :: j, k, i
      real(R8Ki) :: Mh(3,3), Mr(3,3), Mb(3,3), az, r
      real(ReKi) :: H(3)
      call destroy()
      p%NumBlades = nB; p%NumBlNds = nN
      call mk_mesh(u%HubMotion, 1)
      call rand_dcm(Mh, merge(kind, 0, kind /= 2))
      u%HubMotion%Orientation(:,:,1) = Mh
      H = [real(urand(-5d0, 5d0), ReKi), real(urand(-5d0, 5d0), ReKi), real(urand(80d0, 120d0), ReKi)]
      u%HubMotion%Position(:,1) = H
      u%HubMotion%TranslationDisp(:,1) = [urand(-1d0, 1d0), urand(-1d0, 1d0), urand(-0.1d0, 0.1d0)]
      allocate(u%BladeRootMotion(nB), u%BladeMotion(nB))
      do k = 1, nB
         az = TwoPi_D * (k - 1) / max(nB, 1) + urand(-0.05d0, 0.05d0)
         call mk_mesh(u%BladeRootMotion(k), 1)
         call rand_dcm(Mr, kind)
         u%BladeRootMotion(k)%Orientation(:,:,1) = Mr
         call mk_mesh(u%BladeMotion(k), nN)
         do j = 1, nN
            call rand_dcm(Mb, kind)
            u%BladeMotion(k)%Orientation(:,:,j) = Mb
            r = 1.5d0 + 60d0 * (j - 1) / max(nN - 1, 1)
            u%BladeMotion(k)%Position(:,j) = H + real(r * [urand(-0.1d0, 0.1d0), cos(az), sin(az)], ReKi)
            u%BladeMotion(k)%TranslationDisp(:,j) = [(urand(-0.5d0, 0.5d0), i = 1, 3)]
            u%BladeMotion(k)%TranslationVel(:,j) = [(real(urand(-2d0, 2d0), ReKi), i = 1, 3)]
         end do
      end do
      allocate(ri%Blade(nB))
      do k = 1, nB
         allocate(ri%Blade(k)%InflowVel(3, nN))
         ri%Blade(k)%InflowVel = 8.0_ReKi
      end do
      ! K3/K4 inputs (drawn after everything above, so that the K1/K2 geometry of a seed is as before)
      u%HubMotion%RotationVel(:,1) = [(real(urand(-1.5d0, 1.5d0), ReKi), i = 1, 3)]
      do k = 1, nB
         do j = 1, nN
            u%BladeMotion(k)%RotationVel(:,j) = [(real(urand(-1.5d0, 1.5d0), ReKi), i = 1, 3)]
            ri%Blade(k)%InflowVel(:,j) = real([urand(5d0, 11d0), urand(-2d0, 2d0), urand(-1d0, 1d0)], ReKi)
         end do
         u%BladeRootMotion(k)%TranslationVel(:,1) = 0.0_ReKi
      end do
      allocate(m0%orientationAnnulus(3,3,nN,nB), m0%Toe(nN,nB), m0%Cant(nN,nB), m0%AllOuts(200), &
               m0%hub_theta_x_root(nHubTheta), m0%SectAvgInflow(3,nN,nB), m0%DisturbedInflow(3,nN,nB))
      m0%orientationAnnulus = -7.0_R8Ki; m0%Toe = -7.0_ReKi; m0%Cant = -7.0_ReKi; m0%AllOuts = -7.0_ReKi
      m0%hub_theta_x_root = -7.0_ReKi; m0%SectAvgInflow = -7.0_ReKi; m0%DisturbedInflow = 8.0_ReKi
      do k = 1, nB
         do j = 1, nN
            m0%DisturbedInflow(:,j,k) = real([urand(5d0, 11d0), urand(-2d0, 2d0), urand(-1d0, 1d0)], ReKi)
            m0%SectAvgInflow(:,j,k)   = real([urand(5d0, 11d0), urand(-2d0, 2d0), urand(-1d0, 1d0)], ReKi)
         end do
      end do
      ! m%BEMT_u as BEMT_Init allocates it (BEMT.f90:405-473), sentinels in every field; u%UserProp (nN, nB)
      do i = 1, 2
         allocate(m0%BEMT_u(i)%theta(nN,nB), m0%BEMT_u(i)%psi_s(nB), m0%BEMT_u(i)%Vx(nN,nB), m0%BEMT_u(i)%Vy(nN,nB), &
                  m0%BEMT_u(i)%Vz(nN,nB), m0%BEMT_u(i)%omega_z(nN,nB), m0%BEMT_u(i)%xVelCorr(nN,nB), &
                  m0%BEMT_u(i)%rLocal(nN,nB), m0%BEMT_u(i)%UserProp(nN,nB), m0%BEMT_u(i)%CantAngle(nN,nB), &
                  m0%BEMT_u(i)%drdz(nN,nB), m0%BEMT_u(i)%toeAngle(nN,nB))
         m0%BEMT_u(i)%theta = -7; m0%BEMT_u(i)%psi_s = -7; m0%BEMT_u(i)%Vx = -7; m0%BEMT_u(i)%Vy = -7
         m0%BEMT_u(i)%Vz = -7; m0%BEMT_u(i)%omega_z = -7; m0%BEMT_u(i)%xVelCorr = -7; m0%BEMT_u(i)%rLocal = -7
         m0%BEMT_u(i)%UserProp = -7; m0%BEMT_u(i)%CantAngle = -7; m0%BEMT_u(i)%drdz = -7; m0%BEMT_u(i)%toeAngle = -7
         m0%BEMT_u(i)%chi0 = -7; m0%BEMT_u(i)%psiSkewOffset = -7; m0%BEMT_u(i)%omega = -7; m0%BEMT_u(i)%TSR = -7
         m0%BEMT_u(i)%Un_disk = -7; m0%BEMT_u(i)%V0 = -7; m0%BEMT_u(i)%x_hat_disk = -7
      end do
      m0%yaw = -7; m0%tilt = -7; m0%V_diskAvg = -7; m0%V_dot_x = -7; m0%AvgDiskVel = -7; m0%AvgDiskVelDist = -7
      allocate(u%UserProp(nN, nB))
      u%UserProp = reshape([(real(urand(0d0, 1d0), ReKi), i = 1, nN*nB)], [nN, nB])
   end subroutine
   subroutine destroy()
      integer(IntKi) :: es, k
      character(ErrMsgLen) :: em
      call MeshDestroy(u%HubMotion, es, em)
      if (allocated(u%BladeMotion)) then
         do k = 1, size(u%BladeMotion)
            call MeshDestroy(u%BladeMotion(k), es, em); call MeshDestroy(u%BladeRootMotion(k), es, em)
         end do
         deallocate(u%BladeMotion, u%BladeRootMotion)
      end if
      if (allocated(ri%Blade)) deallocate(ri%Blade)
      if (allocated(m0%orientationAnnulus)) deallocate(m0%orientationAnnulus, m0%Toe, m0%Cant, m0%AllOuts, &
                                                       m0%hub_theta_x_root, m0%SectAvgInflow, m0%DisturbedInflow)
      m0%BEMT_u(1) = BEMT_InputType(); m0%BEMT_u(2) = BEMT_InputType()
      if (allocated(u%UserProp)) deallocate(u%UserProp)
   end subroutine

   ! ---------------------------------------------------------------- one case: every routine, every variant
   subroutine run_case(name, sect)
      character(*), intent(in) :: name
      logical, intent(in) :: sect
      type(RotMiscVarType) :: mr, mp
      integer :: iv, k, nB, nN, ic, nr
      integer(IntKi) :: es1, es2
      character(ErrMsgLen) :: em1, em2
      real(R8Ki), allocatable :: tw1(:,:), tw2(:,:), oa1(:,:), oa2(:,:), s1(:,:), s2(:,:), q1(:,:), q2(:,:)
      real(R8Ki) :: xh(3), x1(3), x2(3), y1(3), y2(3), z1(3), z2(3)
      real(R8Ki), allocatable :: az1(:), az2(:)
      integer :: apm, indx
      logical :: sa
      if (.not. want(name)) return
      cname = name; ncase = ncase + 1
      nB = p%NumBlades; nN = p%NumBlNds
      allocate(tw1(nN, nB), tw2(nN, nB))
      xh = u%HubMotion%Orientation(1,:,1)
      do iv = 1, NV
         call ofk_bi_set_variant(int(VMODE(iv), c_int), int(VGEMM(iv), c_int))
         ! StorePitchAndAzimuth
         mr = m0; mp = m0
         call StorePitchAndAzimuth_ref(p, u, mr, es2, em2)
         call StorePitchAndAzimuth_ofk(p, u, mp, es1, em1)
         call cmpstat(iv, 'pitch', es1, em1, es2, em2)
         call cmpr(iv, 'AllOuts', mp%AllOuts, mr%AllOuts); call cmpr(iv, 'hub_theta_x_root', mp%hub_theta_x_root, mr%hub_theta_x_root)
         ! NoSweepPitchTwist (all optionals: the callers' form) and one call without them (the fallback)
         mr = m0; mp = m0; tw1 = -7; tw2 = -7
         call Calculate_MeshOrientation_NoSweepPitchTwist_ref(p, u, mr, tw2, mr%Toe, mr%Cant, ErrStat=es2, ErrMsg=em2)
         call Calculate_MeshOrientation_NoSweepPitchTwist_ofk(p, u, mp, tw1, mp%Toe, mp%Cant, ErrStat=es1, ErrMsg=em1)
         call cmpstat(iv, 'nspt', es1, em1, es2, em2)
         call cmp8(iv, 'nspt:oriAnn', reshape(mp%orientationAnnulus, [size(mp%orientationAnnulus)]), &
                   reshape(mr%orientationAnnulus, [size(mr%orientationAnnulus)]))
         call cmp8(iv, 'nspt:twist', reshape(tw1, [nN*nB]), reshape(tw2, [nN*nB]))
         call cmpr(iv, 'nspt:toe', reshape(mp%Toe, [nN*nB]), reshape(mr%Toe, [nN*nB]))
         call cmpr(iv, 'nspt:cant', reshape(mp%Cant, [nN*nB]), reshape(mr%Cant, [nN*nB]))
         mr = m0; mp = m0
         call Calculate_MeshOrientation_NoSweepPitchTwist_ref(p, u, mr, ErrStat=es2, ErrMsg=em2)
         call Calculate_MeshOrientation_NoSweepPitchTwist_ofk(p, u, mp, ErrStat=es1, ErrMsg=em1)
         call cmp8(iv, 'nspt0:oriAnn', reshape(mp%orientationAnnulus, [size(mp%orientationAnnulus)]), &
                   reshape(mr%orientationAnnulus, [size(mr%orientationAnnulus)]))
         ! LiftingLine
         mr = m0; mp = m0; tw1 = -7; tw2 = -7
         call Calculate_MeshOrientation_LiftingLine_ref(p, u, mr, tw2, mr%Toe, mr%Cant, ErrStat=es2, ErrMsg=em2)
         call Calculate_MeshOrientation_LiftingLine_ofk(p, u, mp, tw1, mp%Toe, mp%Cant, ErrStat=es1, ErrMsg=em1)
         call cmpstat(iv, 'll', es1, em1, es2, em2)
         call cmp8(iv, 'll:oriAnn', reshape(mp%orientationAnnulus, [size(mp%orientationAnnulus)]), &
                   reshape(mr%orientationAnnulus, [size(mr%orientationAnnulus)]))
         call cmp8(iv, 'll:twist', reshape(tw1, [nN*nB]), reshape(tw2, [nN*nB]))
         call cmpr(iv, 'll:toe', reshape(mp%Toe, [nN*nB]), reshape(mr%Toe, [nN*nB]))
         call cmpr(iv, 'll:cant', reshape(mp%Cant, [nN*nB]), reshape(mr%Cant, [nN*nB]))
         ! Polar: Rel2Hub (blade root, then every blade with each optional combination) + TwistToeCant
         do k = 1, nB
            nr = u%BladeMotion(k)%NNodes
            allocate(oa1(9, max(nr,1)), oa2(9, max(nr,1)), s1(3, max(nr,1)), s2(3, max(nr,1)), q1(3, max(nr,1)), q2(3, max(nr,1)))
            do ic = 1, 4
               oa1 = -7; oa2 = -7; s1 = -7; s2 = -7; q1 = -7; q2 = -7
               select case (ic)
               case (1)
                  call Calculate_MeshOrientation_Rel2Hub_ref(u%BladeMotion(k), u%HubMotion, xh, oa2)
                  call Calculate_MeshOrientation_Rel2Hub_ofk(u%BladeMotion(k), u%HubMotion, xh, oa1)
               case (2)
                  call Calculate_MeshOrientation_Rel2Hub_ref(u%BladeMotion(k), u%HubMotion, xh, oa2, &
                                                             elemPosRelToHub_save=s2, elemPosRotorProj_save=q2)
                  call Calculate_MeshOrientation_Rel2Hub_ofk(u%BladeMotion(k), u%HubMotion, xh, oa1, &
                                                             elemPosRelToHub_save=s1, elemPosRotorProj_save=q1)
               case (3)
                  call Calculate_MeshOrientation_Rel2Hub_ref(u%BladeMotion(k), u%HubMotion, xh, &
                                                             elemPosRelToHub_save=s2, elemPosRotorProj_save=q2)
                  call Calculate_MeshOrientation_Rel2Hub_ofk(u%BladeMotion(k), u%HubMotion, xh, &
                                                             elemPosRelToHub_save=s1, elemPosRotorProj_save=q1)
               case (4)
                  call Calculate_MeshOrientation_Rel2Hub_ref(u%BladeRootMotion(k), u%HubMotion, xh, oa2(:,1:1))
                  call Calculate_MeshOrientation_Rel2Hub_ofk(u%BladeRootMotion(k), u%HubMotion, xh, oa1(:,1:1))
               end select
               call cmp8(iv, 'rel2hub:oriAnn', reshape(oa1, [size(oa1)]), reshape(oa2, [size(oa2)]))
               call cmp8(iv, 'rel2hub:rel', reshape(s1, [size(s1)]), reshape(s2, [size(s2)]))
               call cmp8(iv, 'rel2hub:proj', reshape(q1, [size(q1)]), reshape(q2, [size(q2)]))
            end do
            ! TwistToeCant on the Rel2Hub orientationAnnulus (the APM_BEM_Polar chain, :3747-3749)
            mr = m0; mp = m0; tw1 = -7; tw2 = -7
            call Calculate_MeshOrientation_Rel2Hub_ref(u%BladeMotion(k), u%HubMotion, xh, oa2)
            call TwistToeCant_FromLocalPolar_ref(u%BladeMotion(k), oa2, tw2(:,k), mr%Toe(:,k), mr%Cant(:,k))
            call TwistToeCant_FromLocalPolar_ofk(u%BladeMotion(k), oa2, tw1(:,k), mp%Toe(:,k), mp%Cant(:,k))
            call cmp8(iv, 'ttc:twist', tw1(:,k), tw2(:,k))
            call cmpr(iv, 'ttc:toe', mp%Toe(:,k), mr%Toe(:,k)); call cmpr(iv, 'ttc:cant', mp%Cant(:,k), mr%Cant(:,k))
            deallocate(oa1, oa2, s1, s2, q1, q2)
         end do
         ! SetSectAvgInflow
         if (sect) then
            mr = m0; mp = m0
            call SetSectAvgInflow_ref(1.25_DbKi, p, pAD, u, ri, mr, es2, em2)
            call SetSectAvgInflow_ofk(1.25_DbKi, p, pAD, u, ri, mp, es1, em1)
            call cmpstat(iv, 'sectavg', es1, em1, es2, em2)
            call cmpr(iv, 'SectAvgInflow', reshape(mp%SectAvgInflow, [size(mp%SectAvgInflow)]), &
                      reshape(mr%SectAvgInflow, [size(mr%SectAvgInflow)]))
            call cmpr(iv, 'WaveField_m', mp%WaveField_m%last, mr%WaveField_m%last)
         end if
         ! DiskAvgValues (K3): all optionals (SetInputsForBEMT's form) and none (SetInputsForFVW's). With no blades the
         ! pin returns before x_hat_disk is set (an undefined output): the shim takes the pin's body, not compared.
         if (nB > 0) then
            allocate(az1(nB), az2(nB)); az1 = -7; az2 = -7; x1 = -7; x2 = -7; y1 = -7; y2 = -7; z1 = -7; z2 = -7
            mr = m0; mp = m0
            call DiskAvgValues_ref(p, u, ri, mr, x2, y2, z2, az2)
            call DiskAvgValues_ofk(p, u, ri, mp, x1, y1, z1, az1)
            call cmp_disk(iv, 'disk', mp, mr)
            call cmp8(iv, 'disk:x', x1, x2); call cmp8(iv, 'disk:y', y1, y2); call cmp8(iv, 'disk:z', z1, z2)
            call cmp8(iv, 'disk:Azimuth', az1, az2)
            mr = m0; mp = m0; x1 = -7; x2 = -7
            call DiskAvgValues_ref(p, u, ri, mr, x2)
            call DiskAvgValues_ofk(p, u, ri, mp, x1)
            call cmp_disk(iv, 'disk0', mp, mr); call cmp8(iv, 'disk0:x', x1, x2)
            deallocate(az1, az2)
            ! SetInputsForBEMT (K4): AeroProjMod 1, 2, 3; BEM_Mod 2D or not; SectAvg on and off; indx 1 and 2 (#17)
            sa = pAD%SectAvg
            do apm = 1, 3
               if (.not. apm_on(apm)) cycle
               if (apm == APM_BEM_Polar .and. nN < 1) cycle   ! the pin writes drdz(1,k) = drdz(2,k) out of bounds
               p%AeroProjMod = apm; p%BEM_Mod = merge(BEMMod_2D, 2, mod(apm + iv + ncase, 2) == 0)
               pAD%SectAvg = mod(apm + iv, 2) == 0
               indx = 1 + mod(apm + iv + ncase, 2)
               mr = m0; mp = m0
               call SetInputsForBEMT_ref(p, pAD, u, ri, mr, indx, es2, em2)
               call SetInputsForBEMT_ofk(p, pAD, u, ri, mp, indx, es1, em1)
               call cmpstat(iv, 'bemt', es1, em1, es2, em2)
               call cmp_bemt(iv, 'bemt', mp, mr, apm == APM_BEM_Polar .and. nN < 2)
            end do
            pAD%SectAvg = sa; p%AeroProjMod = 1; p%BEM_Mod = -1
         end if
      end do
      call ofk_bi_set_variant(-1_c_int, -1_c_int)
      if (info) write(*,'(a,a,a,i0,a,i0)') 'case ', trim(name), ' nB ', nB, ' nN ', nN
   end subroutine

   subroutine sect_setup(nPer, bwd, fwd, mhk, seast, twr)
      integer, intent(in) :: nPer, mhk
      real(8), intent(in) :: bwd, fwd
      logical, intent(in) :: seast, twr
      pAD%SectAvg = .true.; pAD%SA_Weighting = SA_Wgt_Uniform; pAD%SA_nPerSec = nPer
      pAD%SA_PsiBwd = real(bwd, ReKi) * D2R; pAD%SA_PsiFwd = real(fwd, ReKi) * D2R
      pAD%FlowField => FF; pAD%WaveField => WF; pAD%CompSeaSt = seast
      FF%FieldType = 1; FF%xFail = huge(1.0_ReKi); WF%xFail = huge(1.0_ReKi); twr_fail = .false.
      p%MHK = mhk; p%WtrDpth = 30.0_ReKi
      p%TwrPotent = 0; p%TwrShadow = 0; FF%xWarn = huge(1.0_ReKi)
      if (twr) then                      ! potential flow, shadow, or both
         p%TwrPotent = irand(0, 2); p%TwrShadow = merge(irand(1, 2), irand(0, 2), p%TwrPotent == 0)
      end if
   end subroutine

   ! ---------------------------------------------------------------- fixed cases (audit list, card)
   subroutine fixed_cases()
      integer :: j, k
      ! orientation branches: random, small angles, not orthonormal, special angles (signed zeros, gimbal lock)
      call build(3, 19, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .true.); call run_case('l0_bi_random3x19', .true.)
      call build(3, 19, 1, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_small_angles', .true.)
      call build(3, 19, 2, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_not_orthonormal', .true.)
      call build(3, 30, 3, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_special_angles', .true.)
      ! identity DCMs everywhere: products of exact zeros, the sign of zero (B1)
      call build(2, 4, 0, 2)
      u%HubMotion%Orientation(:,:,1) = reshape([1d0,0d0,0d0, 0d0,1d0,0d0, 0d0,0d0,1d0], [3,3])
      do k = 1, 2
         u%BladeRootMotion(k)%Orientation(:,:,1) = u%HubMotion%Orientation(:,:,1)
         do j = 1, 4
            u%BladeMotion(k)%Orientation(:,:,j) = u%HubMotion%Orientation(:,:,1)
         end do
         u%BladeMotion(k)%Orientation(:,:,2) = -u%BladeMotion(k)%Orientation(:,:,2)    ! -identity: -0 entries
         u%BladeMotion(k)%Orientation(:,:,3) = reshape([0d0,-1d0,0d0, 1d0,0d0,0d0, 0d0,0d0,1d0], [3,3]) ! cz = 0 exactly
         u%BladeMotion(k)%Orientation(:,:,4) = reshape([0d0,0d0,1d0, 0d0,1d0,0d0, -1d0,0d0,0d0], [3,3]) ! cy = 0 (gimbal)
      end do
      call sect_setup(5, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_identity_signed_zero', .true.)
      ! identity DCMs whose off-diagonal entries are -0: a product column of three -0 terms is -0 from the first
      ! product but +0 from gfortran's +0 start (B1); twist = -atan2(...) then shows the sign
      do k = 1, 2
         u%BladeRootMotion(k)%Orientation(:,:,1) = reshape([1d0,-0d0,-0d0, -0d0,1d0,-0d0, -0d0,-0d0,1d0], [3,3])
         do j = 1, 4
            u%BladeMotion(k)%Orientation(:,:,j) = u%BladeRootMotion(k)%Orientation(:,:,1)
         end do
      end do
      u%HubMotion%Orientation(:,:,1) = u%BladeRootMotion(1)%Orientation(:,:,1)
      call run_case('l0_bi_negzero_identity', .true.)
      ! mutation #2 (intrinsic matmul started from the first product): hub = half turn about z with -0 off-diagonals,
      ! roots = identity (+0). NSPT's onp = matmul(EulerConstruct(theta), hub) then holds a column whose three products
      ! are all -0 (first-product start -0, the pin's +0 start +0), and orientationAnnulus(3,1) = matmul(e, onp)(3,1)
      ! shows the sign for every blade-node DCM pattern (found by exhaustive search over +-0/+-1 DCMs, scratch script)
      u%HubMotion%Orientation(:,:,1) = reshape([-1d0,-0d0,-0d0, -0d0,-1d0,-0d0, -0d0,-0d0,1d0], [3,3])
      do k = 1, 2
         u%BladeRootMotion(k)%Orientation(:,:,1) = reshape([1d0,0d0,0d0, 0d0,1d0,0d0, 0d0,0d0,1d0], [3,3])
         u%BladeMotion(k)%Orientation(:,:,1) = reshape([1d0,0d0,0d0, 0d0,1d0,0d0, 0d0,0d0,1d0], [3,3])
         u%BladeMotion(k)%Orientation(:,:,2) = reshape([1d0,-0d0,-0d0, -0d0,1d0,-0d0, -0d0,-0d0,1d0], [3,3])
         u%BladeMotion(k)%Orientation(:,:,3) = reshape([-1d0,0d0,-0d0, 0d0,-1d0,-0d0, 0d0,-0d0,1d0], [3,3])
         u%BladeMotion(k)%Orientation(:,:,4) = reshape([1d0,-0d0,0d0, -0d0,-1d0,0d0, -0d0,0d0,-1d0], [3,3])
      end do
      call run_case('l0_bi_mut2_halfturn_hub', .true.)
      ! EqualRealNos at its boundary (audit B4): EulerExtract's cy = |M(1,1)| = t (root DCMs, hub = identity, so the
      ! LAPACK_gemm product is the root DCM itself) and the sector frame's |rHA_perp| = t, t = Tol*{0.5, 1, 1.5, 2}
      call build(4, 4, 0, 4)
      u%HubMotion%Orientation(:,:,1) = reshape([1d0,0d0,0d0, 0d0,1d0,0d0, 0d0,0d0,1d0], [3,3])
      u%HubMotion%Position(:,1) = 0.0_ReKi; u%HubMotion%TranslationDisp(:,1) = 0.0_R8Ki
      do k = 1, 4
         u%BladeRootMotion(k)%Orientation(:,:,1) = reshape([real(k, R8Ki)*0.5_R8Ki*TOL8, 0d0, 1d0, 0d0,1d0,0d0, -1d0,0d0,0d0], [3,3])
         do j = 1, 4
            u%BladeMotion(k)%Orientation(:,:,j) = u%BladeRootMotion(k)%Orientation(:,:,1)
            u%BladeMotion(k)%Position(:,j) = [0.5_ReKi, real(k, ReKi)*0.5_ReKi*TOLR*real(j, ReKi), 0.0_ReKi]
            u%BladeMotion(k)%TranslationDisp(:,j) = 0.0_R8Ki
         end do
      end do
      call sect_setup(5, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_eqr_boundary', .true.)
      ! hub and node coincide: Rel2Hub 0/0 (NaN), SetSectAvgInflow degenerate polar frame (:3476)
      call build(3, 6, 0, 3)
      do k = 1, 3
         u%BladeMotion(k)%Position(:,1) = u%HubMotion%Position(:,1)
         u%BladeMotion(k)%TranslationDisp(:,1) = u%HubMotion%TranslationDisp(:,1)
      end do
      call sect_setup(5, -60d0, 60d0, 0, .false., .true.); call run_case('l0_bi_node_at_hub', .true.)
      ! blade count guards: 4 blades > size(BPitch), hub_theta_x_root smaller than nB; 1 blade; empty blades
      call build(4, 7, 0, 2); call sect_setup(3, -30d0, 45d0, 0, .false., .false.); call run_case('l0_bi_4blades_guards', .true.)
      call build(1, 1, 0, 1); call sect_setup(2, -10d0, 10d0, 0, .false., .true.); call run_case('l0_bi_1blade_1node', .true.)
      call build(3, 0, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_no_nodes', .true.)
      call build(0, 5, 0, 0); call sect_setup(5, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_no_blades', .true.)
      ! sector averaging branches: MHK with and without SeaState (PosOffset), nPer 1 (dpsi = x/0), 2, 11
      call build(3, 12, 0, 3); call sect_setup(5, -60d0, 60d0, 1, .false., .true.); call run_case('l0_bi_sect_mhk_ifw', .true.)
      call sect_setup(5, -60d0, 60d0, 2, .true., .false.); call run_case('l0_bi_sect_mhk_seastate', .true.)
      call sect_setup(1, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_sect_nper1', .true.)
      call sect_setup(11, -90d0, 30d0, 0, .false., .true.); call run_case('l0_bi_sect_nper11', .true.)
      ! fallbacks: wind failure at a middle node, tower failure, External field, non-uniform weighting, no FlowField
      call sect_setup(5, -60d0, 60d0, 0, .false., .true.); FF%xFail = u%BladeMotion(2)%Position(1,6) - 0.01_ReKi
      FF%xFail = maxval(u%BladeMotion(1)%Position(1,:)) + 1e-3_ReKi
      call run_case('l0_bi_sect_ifw_fails', .true.)
      call sect_setup(5, -60d0, 60d0, 2, .true., .false.); WF%xFail = minval(u%BladeMotion(3)%Position(1,:)) + 1e-3_ReKi
      call run_case('l0_bi_sect_wave_fails', .true.)
      call sect_setup(5, -60d0, 60d0, 0, .false., .true.); FF%xWarn = maxval(u%BladeMotion(2)%Position(1,:))
      call run_case('l0_bi_sect_ifw_warns', .true.)
      call sect_setup(5, -60d0, 60d0, 0, .false., .true.); twr_fail = .true.; call run_case('l0_bi_sect_twr_fails', .true.)
      call sect_setup(5, -60d0, 60d0, 0, .false., .true.); FF%FieldType = Ext_FieldType_stub
      call run_case('l0_bi_sect_external_field', .true.)
      call sect_setup(5, -60d0, 60d0, 0, .false., .true.); pAD%SA_Weighting = 2; call run_case('l0_bi_sect_weighting2', .true.)
      call sect_setup(5, -60d0, 60d0, 0, .false., .true.); pAD%FlowField => null(); call run_case('l0_bi_sect_no_flowfield', .true.)
      twr_fail = .false.
      call k34_cases()
   end subroutine

   ! ---------------------------------------------------------------- K3/K4 fixed cases (card, "K3/K4 audit")
   subroutine set_wind(v, tvel0)        ! every node: DisturbedInflow = SectAvgInflow = v; TranslationVel = 0 if tvel0
      real(ReKi), intent(in) :: v(3)
      logical, intent(in) :: tvel0
      integer :: j, k
      do k = 1, p%NumBlades
         do j = 1, p%NumBlNds
            m0%DisturbedInflow(:,j,k) = v; m0%SectAvgInflow(:,j,k) = v
            if (tvel0) u%BladeMotion(k)%TranslationVel(:,j) = 0.0_ReKi
         end do
      end do
   end subroutine
   subroutine k34_cases()
      integer :: j, k, i
      real(R8Ki) :: xh(3), t, a, tb
      real(R8Ki), parameter :: CTH(3) = [1.4393914484395847d0, 1.7711613933941797d0, -1.5722122374486518d0]
      real(R8Ki), parameter :: CPH(3) = [1.1825099906631675d0, 1.2388607945757406d0, 0.12384183082866529d0]
      real(R8Ki), parameter :: FR(7) = [-1d-3, -1d-6, -1d-12, 0d0, 1d-12, 1d-6, 1d-3], FQ(5) = [0.5d0, 1d0, 1.5d0, 2d0, 3d0]
      real(ReKi) :: v(3)
      character(48) :: nm
      ! rotor sizes of the r-tests: 5MW 3 x 19 (l0_bi_random3x19), AWT_YFix and MHK_RM1 2 x 32
      call build(2, 32, 0, 2); call sect_setup(5, -60d0, 60d0, 0, .false., .true.); call run_case('l0_bi_k4_size_2x32', .true.)
      ! Skew_Mod = orthogonal: SetDisturbedInflow projects the inflow on x_hat_disk (:3390-3397): wind || disk normal,
      ! windCrossDisk ~ 0 (psiSkewOffset = PiBy2 branch), chi0 ~ 0
      call build(3, 19, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.)
      xh = u%HubMotion%Orientation(1,:,1)
      do k = 1, 3
         do j = 1, 19
            m0%DisturbedInflow(:,j,k) = real(dot_product(m0%DisturbedInflow(:,j,k), xh) * xh, ReKi)
         end do
      end do
      call run_case('l0_bi_k4_skew_orth', .false.)
      ! zero relative wind (DisturbedInflow = TranslationVel node by node: V_diskAvg = 0 exactly): x_hat_wind = 0,
      ! yaw = tilt = chi0 = 0 branches, TSR = 0 branch, DiskAvgValues tmp_sz = 0 branch (y/z_hat_disk = hub rows)
      call build(3, 7, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.)
      do k = 1, 3
         do j = 1, 7
            m0%DisturbedInflow(:,j,k) = u%BladeMotion(k)%TranslationVel(:,j)
         end do
      end do
      call run_case('l0_bi_k4_zero_wind', .false.)
      ! signed zeros: x_hat_disk = (1, -0, 0) and wind (8, 0, 0): tmp_skewVec(3) = -0, yaw = SIGN(0, -0) = -0;
      ! SkewVec(3) = -0: chi0 = SIGN(0, -1) = -0 (BEM_Mod /= 2D); psiSkewOffset = PiBy2 (no cross wind)
      call build(3, 5, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.)
      u%HubMotion%Orientation(:,:,1) = reshape([1d0,-0d0,0d0, -0d0,1d0,0d0, 0d0,0d0,1d0], [3,3])
      call set_wind([8.0_ReKi, 0.0_ReKi, 0.0_ReKi], .true.)
      call run_case('l0_bi_k4_negzero_yaw', .false.)
      ! x_hat_disk = (-1, 0, 0) (half turn about z): tmp_skewVec(2) = 0*(-1) - 1*0 = -0, tilt = SIGN(pi, -0) = -pi
      u%HubMotion%Orientation(:,:,1) = reshape([-1d0,0d0,0d0, 0d0,-1d0,0d0, 0d0,0d0,1d0], [3,3])
      call run_case('l0_bi_k4_negzero_tilt', .false.)
      ! DiskAvgValues Azimuth = 0 branch: hub identity, wind (8, 3, 0): y_hat_disk = (0,-1,0), z_hat_disk = (0,0,-1)
      ! exactly; root DCM row 3 = (1, 0, 0) is orthogonal to both
      u%HubMotion%Orientation(:,:,1) = reshape([1d0,0d0,0d0, 0d0,1d0,0d0, 0d0,0d0,1d0], [3,3])
      call set_wind([8.0_ReKi, 3.0_ReKi, 0.0_ReKi], .true.)
      do k = 1, 3
         u%BladeRootMotion(k)%Orientation(:,:,1) = reshape([0d0,0d0,1d0, 1d0,0d0,0d0, 0d0,1d0,0d0], [3,3])
      end do
      ! one zero dot product only (blade 2: sy = -0, s = -1: atan2 = -pi; blade 3: sy ~ 1e-17 within Tol, s = -1: ~pi)
      u%BladeRootMotion(2)%Orientation(:,:,1) = reshape([0d0,0d0,0d0, 1d0,0d0,0d0, 0d0,1d0,1d0], [3,3])
      u%BladeRootMotion(3)%Orientation(:,:,1) = reshape([0d0,0d0,0d0, 1d0,0d0,1d-17, 0d0,1d0,-1d0], [3,3])
      call run_case('l0_bi_k4_azimuth_zero', .false.)
      ! the acos clamps act: |ratio| = 1 + 2^-52 after rounding (found by a double emulation of the pin's chain, scratch
      ! script): x_hat_disk = (cos ph cos th, cos ph sin th, sin ph), wind = 8 x_hat_disk on 15 nodes; 1, 2 for DP (yaw/tilt,
      ! chi0), 3 for SP (yaw)
      do i = 1, 3
         t = CTH(i); a = CPH(i)
         call build(3, 5, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.)
         u%HubMotion%Orientation(:,:,1) = transpose(reshape([cos(a)*cos(t), cos(a)*sin(t), sin(a), -sin(t), cos(t), 0d0, &
                                                             -sin(a)*cos(t), -sin(a)*sin(t), cos(a)], [3,3]))
         call set_wind(real(8.0_R8Ki * u%HubMotion%Orientation(1,:,1), ReKi), .true.)
         write(nm, '(a,i0)') 'l0_bi_k4_clamp_', i
         call run_case(nm, .false.)
      end do
      ! windCrossDiskMag <= 0.01_ReKi (an R8Ki compared with a ReKi literal): hub identity, wind at an angle whose sine is
      ! near real(0.01_ReKi, R8Ki), both sides
      tb = real(0.01_ReKi, R8Ki)
      do i = 1, 7
         t = tb * (1.0_R8Ki + FR(i))
         a = asin(t)
         v = real(8.0_R8Ki * [cos(a), sin(a), 0.0_R8Ki], ReKi)
         call set_wind(v, .true.)
         write(nm, '(a,i0)') 'l0_bi_k4_crossdisk_threshold_', i
         call run_case(nm, .false.)
      end do
      ! windCrossDiskMag exactly at the threshold (1 blade, 2 equal nodes, hub identity: mag = |x_hat_wind(2)| exactly):
      ! DP 0.01d0, SP real(0.01_ReKi, R8Ki); and (SP) a mag strictly between real(0.01_ReKi, R8Ki) and 0.01d0 (the
      ! literal's kind decides). Inputs found by an emulation of the pin's chain in float/double (scratch script).
      call build(1, 2, 0, 1); call sect_setup(5, -60d0, 60d0, 0, .false., .false.)
      u%HubMotion%Orientation(:,:,1) = reshape([1d0,0d0,0d0, 0d0,1d0,0d0, 0d0,0d0,1d0], [3,3])
      call set_wind([8.0_ReKi, real(merge(0.080004000300025d0, 0.08000399172306061d0, ReKi == 8), ReKi), 0.0_ReKi], .true.)
      call run_case('l0_bi_k4_crossdisk_exact', .false.)
      call set_wind(real([8.0d0, -0.006832838524132967d0, 0.0797116756439209d0], ReKi), .true.)
      call run_case('l0_bi_k4_crossdisk_gap', .false.)
      ! EqualRealNos boundaries: V_dot_x = t (TSR branch), t = Tol*{0.5, 1, 1.5, 2, 3}; |V_diskAvg| stays O(1)
      do i = 1, 5
         t = real(TOLR, R8Ki) * FQ(i)
         call set_wind([real(t, ReKi), 5.0_ReKi, 0.0_ReKi], .true.)
         write(nm, '(a,i0)') 'l0_bi_k4_eqr_vdotx_', i
         call run_case(nm, .false.)
      end do
      ! allocation state (audit A-alloc): m%BEMT_u(1) psi_s and UserProp unallocated, BEMT_u(2) psi_s and UserProp of
      ! other sizes: the pin's whole-array assignments (psi_s = Azimuth, UserProp = u%UserProp) reallocate them; the
      ! shim then keeps the pin's body (psi_s) or the same assignment (UserProp). Polar writes psi_s(k): not run there.
      call build(3, 9, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.)
      deallocate(m0%BEMT_u(1)%psi_s, m0%BEMT_u(1)%UserProp, m0%BEMT_u(2)%psi_s, m0%BEMT_u(2)%UserProp)
      allocate(m0%BEMT_u(2)%psi_s(5), m0%BEMT_u(2)%UserProp(2, 2)); m0%BEMT_u(2)%psi_s = -7; m0%BEMT_u(2)%UserProp = -7
      apm_on = [.true., .false., .true.]
      call run_case('l0_bi_k4_alloc_unalloc_badsize', .false.)
      apm_on = .true.
      ! polar with 2 nodes (smallest the kernel takes), 1 node (the pin's body: drdz(2,k) read past the column)
      call build(2, 2, 0, 2); call sect_setup(3, -30d0, 30d0, 0, .false., .false.); call run_case('l0_bi_k4_2nodes', .true.)
      ! node at the hub, polar: dz = 0 between coincident nodes (drdz = 0 branch), NaN orientationAnnulus
      call build(3, 6, 0, 3)
      do k = 1, 3
         u%BladeMotion(k)%Position(:,2) = u%BladeMotion(k)%Position(:,1)
         u%BladeMotion(k)%TranslationDisp(:,2) = u%BladeMotion(k)%TranslationDisp(:,1)
         u%BladeRootMotion(k)%Position(:,1) = u%HubMotion%Position(:,1)
         u%BladeRootMotion(k)%TranslationDisp(:,1) = u%HubMotion%TranslationDisp(:,1)
      end do
      call sect_setup(5, -60d0, 60d0, 0, .false., .false.); call run_case('l0_bi_k4_coincident_nodes', .false.)
   end subroutine

   ! AeroProjMod not 1..3: the pin writes 'AeroProjMod not supported - should never happen' and STOPs; the shim keeps
   ! that body (ctest l0_bi_apm_invalid expects the message). Run only on request (it ends the process).
   subroutine apm_invalid_case()
      integer(IntKi) :: es
      character(ErrMsgLen) :: em
      type(RotMiscVarType) :: mp
      if (trim(only) /= 'l0_bi_apm_invalid') return
      call build(3, 5, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .false.)
      p%AeroProjMod = 4; mp = m0
      write(*,'(a)') 'l0_bi_apm_invalid: port path'
      call SetInputsForBEMT_ofk(p, pAD, u, ri, mp, 1, es, em)
      write(*,'(a)') 'l0_bi_apm_invalid: FAIL (no STOP)'
   end subroutine

   ! ---------------------------------------------------------------- A6/A7/P6: two instances interleaved
   subroutine handles_case()
      type(RotMiscVarType) :: ma, mb, ra, rb
      integer(IntKi) :: es, es2
      character(ErrMsgLen) :: em, em2
      integer :: it
      integer(c_long_long) :: n1, n2
      if (.not. want('l0_bi_handles')) return
      cname = 'l0_bi_handles'; ncase = ncase + 1
      call build(3, 15, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .true.)
      ma = m0; mb = m0; ra = m0; rb = m0
      ! the scratch is per thread (no handle per instance, S2/S3 rule): reset it, so that the count starts here
      call ofk_bi_free(ma)
      do it = 1, 6
         p%NumBlNds = merge(15, 9, mod(it, 2) == 1)   ! instance b sees fewer nodes (a smaller buffer request)
         call SetSectAvgInflow_ofk(1.0_DbKi*it, p, pAD, u, ri, ma, es, em)
         call SetSectAvgInflow_ref(1.0_DbKi*it, p, pAD, u, ri, ra, es2, em2)
         call cmpr(1, 'handles:a', reshape(ma%SectAvgInflow, [size(ma%SectAvgInflow)]), reshape(ra%SectAvgInflow, [size(ra%SectAvgInflow)]))
         call SetSectAvgInflow_ofk(2.0_DbKi*it, p, pAD, u, ri, mb, es, em)
         call SetSectAvgInflow_ref(2.0_DbKi*it, p, pAD, u, ri, rb, es2, em2)
         call cmpr(1, 'handles:b', reshape(mb%SectAvgInflow, [size(mb%SectAvgInflow)]), reshape(rb%SectAvgInflow, [size(rb%SectAvgInflow)]))
         if (it == 1) n1 = ofk_bi_stats(ma, 4_c_int*merge(2, 1, ReKi == 8))
      end do
      p%NumBlNds = 15
      n2 = ofk_bi_stats(ma, 4_c_int*merge(2, 1, ReKi == 8))
      write(*,'(a,i0,a,i0)') 'l0_bi_handles: scratch allocations (both instances, this thread) after call 1: ', n1, ', after call 6: ', n2
      if (n1 /= 1 .or. n2 /= 1) then
         nfail = nfail + 1; write(*,*) 'FAIL l0_bi_handles: P6 (allocations after the first call)'
      end if
      call ofk_bi_free(ma); call ofk_bi_free(mb)
      if (ofk_bi_stats(ma, 4_c_int*merge(2, 1, ReKi == 8)) /= 0) then
         nfail = nfail + 1; write(*,*) 'FAIL l0_bi_handles: free'
      end if
   end subroutine

   ! ---------------------------------------------------------------- random cases
   subroutine random_cases()
      integer :: i, nB, nN, kind
      character(48) :: nm
      do i = 1, ncases
         nB = irand(1, 4); nN = irand(1, 60); kind = irand(0, 3)
         if (rnd() < 0.3d0) kind = 0
         write(nm, '(a,i0)') 'random_', i
         call build(nB, nN, kind, irand(0, 4))
         call sect_setup(irand(2, 9), urand(-90d0, 0d0), urand(0d0, 90d0), irand(0, 2), rnd() < 0.3d0, rnd() < 0.5d0)
         if (rnd() < 0.1d0) u%HubMotion%Orientation(:,:,1) = EulerConstruct([0d0, 0d0, urand(-3d0, 3d0)])
         call run_case(nm, .true.)
      end do
   end subroutine

   subroutine l0_main()
      integer :: iv
      call NWTC_Init(EchoLibVer=.false.)
      if (env_int('OFK_L0_PERF', 0) /= 0) then
         call perf_main(); return
      end if
      VBITWISE(3) = env_int('OFK_L0_FMA_BITWISE', 0) /= 0
      seed = env_int('OFK_L0_SEED', 1); ncases = env_int('OFK_L0_CASES', 300)
      info = env_int('OFK_L0_INFO', 0) /= 0
      call get_environment_variable('OFK_L0_ONLY', only)
      call get_environment_variable('OFK_L0_DUMP', dumpfile)
      dump = len_trim(dumpfile) > 0
      if (dump) open(newunit=iu, file=trim(dumpfile), access='stream', form='unformatted', status='replace')
      rng = seed; nfail = 0; ncase = 0
      write(*,'(a,i0,a,i0,a,i0)') 'l0_bi: seed ', seed, ' random cases ', ncases, ' ReKi ', ReKi
      call apm_invalid_case()
      call fixed_cases()
      call handles_case()
      call random_cases()
      call destroy()
      do iv = 1, NV
         write(*,'(a,a12,a,i0,a,i0,a,i0,a,es10.3,2a)') 'variant ', VNAME(iv), ': differing values ', nbit(iv), ' of ', &
            nval(iv), ' (2pi wraps ', nwrap(iv), '); worst rel ', worst(iv), ' at ', trim(worst_case(iv))
      end do
      write(*,'(a,i0,a,i0,a,i0)') 'l0_bi: cases ', ncase, ', variants ', NV, ', failures ', nfail
      write(*,'(a,i0,a,i0)') 'stub wind calls ', n_ifw_calls, ', stub tower calls ', n_twr_calls
      if (dump) close(iu)
      if (nfail > 0) then
         write(*,*) 'l0_bi: FAIL'; stop 1
      end if
      write(*,*) 'l0_bi: PASS'
   end subroutine

   ! ---------------------------------------------------------------- timing (P1/P4): us per call, best of 5
   subroutine perf_main()
      integer :: in, iv, rep, it, nit, nN
      integer, parameter :: NS(5) = [19, 49, 100, 200, 300]
      integer(8) :: c0, c1, cr
      real(8) :: tbest(0:NV), tt
      type(RotMiscVarType) :: mm
      real(R8Ki), allocatable :: tw(:,:)
      integer(IntKi) :: es
      character(ErrMsgLen) :: em
      character(16) :: what(5) = [character(16) :: 'NSPT+pitch', 'Polar R2H+TTC', 'SectAvg n5 twr', 'SetInpBEMT apm1', &
                                  'SetInpBEMT apm2']
      integer :: iw, k
      rng = 1
      write(*,'(a)') 'perf: us per call (one rotor, 3 blades x nN nodes), best of 5; pin = the extracted pin routines'
      write(*,'(a16,a6,5a13)') 'routine', 'nN', 'pin', (VNAME(iv), iv = 1, NV)
      do iw = 1, 5
         do in = 1, size(NS)
            nN = NS(in)
            call build(3, nN, 0, 3); call sect_setup(5, -60d0, 60d0, 0, .false., .true.)
            if (allocated(tw)) deallocate(tw)
            allocate(tw(nN, 3))
            nit = max(20, 200000 / nN)
            do iv = 0, NV
               if (iv > 0) call ofk_bi_set_variant(int(VMODE(iv), c_int), int(VGEMM(iv), c_int))
               tbest(iv) = huge(1d0)
               do rep = 1, 5
                  mm = m0
                  call system_clock(c0, cr)
                  do it = 1, nit
                     select case (iw)
                     case (1)
                        if (iv == 0) then
                           call StorePitchAndAzimuth_ref(p, u, mm, es, em)
                           call Calculate_MeshOrientation_NoSweepPitchTwist_ref(p, u, mm, tw, mm%Toe, mm%Cant, es, em)
                        else
                           call StorePitchAndAzimuth_ofk(p, u, mm, es, em)
                           call Calculate_MeshOrientation_NoSweepPitchTwist_ofk(p, u, mm, tw, mm%Toe, mm%Cant, es, em)
                        end if
                     case (2)
                        do k = 1, 3
                           if (iv == 0) then
                              call Calculate_MeshOrientation_Rel2Hub_ref(u%BladeMotion(k), u%HubMotion, &
                                   u%HubMotion%Orientation(1,:,1), mm%orientationAnnulus(:,:,:,k))
                              call TwistToeCant_FromLocalPolar_ref(u%BladeMotion(k), mm%orientationAnnulus(:,:,:,k), tw(:,k), mm%Toe(:,k), mm%Cant(:,k))
                           else
                              call Calculate_MeshOrientation_Rel2Hub_ofk(u%BladeMotion(k), u%HubMotion, &
                                   u%HubMotion%Orientation(1,:,1), mm%orientationAnnulus(:,:,:,k))
                              call TwistToeCant_FromLocalPolar_ofk(u%BladeMotion(k), mm%orientationAnnulus(:,:,:,k), tw(:,k), mm%Toe(:,k), mm%Cant(:,k))
                           end if
                        end do
                     case (3)
                        if (iv == 0) then
                           call SetSectAvgInflow_ref(1.0_DbKi, p, pAD, u, ri, mm, es, em)
                        else
                           call SetSectAvgInflow_ofk(1.0_DbKi, p, pAD, u, ri, mm, es, em)
                        end if
                     case (4, 5)   ! SetInputsForBEMT (K3 + K4 + StorePitchAndAzimuth), SectAvg off, BEM_Mod 2
                        p%AeroProjMod = iw - 3; p%BEM_Mod = 2; pAD%SectAvg = .false.
                        if (iv == 0) then
                           call SetInputsForBEMT_ref(p, pAD, u, ri, mm, 1, es, em)
                        else
                           call SetInputsForBEMT_ofk(p, pAD, u, ri, mm, 1, es, em)
                        end if
                     end select
                  end do
                  call system_clock(c1)
                  tt = real(c1 - c0, 8) / real(cr, 8) / nit * 1d6
                  tbest(iv) = min(tbest(iv), tt)
               end do
            end do
            call ofk_bi_set_variant(-1_c_int, -1_c_int)
            write(*,'(a16,i6,5f13.3)') what(iw), nN, tbest
         end do
      end do
   end subroutine
end module l0_bi_mod

program l0_bi
   use l0_bi_mod
   call l0_main()
end program

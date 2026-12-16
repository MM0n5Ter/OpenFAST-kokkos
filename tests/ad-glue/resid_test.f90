!> Unit ad-glue: AD_CalcConstrStateResidual, the Fortran glue against the C++ glue. Nothing in OpenFAST calls this public
!! routine (nor AD_JacobianPConstrState, the only caller of RotCalcConstrStateResidual), so no r-test reaches it.
!! The AeroDyn driver's own subroutines initialise case 1 of the driver file given on the command line and take 3 steps;
!! then, with the blade inflow scaled by 1.1, the residual of a perturbed constraint state (phi + 0.01) is computed 4 times:
!! the default (C++ glue) and OFK_ADG=fortran,
!! each first into a z_residual whose BEMT%phi is not allocated (the copy branch) and then into the allocated one.
!! PASS: same ErrStat and ErrMsg, phi bitwise equal in all four, and not all zero.
!! Then AD_CalcOutput with the optional NeedWriteOutput present, which no caller in OpenFAST passes: .false. must leave
!! y%WriteOutput untouched and .true. must fill it, the same in both glues.
program resid_test
   use iso_c_binding
   use AeroDyn_Driver_Subs, only: dat, Dvr_Init, Dvr_InitCase, Dvr_TimeStep
   use AeroDyn, only: AD_CalcConstrStateResidual, AD_CalcOutput
   use AeroDyn_Types
   use NWTC_Library
   implicit none
   interface
      integer(c_int) function setenv(name, val, ow) bind(C, name='setenv')
         import; character(kind=c_char), intent(in) :: name(*), val(*); integer(c_int), value :: ow
      end function
      integer(c_int) function unsetenv(name) bind(C, name='unsetenv')
         import; character(kind=c_char), intent(in) :: name(*)
      end function
   end interface
   type(AD_ConstraintStateType) :: zp, zr(2)
   real(ReKi), allocatable :: phi(:,:,:), wo(:,:)
   integer(IntKi) :: need, nfailW
   integer(IntKi) :: es(4), nt, iR, k, mode, pass, nfail, rc
   character(ErrMsgLen) :: em(4)
   real(DbKi) :: t
   logical :: bitsEqual

   call Dvr_Init(dat%dvr, dat%ADI, dat%FED, dat%SeaSt, dat%errStat, dat%errMsg); call chk('Dvr_Init')
   call Dvr_InitCase(1, dat%dvr, dat%ADI, dat%FED, dat%SeaSt, dat%errStat, dat%errMsg); call chk('Dvr_InitCase')
   do nt = 1, 3
      call Dvr_TimeStep(nt, dat%dvr, dat%ADI, dat%FED, dat%SeaSt, dat%errStat, dat%errMsg); call chk('Dvr_TimeStep')
   end do
   t = 3*dat%dvr%dt
   call AD_CopyConstrState(dat%ADI%z(1)%AD, zp, MESH_NEWCOPY, dat%errStat, dat%errMsg); call chk('copy z')
   do iR = 1, size(zp%rotors)
      zp%rotors(iR)%BEMT%phi = zp%rotors(iR)%BEMT%phi + 0.01_ReKi
   end do
   ! blade inflow that differs from that of the last step, so that the SetInputs call inside the residual matters
   do k = 1, size(dat%ADI%m%AD%Inflow(1)%RotInflow(1)%Blade)
      dat%ADI%m%AD%Inflow(1)%RotInflow(1)%Blade(k)%InflowVel = 1.1_ReKi * dat%ADI%m%AD%Inflow(1)%RotInflow(1)%Blade(k)%InflowVel
   end do
   iR = 1
   allocate(phi(size(zp%rotors(iR)%BEMT%phi,1), size(zp%rotors(iR)%BEMT%phi,2), 4))
   k = 0
   do mode = 2, 1, -1                                 ! 2: C++ glue, 1: Fortran glue. C++ first: it must refresh m%BEMT_u itself
      if (mode == 1) then
         rc = setenv('OFK_ADG'//c_null_char, 'fortran'//c_null_char, 1_c_int)
      else
         rc = unsetenv('OFK_ADG'//c_null_char)
      end if
      allocate(zr(mode)%rotors(size(zp%rotors)))      ! the pin indexes z_residual%rotors: only BEMT%phi may be unallocated
      do pass = 1, 2                                  ! 1: zr(mode)%rotors(:)%BEMT%phi not allocated, 2: allocated
         k = k + 1
         call AD_CalcConstrStateResidual(t, dat%ADI%u(2)%AD, dat%ADI%p%AD, dat%ADI%x(1)%AD, dat%ADI%xd(1)%AD, zp, &
                                         dat%ADI%OtherState(1)%AD, dat%ADI%m%AD, zr(mode), es(k), em(k))
         if (.not. allocated(zr(mode)%rotors(iR)%BEMT%phi)) then
            write(*,'(a,i0)') 'resid_test: FAIL: z_residual phi not allocated after call ', k; error stop 1
         end if
         phi(:,:,k) = zr(mode)%rotors(iR)%BEMT%phi
      end do
   end do
   nfail = 0
   do k = 2, 4
      bitsEqual = all(transfer(phi(:,:,k), [1_1]) == transfer(phi(:,:,1), [1_1]))
      if (.not. bitsEqual .or. es(k) /= es(1) .or. em(k) /= em(1)) nfail = nfail + 1
   end do
   ! AD_CalcOutput with NeedWriteOutput present (no caller in OpenFAST passes it): .false. must leave y%WriteOutput alone
   allocate(wo(size(dat%ADI%y%AD%rotors(iR)%WriteOutput), 4))
   k = 0; nfailW = 0
   do mode = 1, 2
      if (mode == 1) then
         rc = setenv('OFK_ADG'//c_null_char, 'fortran'//c_null_char, 1_c_int)
      else
         rc = unsetenv('OFK_ADG'//c_null_char)
      end if
      do need = 0, 1
         k = k + 1
         dat%ADI%y%AD%rotors(iR)%WriteOutput = -777.0_ReKi
         call AD_CalcOutput(t, dat%ADI%u(2)%AD, dat%ADI%p%AD, dat%ADI%x(1)%AD, dat%ADI%xd(1)%AD, dat%ADI%z(1)%AD, &
                            dat%ADI%OtherState(1)%AD, dat%ADI%y%AD, dat%ADI%m%AD, es(k), em(k), NeedWriteOutput=(need == 1))
         wo(:,k) = dat%ADI%y%AD%rotors(iR)%WriteOutput
      end do
   end do
   if (.not. all(wo(:,1) == -777.0_ReKi) .or. all(wo(:,2) == -777.0_ReKi)) nfailW = nfailW + 1   ! the Fortran glue itself
   do k = 3, 4
      if (.not. all(transfer(wo(:,k), [1_1]) == transfer(wo(:,k-2), [1_1])) .or. es(k) /= es(k-2) .or. em(k) /= em(k-2)) nfailW = nfailW + 1
   end do
   write(*,'(a,i0,a,i0)') 'resid_test: AD_CalcOutput with NeedWriteOutput=.false./.true.: ', size(wo,1), ' channels, mismatches ', nfailW
   nfail = nfail + nfailW
   write(*,'(a,i0,a,i0,a,es12.4,a,i0,a,i0)') 'resid_test: phi ', size(phi,1), ' x ', size(phi,2), ', max |residual| ', &
      maxval(abs(phi(:,:,1))), ', ErrStat ', es(1), ', mismatches in all: ', nfail
   if (nfail /= 0 .or. .not. any(phi(:,:,1) /= 0.0_ReKi)) then
      write(*,'(a)') 'resid_test: FAIL'; error stop 1
   end if
   write(*,'(a)') 'resid_test: PASS'
contains
   subroutine chk(what)
      character(*), intent(in) :: what
      if (dat%errStat >= AbortErrLev) then
         write(*,'(4a)') 'resid_test: FAIL in ', what, ': ', trim(dat%errMsg); error stop 2
      end if
   end subroutine
end program

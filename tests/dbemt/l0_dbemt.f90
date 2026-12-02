program l0_dbemt
   use, intrinsic :: iso_fortran_env, only: int8
   use NWTC_Library, only: IntKi, ReKi, DbKi, ErrID_None, ErrID_Fatal, ErrID_Severe, ErrMsgLen
   use DBEMT_Types
   use DBEMT, only: init => DBEMT_Init, step => DBEMT_UpdateStates, reset => DBEMT_ReInit
   use DBEMT_ref, only: init_ref => DBEMT_Init, step_ref => DBEMT_UpdateStates, reset_ref => DBEMT_ReInit
   use DBEMT, only: output => DBEMT_CalcOutput, deriv => DBEMT_CalcContStateDeriv
   use DBEMT_ref, only: output_ref => DBEMT_CalcOutput, deriv_ref => DBEMT_CalcContStateDeriv
   implicit none

   integer(IntKi) :: mode

   do mode = 1, 3
      call run_case(mode)
   end do
   print *, 'DBEMT candidate and pinned Fortran reference agree for modes 1, 2 and 3'

contains

   subroutine run_case(mode)
      integer(IntKi), intent(in) :: mode
      real(DbKi), parameter :: dt = 0.05_DbKi
      type(DBEMT_InitInputType) :: config
      type(DBEMT_InitOutputType) :: init_output
      type(DBEMT_InputType) :: u(2), u_ref(2)
      type(DBEMT_ParameterType) :: p, p_ref
      type(DBEMT_ContinuousStateType) :: x, x_ref
      type(DBEMT_OtherStateType) :: state, state_ref
      type(DBEMT_MiscVarType) :: misc, misc_ref
      integer(IntKi) :: status, status_ref, n, i, j, sample, replay, history, limit_case, attempt
      character(ErrMsgLen) :: message, message_ref
      real(DbKi) :: times(2), start_time, step_time
      real(ReKi) :: sample_step, y(2), y_ref(2), expected_span, expected_tau2
      type(DBEMT_ElementContinuousStateType) :: dxdt, dxdt_ref, previous_state
      type(DBEMT_ElementContinuousStateType) :: previous_history(4)

      config%DBEMT_Mod = mode
      config%numNodes = 2
      config%numBlades = 2
      config%tau1_const = 0.8_ReKi
      allocate(config%rlocal(2,2))
      config%rlocal = reshape([15.0_ReKi, 42.0_ReKi, 20.0_ReKi, 45.0_ReKi], [2,2])

      call init(config, u(1), p, x, state, misc, dt, init_output, status, message)
      if (status /= ErrID_None) error stop trim(message)
      call init_ref(config, u_ref(1), p_ref, x_ref, state_ref, misc_ref, dt, init_output, status, message)
      if (status /= ErrID_None) error stop trim(message)
      allocate(u(2)%element(2,2))

      do replay = 1, 3
         if (replay > 1) then
            call reset(p, x, state, misc)
            call reset_ref(p_ref, x_ref, state_ref, misc_ref)
         end if
         start_time = 0.0_DbKi
         if (replay == 3) start_time = 2.0_DbKi**20
         do n = 0, 7
            step_time = start_time + n * dt
            times = [step_time, start_time + (n + 1) * dt]
            ! Keep the second sample inside the step so the final stage extrapolates.
            if (replay == 3 .and. mode == 3) times(2) = step_time + 0.75_DbKi * dt
            do sample = 1, 2
               sample_step = real(n + sample - 1, ReKi)
               u(sample)%R_disk = 45.0_ReKi
               u(sample)%Un_disk = 8.0_ReKi + 0.1_ReKi * sample_step
               u(sample)%AxInd_disk = 0.2_ReKi
               do j = 1, 2
                  do i = 1, 2
                     u(sample)%element(i,j)%spanRatio = config%rlocal(i,j) / 50.0_ReKi + 0.002_ReKi * sample_step
                     u(sample)%element(i,j)%vind_s = [-1.0_ReKi - i - 0.2_ReKi * sample_step, &
                                                       0.1_ReKi * j + 0.03_ReKi * sample_step]
                  end do
               end do
            end do
            u_ref = u

            do j = 1, 2
               do i = 1, 2
                  ! Exercise output on both sides of the first state update.
                  if (n == 0) then
                     call output(i, j, times(1), u(1), y, p, x, state, misc, status, message)
                     call output_ref(i, j, times(1), u_ref(1), y_ref, p_ref, x_ref, state_ref, misc_ref, &
                                     status_ref, message_ref)
                     call compare_output(y, y_ref, status, status_ref, message, message_ref)
                     if (any(y /= u(1)%element(i,j)%vind_s)) error stop 'First output is not quasi-steady'
                  end if
                  call step(i, j, times(1), n, u, times, p, x, state, misc, status, message)
                  call step_ref(i, j, times(1), n, u_ref, times, p_ref, x_ref, state_ref, misc_ref, &
                                status_ref, message_ref)
                  if (status /= ErrID_None .or. status_ref /= status .or. message_ref /= message) then
                     print *, 'Status or message mismatch', mode, replay, n, i, j, status, status_ref
                     error stop trim(message)
                  end if
                  call compare(x%element(i,j), x_ref%element(i,j), 'state')
                  call compare_bits([state%tau1, state%tau2], [state_ref%tau1, state_ref%tau2], 'time constants')
                  if (mode == 2) then
                     expected_span = u(1)%element(i,j)%spanRatio
                  else
                     expected_span = p%spanRatio(i,j)
                  end if
                  expected_tau2 = (0.39 - 0.26*expected_span**2) * state%tau1
                  call compare_bits([state%tau2, 0.0_ReKi], [expected_tau2, 0.0_ReKi], 'mode-specific radius')
                  call output(i, j, times(2), u(2), y, p, x, state, misc, status, message)
                  call output_ref(i, j, times(2), u_ref(2), y_ref, p_ref, x_ref, state_ref, misc_ref, &
                                  status_ref, message_ref)
                  call compare_output(y, y_ref, status, status_ref, message, message_ref)
                  call compare_bits(y, real(x%element(i,j)%vind, ReKi), 'output after update')
                  call deriv(i, j, times(2), u(2)%element(i,j), p, x%element(i,j), state, misc, dxdt, status, message)
                  call deriv_ref(i, j, times(2), u_ref(2)%element(i,j), p_ref, x_ref%element(i,j), state_ref, misc_ref, &
                                 dxdt_ref, status_ref, message_ref)
                  if (status /= status_ref .or. message /= message_ref) error stop 'Derivative status mismatch'
                  if (mode == 3) then
                     if (status /= ErrID_None) error stop 'Continuous derivative failed'
                     call compare(dxdt, dxdt_ref, 'direct derivative')
                  else
                     if (status == ErrID_None) error stop 'Discrete derivative should be rejected'
                  end if
                  if (state%areStatesInitialized(i,j) .neqv. state_ref%areStatesInitialized(i,j)) &
                     error stop 'Initialization flag mismatch'
                  if (mode == 3) then
                     if (state%n(i,j) /= state_ref%n(i,j)) error stop 'History step mismatch'
                     do history = 1, size(state%xdot)
                        call compare(state%xdot(history)%element(i,j), state_ref%xdot(history)%element(i,j), 'history')
                     end do
                  end if
               end do
            end do
         end do
         if (mode == 3) then
            ! Repeat the final step index and verify that only the derivative at n is refreshed.
            i = 2
            j = 2
            do history = 1, size(previous_history)
               previous_history(history) = state%xdot(history)%element(i,j)
            end do
            call step(i, j, times(1), 7_IntKi, u, times, p, x, state, misc, status, message)
            call step_ref(i, j, times(1), 7_IntKi, u_ref, times, p_ref, x_ref, state_ref, misc_ref, &
                          status_ref, message_ref)
            if (status /= ErrID_None .or. status_ref /= status .or. message_ref /= message) &
               error stop 'Repeated mode-3 step failed'
            if (state%n(i,j) /= 7_IntKi) error stop 'Repeated step changed history index'
            call compare(x%element(i,j), x_ref%element(i,j), 'repeated step state')
            call compare(state%xdot(1)%element(i,j), state_ref%xdot(1)%element(i,j), 'repeated step derivative')
            do history = 2, size(previous_history)
               call compare(state%xdot(history)%element(i,j), previous_history(history), 'unshifted history')
            end do

            previous_state = x%element(i,j)
            call step(i, j, times(1), 7_IntKi, u, [times(1),times(1)], p, x, state, misc, status, message)
            call step_ref(i, j, times(1), 7_IntKi, u_ref, [times(1),times(1)], p_ref, x_ref, state_ref, misc_ref, &
                          status_ref, message_ref)
            if (status /= ErrID_Fatal .or. status_ref /= status .or. message_ref /= message) &
               error stop 'Duplicate interpolation times did not return the reference fatal error'
            call compare(x%element(i,j), previous_state, 'duplicate times preserved state')

            previous_state = x%element(i,j)
            previous_history(1) = state%xdot(1)%element(i,j)
            call step(i, j, times(1)-dt, 6_IntKi, u, times, p, x, state, misc, status, message)
            call step_ref(i, j, times(1)-dt, 6_IntKi, u_ref, times, p_ref, x_ref, state_ref, misc_ref, &
                          status_ref, message_ref)
            if (status /= ErrID_Fatal .or. status_ref /= status .or. message_ref /= message) &
               error stop 'Backward step did not return the reference fatal error'
            if (state%n(i,j) /= 7_IntKi) error stop 'Backward step changed history index'
            call compare(x%element(i,j), previous_state, 'backward step preserved state')
            do history = 1, size(previous_history)
               call compare(state%xdot(history)%element(i,j), previous_history(history), 'backward step preserved history')
            end do
         end if
      end do

      if (mode == 2) then
         do limit_case = 1, 2
            call reset(p, x, state, misc)
            call reset_ref(p_ref, x_ref, state_ref, misc_ref)
            u(1)%AxInd_disk = 0.2_ReKi
            u(1)%Un_disk = 8.0_ReKi
            if (limit_case == 1) then
               u(1)%AxInd_disk = 0.75_ReKi
            else
               u(1)%Un_disk = 0.05_ReKi
            end if
            u_ref = u
            do attempt = 1, 2
               call step(1, 1, times(1), 7_IntKi, u, times, p, x, state, misc, status, message)
               call step_ref(1, 1, times(1), 7_IntKi, u_ref, times, p_ref, x_ref, state_ref, misc_ref, &
                             status_ref, message_ref)
               if (status /= status_ref .or. message /= message_ref) error stop 'Mode-2 limit diagnostic differs'
               if (attempt == 1) then
                  if (status /= ErrID_Severe .or. len_trim(message) == 0) error stop 'Expected first clamp warning'
               else
                  if (status /= ErrID_None) error stop 'Mode-2 clamp warning repeated'
               end if
               if (misc%FirstWarn_tau1 .or. misc_ref%FirstWarn_tau1) error stop 'Mode-2 warning flag was not cleared'
               call compare(x%element(1,1), x_ref%element(1,1), 'mode-2 clamped state')
               call compare_bits([state%tau1, state%tau2], [state_ref%tau1, state_ref%tau2], 'mode-2 clamped constants')
               if (limit_case == 2 .and. state%tau1 /= 100.0_ReKi) error stop 'Expected 100-second tau1 cap'
            end do
         end do
      end if
   end subroutine run_case

   subroutine compare_output(actual, reference, status, status_ref, message, message_ref)
      real(ReKi), intent(in) :: actual(2), reference(2)
      integer(IntKi), intent(in) :: status, status_ref
      character(*), intent(in) :: message, message_ref

      if (status /= ErrID_None .or. status /= status_ref .or. message /= message_ref) error stop 'Output status mismatch'
      call compare_bits(actual, reference, 'output')
   end subroutine compare_output

   subroutine compare(actual, reference, label)
      type(DBEMT_ElementContinuousStateType), intent(in) :: actual, reference
      character(*), intent(in) :: label

      if (any(transfer(actual%vind, [0_int8]) /= transfer(reference%vind, [0_int8]))) error stop label // ' vind'
      if (any(transfer(actual%vind_1, [0_int8]) /= transfer(reference%vind_1, [0_int8]))) error stop label // ' vind_1'
   end subroutine compare

   subroutine compare_bits(actual, reference, label)
      real(ReKi), intent(in) :: actual(2), reference(2)
      character(*), intent(in) :: label

      if (any(transfer(actual, [0_int8]) /= transfer(reference, [0_int8]))) error stop 'DBEMT bit mismatch in ' // label
   end subroutine compare_bits
end program l0_dbemt

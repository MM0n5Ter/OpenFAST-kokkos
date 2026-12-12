program l0_bemt
   use NWTC_Library, only: ReKi, R8Ki, IntKi, NWTC_Init, TwoPi
   use, intrinsic :: iso_fortran_env, only: int8
   use BEMTUnCoupled, only: transform => Transform_ClCd_to_CxCy, relative => GetRelativeVelocity
   use BEMTUnCoupled_ref, only: transform_ref => Transform_ClCd_to_CxCy, relative_ref => GetRelativeVelocity
   use BEMT_Types, only: BEMMod_2D, BEMMod_3D
   use BEMTUnCoupled, only: loss => getHubTipLossCorrection
   use BEMTUnCoupled_ref, only: loss_ref => getHubTipLossCorrection
   use BEMTUnCoupled, only: tangential_ratio => getTangentialInduction
   use BEMTUnCoupled_ref, only: tangential_ratio_ref => getTangentialInduction
   use BEMTUnCoupled, only: induction_2d => inductionFactors0, induction_3d => inductionFactors2
   use BEMTUnCoupled_ref, only: induction_2d_ref => inductionFactors0, induction_3d_ref => inductionFactors2
   use BEMTUnCoupled, only: empirical => getEmpiricalCoefficients
   use BEMTUnCoupled_ref, only: empirical_ref => getEmpiricalCoefficients
   use BEMTUnCoupled, only: thrust => axialInductionFromEmpiricalThrust
   use BEMTUnCoupled_ref, only: thrust_ref => axialInductionFromEmpiricalThrust
   implicit none

   real(ReKi), parameter :: angles(*) = [0.0_ReKi, -0.0_ReKi, 0.31_ReKi, -0.73_ReKi, 1.5707963267948966_ReKi, -1.5707963267948966_ReKi]
   real(ReKi), parameter :: lift(*) = [-1.4_ReKi, 0.0_ReKi, 1.4_ReKi]
   real(ReKi), parameter :: drag(*) = [0.0_ReKi, 0.023_ReKi]
   real(ReKi), parameter :: induction(*) = [-1.0_ReKi, -0.2_ReKi, 0.0_ReKi, 1.0_ReKi, 1.5_ReKi]
   real(ReKi), parameter :: speed(*) = [-8.0_ReKi, 0.0_ReKi, 12.0_ReKi]
   real(ReKi), parameter :: correction(*) = [0.0_ReKi, -1.7_ReKi]
   real(ReKi) :: actual(2), reference(2), norm, norm_ref
   integer :: axial, tangential, vx, vy, offset
   integer :: angle, cl, cd, flags
   logical :: axial_drag, tangential_drag

   real(ReKi), parameter :: constants(*) = [-0.7_ReKi, 0.0_ReKi, 0.02_ReKi, 4.0_ReKi]
   integer(IntKi), parameter :: models(*) = [BEMMod_2D, BEMMod_3D]
   integer :: model, cant, hub, tip

   real(R8Ki), parameter :: axial_range(*) = [0.0_R8Ki, 0.5_R8Ki, 1.0_R8Ki, 1.2_R8Ki]
   real(R8Ki), parameter :: cosine_range(*) = [0.0_R8Ki, 0.5_R8Ki, -0.5_R8Ki, &
      49*epsilon(1.0_R8Ki), 50*epsilon(1.0_R8Ki), 51*epsilon(1.0_R8Ki)]
   real(R8Ki), parameter :: yaw_range(*) = [0.0_R8Ki, -0.31_R8Ki, 0.7_R8Ki]
   real(ReKi), parameter :: load_range(*) = [-0.5_ReKi, 0.0_ReKi, 0.5_ReKi]
   real(R8Ki) :: ap, kp, ap_ref, kp_ref
   integer :: cosine_index, yaw_index, ct_index
   logical :: momentum

   real(ReKi), parameter :: residual_angles(*) = [-0.7_ReKi, -0.1_ReKi, 0.1_ReKi, 0.7_ReKi, 2.2_ReKi]
   real(ReKi), parameter :: induction_load(*) = [-4.0_ReKi, -1.4_ReKi, 0.0_ReKi, 1.4_ReKi, 4.0_ReKi]
   real(ReKi) :: result(5), result_ref(5)
   logical :: valid, valid_ref, rotation

   real(R8Ki), parameter :: empirical_yaw(*) = [0.0_R8Ki, -0.2_R8Ki, 0.7_R8Ki, 1.56_R8Ki, 1.59_R8Ki]
   real(ReKi), parameter :: loss_range(*) = [0.0001_ReKi, 0.3_ReKi, 0.8_ReKi, 1.0_ReKi]
   real(R8Ki) :: coefficients(3), coefficients_ref(3)
   integer :: loss_index
   real(R8Ki), parameter :: high_load(*) = [0.05_R8Ki, 0.25_R8Ki, 0.5_R8Ki, 1.5_R8Ki, 3.0_R8Ki, 8.0_R8Ki, &
                                           1.e2_R8Ki, 1.e4_R8Ki, 1.e20_R8Ki]
   real(R8Ki) :: high_induction(2), high_induction_ref(2)
   integer :: load_index
   integer, parameter :: samples = 200
   integer :: dump, trial
   real(ReKi) :: draws(3)
   character(32) :: option
   real(ReKi) :: guarded(4)

   call get_command_argument(1,option)
   if (option == '--guards') then
      call NWTC_Init()
      do angle = 1, size(angles)
         guarded = [-127.5_ReKi, 31.0_ReKi, 47.0_ReKi, 251.5_ReKi]
         call relative(0.2_ReKi, -0.1_ReKi, 12.0_ReKi, 20.0_ReKi, angles(angle), &
                       -0.3_ReKi, norm, guarded(2:3))
         call relative_ref(0.2_ReKi, -0.1_ReKi, 12.0_ReKi, 20.0_ReKi, angles(angle), &
                           -0.3_ReKi, norm_ref, reference)
         if (any(transfer([guarded,norm],[0_int8]) /= &
                 transfer([-127.5_ReKi,reference,251.5_ReKi,norm_ref],[0_int8]))) &
            error stop 'Relative velocity guard or value changed'
      end do
      stop
   end if
   call start_sampling(dump)
   call NWTC_Init()
   do angle = 1, size(angles)
      do cl = 1, size(lift)
         do cd = 1, size(drag)
            do flags = 0, 3
               axial_drag = btest(flags, 0)
               tangential_drag = btest(flags, 1)
               call transform(angles(angle), axial_drag, tangential_drag, lift(cl), drag(cd), &
                              actual(1), actual(2))
               call transform_ref(angles(angle), axial_drag, tangential_drag, lift(cl), drag(cd), &
                                  reference(1), reference(2))
               if (any(transfer(actual, [0_int8]) /= transfer(reference, [0_int8]))) then
                  print *, 'BEMT projection mismatch at angle, lift, drag, flags:', angle, cl, cd, flags
                  error stop 1
               end if
            end do
         end do
      end do
   end do

   do axial = 1, size(induction)
      do tangential = 1, size(induction)
         do vx = 1, size(speed)
            do vy = 1, size(speed)
               do angle = 1, size(angles)
                  do offset = 1, size(correction)
                     call relative(induction(axial), induction(tangential), speed(vx), speed(vy), &
                                   angles(angle), correction(offset), norm, actual)
                     call relative_ref(induction(axial), induction(tangential), speed(vx), speed(vy), &
                                       angles(angle), correction(offset), norm_ref, reference)
                     if (any(transfer([actual, norm], [0_int8]) /= transfer([reference, norm_ref], [0_int8]))) then
                        print *, 'BEMT relative velocity mismatch:', axial, tangential, vx, vy, angle, offset
                        error stop 1
                     end if
                  end do
               end do
            end do
         end do
      end do
   end do

   do model = 1, size(models)
      do angle = 1, size(angles)
         do cant = 1, size(angles)
            do hub = 1, size(constants)
               do tip = 1, size(constants)
                  do flags = 0, 3
                     norm = loss(models(model), btest(flags, 0), btest(flags, 1), constants(hub), constants(tip), &
                                 angles(angle), angles(cant))
                     norm_ref = loss_ref(models(model), btest(flags, 0), btest(flags, 1), constants(hub), constants(tip), &
                                         angles(angle), angles(cant))
                     if (any(transfer(norm, [0_int8]) /= transfer(norm_ref, [0_int8]))) then
                        print *, 'BEMT hub/tip loss mismatch:', model, angle, cant, hub, tip, flags
                        error stop 1
                     end if
                  end do
               end do
            end do
         end do
      end do
   end do

   do axial = 1, size(axial_range)
      do cosine_index = 1, size(cosine_range)
         do yaw_index = 1, size(yaw_range)
            do vx = 1, size(speed)
               do ct_index = 1, size(load_range)
                  do flags = 0, 1
                     momentum = btest(flags, 0)
                     call tangential_ratio(axial_range(axial), cosine_range(cosine_index), 0.5_R8Ki, speed(vx), &
                          0.5_ReKi, 1.0_R8Ki, 1.0_R8Ki, load_range(ct_index), real(speed(vx),R8Ki), &
                          yaw_range(yaw_index), 1.0_R8Ki, momentum, ap, kp)
                     call tangential_ratio_ref(axial_range(axial), cosine_range(cosine_index), 0.5_R8Ki, speed(vx), &
                          0.5_ReKi, 1.0_R8Ki, 1.0_R8Ki, load_range(ct_index), real(speed(vx),R8Ki), &
                          yaw_range(yaw_index), 1.0_R8Ki, momentum, ap_ref, kp_ref)
                     if (any(transfer([ap, kp], [0_int8]) /= transfer([ap_ref, kp_ref], [0_int8]))) then
                        print *, 'BEMT tangential mismatch:', axial, cosine_index, yaw_index, vx, ct_index, flags
                        error stop 1
                     end if
                  end do
               end do
            end do
         end do
      end do
   end do

   do angle = 1, size(residual_angles)
      do vx = 1, size(speed), 2
         do cl = 1, size(induction_load)
            do flags = 0, 3
               rotation = btest(flags, 0)
               momentum = btest(flags, 1)
               call test_induction(residual_angles(angle), induction_load(cl), speed(vx))
            end do
         end do
      end do
   end do

   ! Invert the pin's k formula around the Buhl abs(g3) < 1e-6 guard.
   rotation = .true.
   momentum = .true.
   do trial = -2, 2
      call test_induction(0.1_ReKi, real((25.0_ReKi/9-1.6_ReKi+trial*0.75e-6_ReKi) * &
                          2*sin(0.1_ReKi)**2*(TwoPi*30)/9, ReKi), 12.0_ReKi)
   end do
   ! Target k=-1 in the momentum region and k=1 in reverse flow.
   do trial = -1, 1, 2
      call test_induction(0.1_ReKi, real(trial*3.2_ReKi*sin(0.1_ReKi)**2*(TwoPi*30)/9, ReKi), &
                          -trial*12.0_ReKi)
   end do
   ! Stress guards reached when the rounded induction is exactly one.
   momentum = .false.
   rotation = .false.
   call test_induction(0.1_ReKi, 1.e35_ReKi, 12.0_ReKi)
   call test_induction(0.1_ReKi, -1.e20_ReKi, 12.0_ReKi)
   rotation = .true.
   call test_induction(angles(5), 0.1_ReKi, 12.0_ReKi)
   call test_induction(0.1_ReKi, 0.1_ReKi, 12.0_ReKi, angles(5))
   do trial = 1, samples
      call random_number(draws)
      flags = mod(trial,4)
      rotation = btest(flags,0)
      momentum = btest(flags,1)
      angle = trial
      cl = trial
      vx = trial
      call test_induction(merge(1,-1,btest(trial,2))*(0.05_ReKi+1.35_ReKi*draws(1)), &
                          8*draws(2)-4, merge(1,-1,btest(trial,3))*(1+20*draws(3)))
   end do
   if (dump /= 0) close(dump)

   do yaw_index = 1, size(empirical_yaw)
      do loss_index = 1, size(loss_range)
         do flags = 0, 1
            momentum = btest(flags, 0)
            coefficients = 0.0_R8Ki
            coefficients_ref = 0.0_R8Ki
            call empirical(empirical_yaw(yaw_index), loss_range(loss_index), &
                           coefficients(1), coefficients(2), coefficients(3), momentum)
            call empirical_ref(empirical_yaw(yaw_index), loss_range(loss_index), &
                               coefficients_ref(1), coefficients_ref(2), coefficients_ref(3), momentum)
            if (any(transfer(coefficients, [0_int8]) /= transfer(coefficients_ref, [0_int8]))) then
               print *, 'BEMT empirical coefficient mismatch:', yaw_index, loss_index, flags
               error stop 1
            end if
         end do
      end do
   end do

   ! At F=1 and k=c2/4 the quadratic denominator vanishes exactly.
   call empirical_ref(0.0_R8Ki, 1.0_ReKi, coefficients_ref(1), coefficients_ref(2), coefficients_ref(3), .false.)
   call thrust(0.0_R8Ki, 0.2_ReKi, coefficients_ref(3)/4, 1.0_ReKi, &
               high_induction(1), high_induction(2), .false., .false.)
   call thrust_ref(0.0_R8Ki, 0.2_ReKi, coefficients_ref(3)/4, 1.0_ReKi, &
                   high_induction_ref(1), high_induction_ref(2), .false., .false.)
   if (any(transfer(high_induction,[0_int8]) /= transfer(high_induction_ref,[0_int8]))) &
      error stop 'Singular thrust mismatch'

   do yaw_index = 1, size(empirical_yaw)
      do load_index = 1, size(high_load)
         do angle = 1, size(residual_angles)
            do flags = 0, 1
               momentum = btest(flags, 0)
               if (.not. momentum .and. (yaw_index > 3 .or. high_load(load_index) > 8)) cycle
               call thrust(empirical_yaw(yaw_index), residual_angles(angle), high_load(load_index), 0.8_ReKi, &
                           high_induction(1), high_induction(2), momentum, momentum)
               call thrust_ref(empirical_yaw(yaw_index), residual_angles(angle), high_load(load_index), 0.8_ReKi, &
                               high_induction_ref(1), high_induction_ref(2), momentum, momentum)
               if (any(transfer(high_induction, [0_int8]) /= transfer(high_induction_ref, [0_int8]))) then
                  print *, 'BEMT high-thrust induction mismatch:', yaw_index, load_index, angle, flags
                  error stop 1
               end if
            end do
         end do
      end do
   end do

contains
   include 'sampling.inc'

   subroutine test_induction(phi, load, velocity, yaw)
      real(ReKi), intent(in) :: phi, load, velocity
      real(ReKi), optional, intent(in) :: yaw
      real(ReKi) :: chi
      chi = 0.25_ReKi
      if (present(yaw)) chi = yaw
      call induction_2d(3, 30.0_ReKi, 3.0_ReKi, phi, load, &
           0.2_ReKi, velocity, 20.0_ReKi, 0.8_ReKi, rotation, &
           result(1), result(2), result(3), valid, result(4), result(5))
      call induction_2d_ref(3, 30.0_ReKi, 3.0_ReKi, phi, load, &
           0.2_ReKi, velocity, 20.0_ReKi, 0.8_ReKi, rotation, &
           result_ref(1), result_ref(2), result_ref(3), valid_ref, result_ref(4), result_ref(5))
      call check_induction('2D', result, result_ref, valid, valid_ref)
      if (dump /= 0) write(dump) result, valid
      call induction_3d(BEMMod_3D, 3, 30.0_ReKi, 3.0_ReKi, phi, load, &
           0.2_ReKi, velocity, 20.0_ReKi, 1.0_ReKi, 0.18_ReKi, 0.8_ReKi, chi, rotation, &
           result(1), result(2), result(3), momentum, 0.2_ReKi, valid, result(4), result(5))
      call induction_3d_ref(BEMMod_3D, 3, 30.0_ReKi, 3.0_ReKi, phi, load, &
           0.2_ReKi, velocity, 20.0_ReKi, 1.0_ReKi, 0.18_ReKi, 0.8_ReKi, chi, rotation, &
           result_ref(1), result_ref(2), result_ref(3), momentum, 0.2_ReKi, valid_ref, result_ref(4), result_ref(5))
      call check_induction('3D', result, result_ref, valid, valid_ref)
      if (dump /= 0) write(dump) result, valid
   end subroutine

   subroutine check_induction(model_name, values, expected, valid, expected_valid)
      character(*), intent(in) :: model_name
      real(ReKi), intent(in) :: values(5), expected(5)
      logical, intent(in) :: valid, expected_valid

      if ((valid .neqv. expected_valid) .or. any(transfer(values, [0_int8]) /= transfer(expected, [0_int8]))) then
         print *, 'BEMT induction mismatch:', model_name, angle, vx, cl, flags
         error stop 1
      end if
   end subroutine check_induction
end program l0_bemt

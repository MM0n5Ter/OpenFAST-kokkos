! SPDX-License-Identifier: Apache-2.0
module TipNoise_C_Binding
   use, intrinsic :: iso_c_binding
   implicit none
   private
   public :: AA_TipNoiseInputF64, aa_tipnois_evaluate_f64, aa_tipnois_input_size_f64
   public :: aa_tipnois_runtime_initialize, aa_tipnois_runtime_finalize

   type, bind(C) :: AA_TipNoiseInputF64
      real(c_double) :: alpha_deg, alpha_ratio, chord, velocity
      real(c_double) :: theta_deg, phi_deg, distance, sound_speed
      integer(c_int32_t) :: round_tip
   end type

   interface
      function aa_tipnois_input_size_f64() bind(C) result(bytes)
         import :: c_size_t
         integer(c_size_t) :: bytes
      end function
      function aa_tipnois_runtime_initialize(message, capacity) bind(C) result(status)
         import :: c_char, c_size_t, c_int
         character(c_char), intent(out) :: message(*)
         integer(c_size_t), value :: capacity
         integer(c_int) :: status
      end function
      function aa_tipnois_runtime_finalize(message, capacity) bind(C) result(status)
         import :: c_char, c_size_t, c_int
         character(c_char), intent(out) :: message(*)
         integer(c_size_t), value :: capacity
         integer(c_int) :: status
      end function
      function aa_tipnois_evaluate_f64(case_count, inputs, frequency_count, frequencies, &
                                      output, message, capacity) bind(C) result(status)
         import :: c_int32_t, c_double, c_char, c_size_t, c_int, AA_TipNoiseInputF64
         integer(c_int32_t), value :: case_count, frequency_count
         type(AA_TipNoiseInputF64), intent(in) :: inputs(*)
         real(c_double), intent(in) :: frequencies(*)
         real(c_double), intent(inout) :: output(*)
         character(c_char), intent(out) :: message(*)
         integer(c_size_t), value :: capacity
         integer(c_int) :: status
      end function
   end interface
end module TipNoise_C_Binding

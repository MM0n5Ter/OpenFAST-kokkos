! SPDX-License-Identifier: Apache-2.0
module SmallKernels_C_Binding
 use, intrinsic :: iso_c_binding
 implicit none
 private
 public :: aa_small_evaluate_f64, aa_small_output_width
 interface
  function aa_small_output_width(operation,bands) bind(C) result(width)
   import :: c_int32_t
   integer(c_int32_t),value :: operation,bands
   integer(c_int32_t) :: width
  end function
  function aa_small_evaluate_f64(operation,cases,input_width,inputs,bands,frequencies, &
                                output_width,outputs,message,capacity) bind(C) result(status)
   import :: c_int32_t,c_double,c_char,c_size_t,c_int
   integer(c_int32_t),value :: operation,cases,input_width,bands,output_width
   real(c_double),intent(in) :: inputs(*),frequencies(*)
   real(c_double),intent(inout) :: outputs(*)
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
 end interface
end module

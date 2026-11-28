! One input from seed 1, station 920 that distinguishes separate GNU Fortran
! sin/cos from the paired Darwin C++ sincos implementation. Match the frozen
! formula in ComputeKelvinChain, which computes Cn before dividing the moment.
subroutine separation_witness(alpha, cl, cd, cd0, cm, cm0, sin_alpha, cos_alpha, fprime_m) bind(C)
  use iso_c_binding, only: c_double
  implicit none
  real(c_double), value :: alpha, cl, cd, cd0, cm, cm0
  real(c_double), intent(out) :: sin_alpha, cos_alpha, fprime_m
  real(c_double) :: cn
  sin_alpha = sin(alpha)
  cos_alpha = cos(alpha)
  cn = cl*cos_alpha + (cd-cd0)*sin_alpha
  if (abs(cn) < 0.01_c_double) then
    fprime_m = 0.0_c_double
  else
    fprime_m = (cm-cm0)/cn
  endif
end subroutine

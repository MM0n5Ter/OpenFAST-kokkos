!> OpenFAST-kokkos, shared by unit 5 S5 (rotor-outputs) and S6 (mhk-loads): the one libgfortran probe. Fortran text,
!! #included in the CONTAINS part of a module that has c_int (iso_c_binding), ReKi and R8Ki (NWTC_Library): the shims
!! of tests/mhk-loads/mhk_shim_l0.f90, tests/rotor-outputs/ro_shim_l0.f90 and, once, the AeroDyn.f90 overlay.
!!
!! How this process's libgfortran sums MATMUL(TRANSPOSE(A), x) (same form and kinds as the pin's added-mass products,
!! AeroDyn.f90:3138, :3152-3153, :3178, :3188, and RotCalcNacelleDrag :8465-8470: allocatable R8Ki matrix, ReKi vector).
!! gfortran does not inline this form; it calls _gfortran_matmul_r8, built with -ffast-math and dispatched by CPU
!! (tests/rotor-outputs/matmul_diag.f90; audit M1 in tests/mhk-loads/unit.md and tests/rotor-outputs/unit.md):
!!   1 = fused chain from +0, fma(A3,x3, fma(A2,x2, fma(A1,x1, 0)))   (Intel Sapphire Rapids)
!!   2 = fma(A3, x3, A1*x1 + A2*x2)                                    (AMD EPYC 7443)
!!   0 = plain chain from +0
!! Probe 1 puts an inexact product in k = 2: A(1,1) = -1, x(1) = 1, A(2,1) = 1 + 2^-40, x(2) = 1 - 2^-20 (exact in
!! ReKi = 4 bytes too); the exact result -2^-20 + 2^-40 - 2^-60 keeps its last term only when k = 2 is fused (mode 1).
!! Probe 2 puts it in k = 3 (fused in modes 1 and 2). Evaluated per call (two 3x3 products).
integer(c_int) function ofk_matmul_t_fma()
   REAL(R8Ki), ALLOCATABLE :: A(:,:,:)
   REAL(ReKi)              :: x(3)
   REAL(R8Ki)              :: r(3)
   allocate(A(3,3,1))
   A = 0.0_R8Ki
   A(1,1,1) = -1.0_R8Ki
   A(2,1,1) = 1.0_R8Ki + 2.0_R8Ki**(-40)
   x = [1.0_ReKi, 1.0_ReKi - 2.0_ReKi**(-20), 0.0_ReKi]
   r = matmul( transpose(A(:,:,1)), x )
   if (r(1) /= -2.0_R8Ki**(-20) + 2.0_R8Ki**(-40)) then
      ofk_matmul_t_fma = 1_c_int
      return
   end if
   A = 0.0_R8Ki
   A(1,1,1) = -1.0_R8Ki
   A(3,1,1) = 1.0_R8Ki + 2.0_R8Ki**(-40)
   x = [1.0_ReKi, 0.0_ReKi, 1.0_ReKi - 2.0_ReKi**(-20)]
   r = matmul( transpose(A(:,:,1)), x )
   ofk_matmul_t_fma = merge(2_c_int, 0_c_int, r(1) /= -2.0_R8Ki**(-20) + 2.0_R8Ki**(-40))
end function ofk_matmul_t_fma

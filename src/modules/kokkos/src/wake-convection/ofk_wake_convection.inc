! Unit wake-convection: Fortran interfaces of the C API (wake_convection.hpp). An interface block to #include in
! the specification part of a module that uses NWTC_Library (ReKi, IntKi) and has
!    use, intrinsic :: iso_c_binding, only: c_int, c_ptr
! (the FVW_Subs.f90 overlay; FVW.f90 sees them through `use FVW_Subs`). Handles are ofk_handle(<object>) from
! FVW_Views. Every function returns 0, or 1 when the C++ side caught an exception (the shim sets ErrID_Fatal).
   interface
      integer(c_int) function ofk_wc_ccsd_r(p, m, dxdt, bFree) bind(C, name='ofk_wc_ccsd_r')
         import :: c_int, c_ptr
         type(c_ptr),    value :: p, m, dxdt
         integer(c_int), value :: bFree
      end function ofk_wc_ccsd_r
      integer(c_int) function ofk_wc_ccsd_eps(p, x, dxdt, visc_fact) bind(C, name='ofk_wc_ccsd_eps')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, x, dxdt
         real(ReKi),     intent(in) :: visc_fact
      end function ofk_wc_ccsd_eps
      integer(c_int) function ofk_wc_euler(p, x, m, dt) bind(C, name='ofk_wc_euler')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, x, m
         real(ReKi),     intent(in) :: dt
      end function ofk_wc_euler
      integer(c_int) function ofk_wc_rk4_stage(p, m, stage, x, k, x_tmp, dt) bind(C, name='ofk_wc_rk4_stage')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, m, x, k, x_tmp
         integer(c_int), value      :: stage
         real(ReKi),     intent(in) :: dt
      end function ofk_wc_rk4_stage
      integer(c_int) function ofk_wc_rk4_final(p, m, x, k1, k2, k3, k4, dt) bind(C, name='ofk_wc_rk4_final')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, m, x, k1, k2, k3, k4
         real(ReKi),     intent(in) :: dt
      end function ofk_wc_rk4_final
      integer(c_int) function ofk_wc_interp(p, s1, s2, x, fact) bind(C, name='ofk_wc_interp')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, s1, s2, x
         real(ReKi),     intent(in) :: fact
      end function ofk_wc_interp
      integer(c_int) function ofk_wc_propagate(p, m, x, sentinel) bind(C, name='ofk_wc_propagate')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, m, x
         real(ReKi),     intent(in) :: sentinel
      end function ofk_wc_propagate
      integer(c_int) function ofk_wc_ground(p, x, m, ground, above, nBelow, nBelowFW) bind(C, name='ofk_wc_ground')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value         :: p, x, m
         real(ReKi),     intent(in)    :: ground, above
         integer(c_int), intent(  out) :: nBelow, nBelowFW
      end function ofk_wc_ground
      integer(c_int) function ofk_wc_windpack(p, x, r_wind, ld, ncol, iP_end) bind(C, name='ofk_wc_windpack')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value         :: p, x
         real(ReKi),     intent(inout) :: r_wind(*)
         integer(c_int), value         :: ld, ncol
         integer(c_int), intent(inout) :: iP_end
      end function ofk_wc_windpack
      integer(c_int) function ofk_wc_windunpack(p, m, V_wind, ld, ncol, iP_end) bind(C, name='ofk_wc_windunpack')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, m
         real(ReKi),     intent(in) :: V_wind(*)
         integer(c_int), value      :: ld, ncol, iP_end
      end function ofk_wc_windunpack
   end interface

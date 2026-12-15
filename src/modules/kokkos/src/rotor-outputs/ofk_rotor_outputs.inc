! Unit rotor-outputs: Fortran interfaces of the C API (rotor_outputs.hpp). An interface block to #include in the
! specification part of a module that has
!    use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
! (the AeroDyn.f90 overlay in the shim phase, and tests/rotor-outputs/ro_shim_l0.f90). The include directory is
! ofk_kernels' public one: `#include "rotor-outputs/ofk_rotor_outputs.inc"`. Explicit-shape (*) dummies: contiguous
! mesh fields and registry columns are passed without a copy; the compiler packs non-contiguous actuals.
! OFK_RO_ADD / OFK_RO_SET: the op of every entry that writes a y%*Load field (audit #9).
   integer(c_int), parameter :: OFK_RO_ADD = 1_c_int, OFK_RO_SET = 2_c_int
   interface
      integer(c_int) function ofk_ro_enabled() bind(C, name='ofk_ro_enabled')
         import :: c_int
      end function ofk_ro_enabled
      subroutine ofk_ro_set_variant(mode, nMin) bind(C, name='ofk_ro_set_variant')
         import :: c_int, c_long_long
         integer(c_int), value :: mode
         integer(c_long_long), value :: nMin
      end subroutine ofk_ro_set_variant
      integer(c_long_long) function ofk_ro_stats() bind(C, name='ofk_ro_stats')
         import :: c_long_long
      end function ofk_ro_stats
      integer(c_int) function ofk_ro_bemt_r8(op, n, bem2D, rho, aoa, cl, cd, cm, vrel, cx, cy, cz, cmx, cmy, cmz, chord, &
            oA, O, M, X, Y, Z, Mx, My, Mz, yF, yM) bind(C, name='ofk_ro_bemt_r8')
         import :: c_int, c_double
         integer(c_int), value :: op, n, bem2D
         real(c_double), value       :: rho
         real(c_double), intent(in)  :: aoa(*), cl(*), cd(*), cm(*), vrel(*), cx(*), cy(*), cz(*), cmx(*), cmy(*), cmz(*), chord(*)
         real(c_double), intent(in) :: oA(3,3,*), O(3,3,*)
         real(c_double), intent(inout) :: M(*), X(*), Y(*), Z(*), Mx(*), My(*), Mz(*), yF(3,*), yM(3,*)   ! overwritten
      end function ofk_ro_bemt_r8
      integer(c_int) function ofk_ro_fvw_r8(op, n, mhk, rho, cl, cd, cm, phi, vrel, chord, oA, bF, bM, FI, FA, MA, &
            Cx, Cy, X, Y, Z, Mx, My, Mz, M, yF, yM) bind(C, name='ofk_ro_fvw_r8')
         import :: c_int, c_double
         integer(c_int), value :: op, n, mhk
         real(c_double), value       :: rho
         real(c_double), intent(in)  :: cl(*), cd(*), cm(*), phi(*), vrel(*), chord(*), bF(3,*), bM(3,*), FI(3,*), FA(3,*), MA(3,*)
         real(c_double), intent(in) :: oA(3,3,*)
         real(c_double), intent(inout) :: Cx(*), Cy(*), X(*), Y(*), Z(*), Mx(*), My(*), Mz(*), M(*), yF(3,*), yM(3,*)
      end function ofk_ro_fvw_r8
      integer(c_int) function ofk_ro_twr_r8(op, n, rho, inflow, tv, O, twrCd, twrDiam, W, Xt, Yt, yF, yM) &
            bind(C, name='ofk_ro_twr_r8')
         import :: c_int, c_double
         integer(c_int), value :: op, n
         real(c_double), value       :: rho
         real(c_double), intent(in)  :: inflow(3,*), tv(3,*), twrCd(*), twrDiam(*)
         real(c_double), intent(in) :: O(3,3,*)
         real(c_double), intent(inout) :: W(*), Xt(*), Yt(*), yF(3,*), yM(3,*)
      end function ofk_ro_twr_r8
      integer(c_int) function ofk_ro_nacdrag_r8(op, libFma, inflow, tv, O, c, area, cd, ac, yF, yM, dragF, dragM, Fi, Mi) &
            bind(C, name='ofk_ro_nacdrag_r8')
         import :: c_int, c_double
         integer(c_int), value :: op, libFma
         real(c_double), intent(in)  :: inflow(3), tv(3), c(3), area(3), cd(3), ac(3)
         real(c_double), intent(in) :: O(3,3)
         real(c_double), intent(inout) :: yF(3), yM(3), dragF(3), dragM(3), Fi(3), Mi(3)   ! y: accumulated; m: overwritten
      end function ofk_ro_nacdrag_r8
      integer(c_int) function ofk_ro_cavit_r8(n, vrel, cpmin, pos, disp, c, warn, sig, sigCrit) bind(C, name='ofk_ro_cavit_r8')
         import :: c_int, c_double
         integer(c_int), value :: n
         real(c_double), intent(in)  :: vrel(*), cpmin(*), pos(3,*), c(5)
         real(c_double), intent(in) :: disp(3,*)
         integer(c_int), intent(inout) :: warn(*)
         real(c_double), intent(inout) :: sig(*), sigCrit(*)
      end function ofk_ro_cavit_r8
      integer(c_int) function ofk_ro_bemt_r4(op, n, bem2D, rho, aoa, cl, cd, cm, vrel, cx, cy, cz, cmx, cmy, cmz, chord, &
            oA, O, M, X, Y, Z, Mx, My, Mz, yF, yM) bind(C, name='ofk_ro_bemt_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value :: op, n, bem2D
         real(c_float), value       :: rho
         real(c_float), intent(in)  :: aoa(*), cl(*), cd(*), cm(*), vrel(*), cx(*), cy(*), cz(*), cmx(*), cmy(*), cmz(*), chord(*)
         real(c_double), intent(in) :: oA(3,3,*), O(3,3,*)
         real(c_float), intent(inout) :: M(*), X(*), Y(*), Z(*), Mx(*), My(*), Mz(*), yF(3,*), yM(3,*)   ! overwritten
      end function ofk_ro_bemt_r4
      integer(c_int) function ofk_ro_fvw_r4(op, n, mhk, rho, cl, cd, cm, phi, vrel, chord, oA, bF, bM, FI, FA, MA, &
            Cx, Cy, X, Y, Z, Mx, My, Mz, M, yF, yM) bind(C, name='ofk_ro_fvw_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value :: op, n, mhk
         real(c_float), value       :: rho
         real(c_float), intent(in)  :: cl(*), cd(*), cm(*), phi(*), vrel(*), chord(*), bF(3,*), bM(3,*), FI(3,*), FA(3,*), MA(3,*)
         real(c_double), intent(in) :: oA(3,3,*)
         real(c_float), intent(inout) :: Cx(*), Cy(*), X(*), Y(*), Z(*), Mx(*), My(*), Mz(*), M(*), yF(3,*), yM(3,*)
      end function ofk_ro_fvw_r4
      integer(c_int) function ofk_ro_twr_r4(op, n, rho, inflow, tv, O, twrCd, twrDiam, W, Xt, Yt, yF, yM) &
            bind(C, name='ofk_ro_twr_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value :: op, n
         real(c_float), value       :: rho
         real(c_float), intent(in)  :: inflow(3,*), tv(3,*), twrCd(*), twrDiam(*)
         real(c_double), intent(in) :: O(3,3,*)
         real(c_float), intent(inout) :: W(*), Xt(*), Yt(*), yF(3,*), yM(3,*)
      end function ofk_ro_twr_r4
      integer(c_int) function ofk_ro_nacdrag_r4(op, libFma, inflow, tv, O, c, area, cd, ac, yF, yM, dragF, dragM, Fi, Mi) &
            bind(C, name='ofk_ro_nacdrag_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value :: op, libFma
         real(c_float), intent(in)  :: inflow(3), tv(3), c(3), area(3), cd(3), ac(3)
         real(c_double), intent(in) :: O(3,3)
         real(c_float), intent(inout) :: yF(3), yM(3), dragF(3), dragM(3), Fi(3), Mi(3)   ! y: accumulated; m: overwritten
      end function ofk_ro_nacdrag_r4
      integer(c_int) function ofk_ro_cavit_r4(n, vrel, cpmin, pos, disp, c, warn, sig, sigCrit) bind(C, name='ofk_ro_cavit_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value :: n
         real(c_float), intent(in)  :: vrel(*), cpmin(*), pos(3,*), c(5)
         real(c_double), intent(in) :: disp(3,*)
         integer(c_int), intent(inout) :: warn(*)
         real(c_float), intent(inout) :: sig(*), sigCrit(*)
      end function ofk_ro_cavit_r4
   end interface

! Unit mhk-loads: Fortran interfaces of the C API (mhk_loads.hpp). An interface block to #include in the
! specification part of a module that has
!    use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long
! (the AeroDyn.f90 overlay in the shim phase, and tests/mhk-loads/mhk_shim_l0.f90). The include directory is
! ofk_kernels' public one: `#include "mhk-loads/ofk_mhk_loads.inc"`. Explicit-shape (*) dummies: contiguous mesh
! fields and registry arrays are passed without a copy; the compiler packs non-contiguous actuals.
! OFK_MHK_ADD / OFK_MHK_SET: the op of every entry that writes a y%*Load field (audit #9).
   integer(c_int), parameter :: OFK_MHK_ADD = 1_c_int, OFK_MHK_SET = 2_c_int
   interface
      integer(c_int) function ofk_mhk_enabled() bind(C, name='ofk_mhk_enabled')
         import :: c_int
      end function ofk_mhk_enabled
      subroutine ofk_mhk_set_variant(mode, nMin) bind(C, name='ofk_mhk_set_variant')
         import :: c_int, c_long_long
         integer(c_int), value :: mode
         integer(c_long_long), value :: nMin
      end subroutine ofk_mhk_set_variant
      integer(c_long_long) function ofk_mhk_stats() bind(C, name='ofk_mhk_stats')
         import :: c_long_long
      end function ofk_mhk_stats
      integer(c_int) function ofk_mhk_check_r8(rule, n, mhk, pos, disp, c) bind(C, name='ofk_mhk_check_r8')
         import :: c_int, c_double
         integer(c_int), value         :: rule, n, mhk
         real(c_double), intent(in) :: pos(3,*), c(5)
         real(c_double), intent(in)    :: disp(3,*)
      end function ofk_mhk_check_r8
      integer(c_int) function ofk_mhk_buoy_blade_r8(n, pos, disp, orient, cenBn, cenBt, taper, rad, dl, axCent, c, &
            ptF, ptM, root) bind(C, name='ofk_mhk_buoy_blade_r8')
         import :: c_int, c_double
         integer(c_int), value         :: n
         real(c_double), intent(in) :: pos(3,*), cenBn(*), cenBt(*), taper(*), rad(*), dl(*), axCent(*), c(5)
         real(c_double), intent(in)    :: disp(3,*), orient(3,3,*)
         real(c_double), intent(inout) :: ptF(3,*), ptM(3,*), root(9)   ! overwritten (inout: untouched on a check failure)
      end function ofk_mhk_buoy_blade_r8
      integer(c_int) function ofk_mhk_buoy_tower_r8(n, mhk, pos, disp, taper, rad, dl, axCent, c, ptF, ptM, top) &
            bind(C, name='ofk_mhk_buoy_tower_r8')
         import :: c_int, c_double
         integer(c_int), value         :: n, mhk
         real(c_double), intent(in) :: pos(3,*), taper(*), rad(*), dl(*), axCent(*), c(5)
         real(c_double), intent(in)    :: disp(3,*)
         real(c_double), intent(inout) :: ptF(3,*), ptM(3,*), top(9)
      end function ofk_mhk_buoy_tower_r8
      integer(c_int) function ofk_mhk_buoy_hub_r8(nBl, vol, cenBx, pos, disp, orient, root, c, fm) &
            bind(C, name='ofk_mhk_buoy_hub_r8')
         import :: c_int, c_double
         integer(c_int), value         :: nBl
         real(c_double), value :: vol, cenBx
         real(c_double), intent(in) :: pos(3,*), root(9,*), c(5)
         real(c_double), intent(in)    :: disp(3,*), orient(3,3,*)
         real(c_double), intent(inout) :: fm(6)
      end function ofk_mhk_buoy_hub_r8
      integer(c_int) function ofk_mhk_buoy_nacelle_r8(vol, cenB, pos, disp, orient, top, c, fm) &
            bind(C, name='ofk_mhk_buoy_nacelle_r8')
         import :: c_int, c_double
         real(c_double), value :: vol
         real(c_double), intent(in) :: cenB(3), pos(3,*), top(9), c(5)
         real(c_double), intent(in)    :: disp(3,*), orient(3,3,*)
         real(c_double), intent(inout) :: fm(6)
      end function ofk_mhk_buoy_nacelle_r8
      integer(c_int) function ofk_mhk_store_r8(op, n, srcF, srcM, dstF, dstM) bind(C, name='ofk_mhk_store_r8')
         import :: c_int, c_double
         integer(c_int), value         :: op, n
         real(c_double), intent(in) :: srcF(3,*), srcM(3,*)
         real(c_double), intent(inout) :: dstF(3,*), dstM(3,*)
      end function ofk_mhk_store_r8
      integer(c_int) function ofk_mhk_am_blade_r8(op, libFma, n, orient, inflowAcc, transAcc, rotAcc, cIN, cIT, cAN, cAT, cAM, &
            FI, FA, MA, yF, yM) bind(C, name='ofk_mhk_am_blade_r8')
         import :: c_int, c_double
         integer(c_int), value         :: op, libFma, n
         real(c_double), intent(in)    :: orient(3,3,*)
         real(c_double), intent(in) :: inflowAcc(3,*), transAcc(3,*), rotAcc(3,*), cIN(*), cIT(*), cAN(*), cAT(*), cAM(*)
         real(c_double), intent(inout) :: FI(3,*), FA(3,*), MA(3,*), yF(3,*), yM(3,*)
      end function ofk_mhk_am_blade_r8
      integer(c_int) function ofk_mhk_am_tower_r8(op, libFma, n, orient, inflowAcc, transAcc, cIT, cAT, FI, FA, yF) &
            bind(C, name='ofk_mhk_am_tower_r8')
         import :: c_int, c_double
         integer(c_int), value         :: op, libFma, n
         real(c_double), intent(in)    :: orient(3,3,*)
         real(c_double), intent(in) :: inflowAcc(3,*), transAcc(3,*), cIT(*), cAT(*)
         real(c_double), intent(inout) :: FI(3,*), FA(3,*), yF(3,*)
      end function ofk_mhk_am_tower_r8
      integer(c_int) function ofk_mhk_check_r4(rule, n, mhk, pos, disp, c) bind(C, name='ofk_mhk_check_r4')
         import :: c_int, c_float, c_double
         integer(c_int), value         :: rule, n, mhk
         real(c_float), intent(in) :: pos(3,*), c(5)
         real(c_double), intent(in)    :: disp(3,*)
      end function ofk_mhk_check_r4
      integer(c_int) function ofk_mhk_buoy_blade_r4(n, pos, disp, orient, cenBn, cenBt, taper, rad, dl, axCent, c, &
            ptF, ptM, root) bind(C, name='ofk_mhk_buoy_blade_r4')
         import :: c_int, c_float, c_double
         integer(c_int), value         :: n
         real(c_float), intent(in) :: pos(3,*), cenBn(*), cenBt(*), taper(*), rad(*), dl(*), axCent(*), c(5)
         real(c_double), intent(in)    :: disp(3,*), orient(3,3,*)
         real(c_float), intent(inout) :: ptF(3,*), ptM(3,*), root(9)   ! overwritten (inout: untouched on a check failure)
      end function ofk_mhk_buoy_blade_r4
      integer(c_int) function ofk_mhk_buoy_tower_r4(n, mhk, pos, disp, taper, rad, dl, axCent, c, ptF, ptM, top) &
            bind(C, name='ofk_mhk_buoy_tower_r4')
         import :: c_int, c_float, c_double
         integer(c_int), value         :: n, mhk
         real(c_float), intent(in) :: pos(3,*), taper(*), rad(*), dl(*), axCent(*), c(5)
         real(c_double), intent(in)    :: disp(3,*)
         real(c_float), intent(inout) :: ptF(3,*), ptM(3,*), top(9)
      end function ofk_mhk_buoy_tower_r4
      integer(c_int) function ofk_mhk_buoy_hub_r4(nBl, vol, cenBx, pos, disp, orient, root, c, fm) &
            bind(C, name='ofk_mhk_buoy_hub_r4')
         import :: c_int, c_float, c_double
         integer(c_int), value         :: nBl
         real(c_float), value :: vol, cenBx
         real(c_float), intent(in) :: pos(3,*), root(9,*), c(5)
         real(c_double), intent(in)    :: disp(3,*), orient(3,3,*)
         real(c_float), intent(inout) :: fm(6)
      end function ofk_mhk_buoy_hub_r4
      integer(c_int) function ofk_mhk_buoy_nacelle_r4(vol, cenB, pos, disp, orient, top, c, fm) &
            bind(C, name='ofk_mhk_buoy_nacelle_r4')
         import :: c_int, c_float, c_double
         real(c_float), value :: vol
         real(c_float), intent(in) :: cenB(3), pos(3,*), top(9), c(5)
         real(c_double), intent(in)    :: disp(3,*), orient(3,3,*)
         real(c_float), intent(inout) :: fm(6)
      end function ofk_mhk_buoy_nacelle_r4
      integer(c_int) function ofk_mhk_store_r4(op, n, srcF, srcM, dstF, dstM) bind(C, name='ofk_mhk_store_r4')
         import :: c_int, c_float, c_double
         integer(c_int), value         :: op, n
         real(c_float), intent(in) :: srcF(3,*), srcM(3,*)
         real(c_float), intent(inout) :: dstF(3,*), dstM(3,*)
      end function ofk_mhk_store_r4
      integer(c_int) function ofk_mhk_am_blade_r4(op, libFma, n, orient, inflowAcc, transAcc, rotAcc, cIN, cIT, cAN, cAT, cAM, &
            FI, FA, MA, yF, yM) bind(C, name='ofk_mhk_am_blade_r4')
         import :: c_int, c_float, c_double
         integer(c_int), value         :: op, libFma, n
         real(c_double), intent(in)    :: orient(3,3,*)
         real(c_float), intent(in) :: inflowAcc(3,*), transAcc(3,*), rotAcc(3,*), cIN(*), cIT(*), cAN(*), cAT(*), cAM(*)
         real(c_float), intent(inout) :: FI(3,*), FA(3,*), MA(3,*), yF(3,*), yM(3,*)
      end function ofk_mhk_am_blade_r4
      integer(c_int) function ofk_mhk_am_tower_r4(op, libFma, n, orient, inflowAcc, transAcc, cIT, cAT, FI, FA, yF) &
            bind(C, name='ofk_mhk_am_tower_r4')
         import :: c_int, c_float, c_double
         integer(c_int), value         :: op, libFma, n
         real(c_double), intent(in)    :: orient(3,3,*)
         real(c_float), intent(in) :: inflowAcc(3,*), transAcc(3,*), cIT(*), cAT(*)
         real(c_float), intent(inout) :: FI(3,*), FA(3,*), yF(3,*)
      end function ofk_mhk_am_tower_r4
   end interface

! Unit bemt-inputs: Fortran interfaces of the C API (bemt_inputs.hpp). An interface block to #include in the
! specification part of a module that has
!    use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long, c_ptr
! (the AeroDyn.f90 overlay in the shim phase, and tests/bemt-inputs/bi_shim_l0.f90). Explicit-shape (*)
! dummies: contiguous actuals (Orientation(:,:,1), orientationAnnulus(:,:,:,k), twist(:,k)) pass by address.
! Optional dummies arrive as NULL when absent (TS 29113).
   interface
      integer(c_int) function ofk_bi_enabled() bind(C, name='ofk_bi_enabled')
         import :: c_int
      end function
      integer(c_int) function ofk_bi_pitch_azimuth(nB, hubOri, rootOri, theta) bind(C, name='ofk_bi_pitch_azimuth')
         import :: c_int, c_double
         integer(c_int), value        :: nB
         real(c_double), intent(in)   :: hubOri(9), rootOri(9,*)
         real(c_double), intent(out)  :: theta(3,*)
      end function
      integer(c_int) function ofk_bi_nspt_r8(nN, hubOri, rootOri, bladeOri, oriAnn, twist, toe, cant) bind(C, name='ofk_bi_nspt_r8')
         import :: c_int, c_double
         integer(c_int), value                  :: nN
         real(c_double), intent(in)             :: hubOri(9), rootOri(9), bladeOri(9,*)
         real(c_double), intent(inout)          :: oriAnn(9,*)
         real(c_double), intent(inout), optional :: twist(*), toe(*), cant(*)
      end function
      integer(c_int) function ofk_bi_nspt_r4(nN, hubOri, rootOri, bladeOri, oriAnn, twist, toe, cant) bind(C, name='ofk_bi_nspt_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value                  :: nN
         real(c_double), intent(in)             :: hubOri(9), rootOri(9), bladeOri(9,*)
         real(c_double), intent(inout)          :: oriAnn(9,*)
         real(c_double), intent(inout), optional :: twist(*)
         real(c_float),  intent(inout), optional :: toe(*), cant(*)
      end function
      integer(c_int) function ofk_bi_ll_r8(nN, bladeOri, oriAnn, twist, toe, cant) bind(C, name='ofk_bi_ll_r8')
         import :: c_int, c_double
         integer(c_int), value         :: nN
         real(c_double), intent(in)    :: bladeOri(9,*)
         real(c_double), intent(inout) :: oriAnn(9,*), twist(*), toe(*), cant(*)
      end function
      integer(c_int) function ofk_bi_ll_r4(nN, bladeOri, oriAnn, twist, toe, cant) bind(C, name='ofk_bi_ll_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value         :: nN
         real(c_double), intent(in)    :: bladeOri(9,*)
         real(c_double), intent(inout) :: oriAnn(9,*), twist(*)
         real(c_float),  intent(inout) :: toe(*), cant(*)
      end function
      integer(c_int) function ofk_bi_rel2hub_r8(nN, pos, disp, hubPos, hubDisp, xhat, oriAnn, relSave, projSave) &
            bind(C, name='ofk_bi_rel2hub_r8')
         import :: c_int, c_double
         integer(c_int), value                   :: nN
         real(c_double), intent(in)              :: pos(3,*), disp(3,*), hubPos(3), hubDisp(3), xhat(3)
         real(c_double), intent(inout), optional :: oriAnn(9,*), relSave(3,*), projSave(3,*)
      end function
      integer(c_int) function ofk_bi_rel2hub_r4(nN, pos, disp, hubPos, hubDisp, xhat, oriAnn, relSave, projSave) &
            bind(C, name='ofk_bi_rel2hub_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value                   :: nN
         real(c_float),  intent(in)              :: pos(3,*), hubPos(3)
         real(c_double), intent(in)              :: disp(3,*), hubDisp(3), xhat(3)
         real(c_double), intent(inout), optional :: oriAnn(9,*), relSave(3,*), projSave(3,*)
      end function
      integer(c_int) function ofk_bi_ttc_r8(nN, secOri, rli, twist, toe, cant) bind(C, name='ofk_bi_ttc_r8')
         import :: c_int, c_double
         integer(c_int), value         :: nN
         real(c_double), intent(in)    :: secOri(9,*), rli(9,*)
         real(c_double), intent(inout) :: twist(*), toe(*), cant(*)
      end function
      integer(c_int) function ofk_bi_ttc_r4(nN, secOri, rli, twist, toe, cant) bind(C, name='ofk_bi_ttc_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value         :: nN
         real(c_double), intent(in)    :: secOri(9,*), rli(9,*)
         real(c_double), intent(inout) :: twist(*)
         real(c_float),  intent(inout) :: toe(*), cant(*)
      end function
      integer(c_int) function ofk_bi_sect_points_r8(nN, nPer, pos, disp, rH, xhat, psiBwd, dpsi, sectPos, rA) &
            bind(C, name='ofk_bi_sect_points_r8')
         import :: c_int, c_double
         integer(c_int), value                   :: nN, nPer
         real(c_double), intent(in)              :: pos(3,*), disp(3,*), rH(3), xhat(3)
         real(c_double), value                   :: psiBwd, dpsi
         real(c_double), intent(inout)           :: sectPos(3,*)
         real(c_double), intent(inout), optional :: rA(3,*)
      end function
      integer(c_int) function ofk_bi_sect_points_r4(nN, nPer, pos, disp, rH, xhat, psiBwd, dpsi, sectPos, rA) &
            bind(C, name='ofk_bi_sect_points_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value                   :: nN, nPer
         real(c_float),  intent(in)              :: pos(3,*), rH(3), xhat(3)
         real(c_double), intent(in)              :: disp(3,*)
         real(c_float),  value                   :: psiBwd, dpsi
         real(c_float),  intent(inout)           :: sectPos(3,*)
         real(c_float),  intent(inout), optional :: rA(3,*)
      end function
      integer(c_int) function ofk_bi_sect_avg_r8(nNodes, nPer, sectVel, wgt, avg) bind(C, name='ofk_bi_sect_avg_r8')
         import :: c_int, c_double
         integer(c_int), value         :: nNodes, nPer
         real(c_double), intent(in)    :: sectVel(3,*)
         real(c_double), value         :: wgt
         real(c_double), intent(inout) :: avg(3,*)
      end function
      integer(c_int) function ofk_bi_sect_avg_r4(nNodes, nPer, sectVel, wgt, avg) bind(C, name='ofk_bi_sect_avg_r4')
         import :: c_int, c_float
         integer(c_int), value         :: nNodes, nPer
         real(c_float),  intent(in)    :: sectVel(3,*)
         real(c_float),  value         :: wgt
         real(c_float),  intent(inout) :: avg(3,*)
      end function
      integer(c_int) function ofk_bi_sect_buffers_r8(key, nPts, nNodes, sectPos, sectVel, rA, avg) &
            bind(C, name='ofk_bi_sect_buffers_r8')
         import :: c_int, c_ptr
         type(*),        intent(in)  :: key             ! the instance's RotMiscVarType
         integer(c_int), value       :: nPts, nNodes
         type(c_ptr),    intent(out) :: sectPos, sectVel, rA, avg
      end function
      integer(c_int) function ofk_bi_sect_buffers_r4(key, nPts, nNodes, sectPos, sectVel, rA, avg) &
            bind(C, name='ofk_bi_sect_buffers_r4')
         import :: c_int, c_ptr
         type(*),        intent(in)  :: key
         integer(c_int), value       :: nPts, nNodes
         type(c_ptr),    intent(out) :: sectPos, sectVel, rA, avg
      end function
      subroutine ofk_bi_free(key) bind(C, name='ofk_bi_free')
         type(*), intent(in) :: key
      end subroutine
      integer(c_long_long) function ofk_bi_stats(key, rk) bind(C, name='ofk_bi_stats')
         import :: c_int, c_long_long
         type(*),        intent(in) :: key
         integer(c_int), value      :: rk
      end function
      subroutine ofk_bi_set_variant(mode, gemm) bind(C, name='ofk_bi_set_variant')
         import :: c_int
         integer(c_int), value :: mode, gemm
      end subroutine
   end interface

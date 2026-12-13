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
      integer(c_int) function ofk_bi_blade_r8(k, nB, inflowVel, tvel, rootOri, pos, disp, ori, rvel, rootPos, rootDisp) &
            bind(C, name='ofk_bi_blade_r8')
         import :: c_int, c_double
         integer(c_int), value                :: k, nB
         real(c_double), intent(in)           :: inflowVel(*), tvel(*)
         real(c_double), intent(in)           :: rootOri(*)
         real(c_double), intent(in), optional :: pos(*), rvel(*), rootPos(*)
         real(c_double), intent(in), optional :: disp(*), ori(*), rootDisp(*)
      end function
      integer(c_int) function ofk_bi_disk_avg_r8(nB, nN, hubOri, dist, avgDiskVel, avgDiskVelDist, vDiskAvg, vDotX, &
            xhat, yhat, zhat, az) bind(C, name='ofk_bi_disk_avg_r8')
         import :: c_int, c_double
         integer(c_int), value                   :: nB, nN
         real(c_double), intent(in)              :: hubOri(9)
         real(c_double), intent(in)              :: dist(*)
         real(c_double), intent(inout)           :: avgDiskVel(3), avgDiskVelDist(3), vDiskAvg(3), vDotX
         real(c_double), intent(inout)           :: xhat(3)
         real(c_double), intent(inout), optional :: yhat(3), zhat(3), az(*)
      end function
      integer(c_int) function ofk_bi_bemt_r8(nB, nN, apm, bemMod, piBy2, hubOri, hubPos, hubDisp, hubRotVel, dist, vin, &
            avgDiskVel, avgDiskVelDist, vDiskAvg, vDotX, yaw, tilt, oa, toe, cant, V0, xhat, unDisk, omega, chi0, &
            psiSkewOffset, psi_s, rLocal, drdz, theta, toeAngle, cantAngle, Vx, Vy, Vz, xVelCorr, omega_z, TSR) &
            bind(C, name='ofk_bi_bemt_r8')
         import :: c_int, c_double
         integer(c_int), value         :: nB, nN, apm, bemMod
         real(c_double), value         :: piBy2
         real(c_double), intent(in)    :: hubOri(9), hubDisp(3)
         real(c_double), intent(in)    :: hubPos(3), hubRotVel(3), dist(*), vin(*)
         real(c_double), intent(inout) :: avgDiskVel(3), avgDiskVelDist(3), vDiskAvg(3), vDotX, yaw, tilt, toe(*), cant(*)
         real(c_double), intent(inout) :: oa(*), xhat(3)
         real(c_double), intent(inout) :: V0(3), unDisk, omega, chi0, psiSkewOffset, psi_s(*), rLocal(*), drdz(*), &
                                          theta(*), toeAngle(*), cantAngle(*), Vx(*), Vy(*), Vz(*), xVelCorr(*), &
                                          omega_z(*), TSR
      end function
      integer(c_int) function ofk_bi_blade_r4(k, nB, inflowVel, tvel, rootOri, pos, disp, ori, rvel, rootPos, rootDisp) &
            bind(C, name='ofk_bi_blade_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value                :: k, nB
         real(c_float),  intent(in)           :: inflowVel(*), tvel(*)
         real(c_double), intent(in)           :: rootOri(*)
         real(c_float),  intent(in), optional :: pos(*), rvel(*), rootPos(*)
         real(c_double), intent(in), optional :: disp(*), ori(*), rootDisp(*)
      end function
      integer(c_int) function ofk_bi_disk_avg_r4(nB, nN, hubOri, dist, avgDiskVel, avgDiskVelDist, vDiskAvg, vDotX, &
            xhat, yhat, zhat, az) bind(C, name='ofk_bi_disk_avg_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value                   :: nB, nN
         real(c_double), intent(in)              :: hubOri(9)
         real(c_float),  intent(in)              :: dist(*)
         real(c_float),  intent(inout)           :: avgDiskVel(3), avgDiskVelDist(3), vDiskAvg(3), vDotX
         real(c_double), intent(inout)           :: xhat(3)
         real(c_double), intent(inout), optional :: yhat(3), zhat(3), az(*)
      end function
      integer(c_int) function ofk_bi_bemt_r4(nB, nN, apm, bemMod, piBy2, hubOri, hubPos, hubDisp, hubRotVel, dist, vin, &
            avgDiskVel, avgDiskVelDist, vDiskAvg, vDotX, yaw, tilt, oa, toe, cant, V0, xhat, unDisk, omega, chi0, &
            psiSkewOffset, psi_s, rLocal, drdz, theta, toeAngle, cantAngle, Vx, Vy, Vz, xVelCorr, omega_z, TSR) &
            bind(C, name='ofk_bi_bemt_r4')
         import :: c_int, c_double, c_float
         integer(c_int), value         :: nB, nN, apm, bemMod
         real(c_float),  value         :: piBy2
         real(c_double), intent(in)    :: hubOri(9), hubDisp(3)
         real(c_float),  intent(in)    :: hubPos(3), hubRotVel(3), dist(*), vin(*)
         real(c_float),  intent(inout) :: avgDiskVel(3), avgDiskVelDist(3), vDiskAvg(3), vDotX, yaw, tilt, toe(*), cant(*)
         real(c_double), intent(inout) :: oa(*), xhat(3)
         real(c_float),  intent(inout) :: V0(3), unDisk, omega, chi0, psiSkewOffset, psi_s(*), rLocal(*), drdz(*), &
                                          theta(*), toeAngle(*), cantAngle(*), Vx(*), Vy(*), Vz(*), xVelCorr(*), &
                                          omega_z(*), TSR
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

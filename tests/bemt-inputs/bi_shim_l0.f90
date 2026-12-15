! Unit bemt-inputs, L0: the PORT side. Each routine is the body designed for the AeroDyn.f90 overlay (card,
! "Shim design"), with the pin's interface. Where the overlay keeps the pin's Fortran body (OFK_BI=fortran,
! kernel return /= 0, an argument combination the kernel does not take), this L0 copy calls the oracle
! (*_ref), which is that body verbatim.
module bi_shim_l0
   use, intrinsic :: iso_c_binding, only: c_int, c_float, c_double, c_long_long, c_ptr, c_f_pointer
   use NWTC_Library
   use ad_bi_types
   use bi_stubs
   use AeroDyn_BI_ref
   implicit none
   private
   public :: StorePitchAndAzimuth_ofk, Calculate_MeshOrientation_NoSweepPitchTwist_ofk, &
             Calculate_MeshOrientation_LiftingLine_ofk, Calculate_MeshOrientation_Rel2Hub_ofk, &
             TwistToeCant_FromLocalPolar_ofk, SetSectAvgInflow_ofk, DiskAvgValues_ofk, SetInputsForBEMT_ofk
   public :: ofk_bi_set_variant, ofk_bi_free, ofk_bi_stats
#include "bemt-inputs/ofk_bemt_inputs.inc"
#ifdef OPENFAST_DOUBLE_PRECISION
#define OFK_BI_NSPT ofk_bi_nspt_r8
#define OFK_BI_LL ofk_bi_ll_r8
#define OFK_BI_REL2HUB ofk_bi_rel2hub_r8
#define OFK_BI_TTC ofk_bi_ttc_r8
#define OFK_BI_SECT_POINTS ofk_bi_sect_points_r8
#define OFK_BI_SECT_AVG ofk_bi_sect_avg_r8
#define OFK_BI_SECT_BUFFERS ofk_bi_sect_buffers_r8
#define OFK_BI_BLADE ofk_bi_blade_r8
#define OFK_BI_DISK_AVG ofk_bi_disk_avg_r8
#define OFK_BI_BEMT ofk_bi_bemt_r8
#else
#define OFK_BI_NSPT ofk_bi_nspt_r4
#define OFK_BI_LL ofk_bi_ll_r4
#define OFK_BI_REL2HUB ofk_bi_rel2hub_r4
#define OFK_BI_TTC ofk_bi_ttc_r4
#define OFK_BI_SECT_POINTS ofk_bi_sect_points_r4
#define OFK_BI_SECT_AVG ofk_bi_sect_avg_r4
#define OFK_BI_SECT_BUFFERS ofk_bi_sect_buffers_r4
#define OFK_BI_BLADE ofk_bi_blade_r4
#define OFK_BI_DISK_AVG ofk_bi_disk_avg_r4
#define OFK_BI_BEMT ofk_bi_bemt_r4
#endif
contains

! ---- StorePitchAndAzimuth (pin :3947-3978)
subroutine StorePitchAndAzimuth_ofk(p, u, m, ErrStat, ErrMsg)
   type(RotParameterType),  intent(in   )  :: p
   type(RotInputType),      intent(in   )  :: u
   type(RotMiscVarType),    intent(inout)  :: m
   integer(IntKi),          intent(  out)  :: ErrStat
   character(*),            intent(  out)  :: ErrMsg
   real(R8Ki)                              :: theta(3)
   integer(intKi)                          :: k
   if (ofk_bi_enabled() /= 0) then
      ErrStat = ErrID_None
      ErrMsg  = ""
      do k = 1, p%NumBlades
         if (ofk_bi_pitch_azimuth(1_c_int, u%HubMotion%Orientation(:,:,1), u%BladeRootMotion(k)%Orientation(:,:,1), theta) /= 0) &
            exit
         if (k<=size(BPitch)) then
            m%AllOuts( BPitch(  k) ) = -theta(3)*R2D
         endif
         if (k<=size(m%hub_theta_x_root)) then
             m%hub_theta_x_root(k) = theta(1)
         end if
      end do
      if (k > p%NumBlades) return
   end if
   call StorePitchAndAzimuth_ref(p, u, m, ErrStat, ErrMsg)
end subroutine

! ---- Calculate_MeshOrientation_NoSweepPitchTwist (pin :4052-4106)
subroutine Calculate_MeshOrientation_NoSweepPitchTwist_ofk(p, u, m, twist, toe, cant, ErrStat, ErrMsg)
   type(RotParameterType),  intent(in   )  :: p
   type(RotInputType),      intent(in   )  :: u
   type(RotMiscVarType),    intent(inout)  :: m
   real(R8Ki), optional,    intent(  out)  :: twist(p%NumBlNds,p%NumBlades)
   real(ReKi), optional,    intent(  out)  :: toe(p%NumBlNds,p%NumBlades)
   real(ReKi), optional,    intent(  out)  :: cant(p%NumBlNds,p%NumBlades)
   integer(IntKi),          intent(  out)  :: ErrStat
   character(*),            intent(  out)  :: ErrMsg
   integer(intKi)                          :: k
   if (ofk_bi_enabled() /= 0 .and. present(twist) .and. present(toe) .and. present(cant)) then
      ErrStat = ErrID_None
      ErrMsg  = ""
      do k = 1, p%NumBlades
         if (OFK_BI_NSPT(int(p%NumBlNds, c_int), u%HubMotion%Orientation(:,:,1), u%BladeRootMotion(k)%Orientation(:,:,1), &
                          u%BladeMotion(k)%Orientation, m%orientationAnnulus(:,:,:,k), twist(:,k), toe(:,k), cant(:,k)) /= 0) exit
      end do
      if (k > p%NumBlades) return   ! (k = 1 failing writes nothing; the kernel fails only before any write)
   end if
   call Calculate_MeshOrientation_NoSweepPitchTwist_ref(p, u, m, twist, toe, cant, ErrStat, ErrMsg)
end subroutine

! ---- Calculate_MeshOrientation_LiftingLine (pin :4108-4141)
subroutine Calculate_MeshOrientation_LiftingLine_ofk(p, u, m, twist, toe, cant, ErrStat, ErrMsg)
   type(RotParameterType),  intent(in   )  :: p
   type(RotInputType),      intent(in   )  :: u
   type(RotMiscVarType),    intent(inout)  :: m
   real(R8Ki),              intent(  out)  :: twist(p%NumBlNds,p%NumBlades)
   real(ReKi),              intent(  out)  :: toe(p%NumBlNds,p%NumBlades)
   real(ReKi),              intent(  out)  :: cant(p%NumBlNds,p%NumBlades)
   integer(IntKi),          intent(  out)  :: ErrStat
   character(*),            intent(  out)  :: ErrMsg
   integer(intKi)                          :: k
   if (ofk_bi_enabled() /= 0) then
      ErrStat = ErrID_None
      ErrMsg  = ""
      do k = 1, p%NumBlades
         if (OFK_BI_LL(int(p%NumBlNds, c_int), u%BladeMotion(k)%Orientation, m%orientationAnnulus(:,:,:,k), &
                        twist(:,k), toe(:,k), cant(:,k)) /= 0) exit
      end do
      if (k > p%NumBlades) return
   end if
   call Calculate_MeshOrientation_LiftingLine_ref(p, u, m, twist, toe, cant, ErrStat, ErrMsg)
end subroutine

! ---- Calculate_MeshOrientation_Rel2Hub (pin :4001-4049); absent optionals pass through as NULL
subroutine Calculate_MeshOrientation_Rel2Hub_ofk(Mesh1, HubMotion, x_hat_disk, orientationAnnulus, elemPosRelToHub_save, elemPosRotorProj_save)
   TYPE(MeshType),             intent(in)  :: Mesh1
   TYPE(MeshType),             intent(in)  :: HubMotion
   REAL(R8Ki),                 intent(in)  :: x_hat_disk(3)
   REAL(R8Ki), optional,       intent(out) :: orientationAnnulus(3,3,Mesh1%NNodes)
   real(R8Ki), optional,       intent(out) :: elemPosRelToHub_save( 3,Mesh1%NNodes)
   real(R8Ki), optional,       intent(out) :: elemPosRotorProj_save(3,Mesh1%NNodes)
   if (ofk_bi_enabled() /= 0) then
      if (OFK_BI_REL2HUB(int(Mesh1%NNodes, c_int), Mesh1%Position, Mesh1%TranslationDisp, HubMotion%Position(:,1), &
                          HubMotion%TranslationDisp(:,1), x_hat_disk, orientationAnnulus, elemPosRelToHub_save, &
                          elemPosRotorProj_save) == 0) return
   end if
   call Calculate_MeshOrientation_Rel2Hub_ref(Mesh1, HubMotion, x_hat_disk, orientationAnnulus, elemPosRelToHub_save, elemPosRotorProj_save)
end subroutine

! ---- TwistToeCant_FromLocalPolar (pin :3982-3998)
subroutine TwistToeCant_FromLocalPolar_ofk(secMesh, R_li, twist, toe, cant)
   type(MeshType), intent(in   ) :: secMesh
   real(R8Ki),     intent(in   ) :: R_li(3,3,secMesh%NNodes)
   real(R8Ki),     intent(out  ) :: twist(secMesh%NNodes)
   real(ReKi),     intent(out  ) :: toe  (secMesh%NNodes)
   real(ReKi),     intent(out  ) :: cant (secMesh%NNodes)
   if (ofk_bi_enabled() /= 0) then
      if (OFK_BI_TTC(int(secMesh%NNodes, c_int), secMesh%Orientation, R_li, twist, toe, cant) == 0) return
   end if
   call TwistToeCant_FromLocalPolar_ref(secMesh, R_li, twist, toe, cant)
end subroutine

! ---- SetSectAvgInflow (pin :3404-3542): the batched body SectAvgInflow_batched, else the pin's per-node body
subroutine SetSectAvgInflow_ofk(t, p, p_AD, u, RotInflow, m, errStat, errMsg)
   real(DbKi),                   intent(in   )  :: t
   type(RotParameterType),       intent(in   )  :: p
   type(AD_ParameterType),       intent(in   )  :: p_AD
   type(RotInputType),           intent(in   )  :: u
   type(RotInflowType),          intent(in   )  :: RotInflow
   type(RotMiscVarType),         intent(inout)  :: m
   integer(IntKi),               intent(  out)  :: errStat
   character(*),                 intent(  out)  :: errMsg
   if (.not. SectAvgInflow_batched(t, p, p_AD, u, RotInflow, m, errStat, errMsg)) &
      call SetSectAvgInflow_ref(t, p, p_AD, u, RotInflow, m, errStat, errMsg)
end subroutine

! OFK-BI-BATCHED-BEGIN (this function is inserted verbatim in the AeroDyn.f90 overlay)
!> OpenFAST-kokkos unit 5 S4 (bemt-inputs, tests/bemt-inputs/unit.md): SetSectAvgInflow batched (F-A5): all sector
!! points of all nodes in one wind call, all nodes in one TwrInflArray call. Taken only when the wind call is
!! pointwise for this field and every input is valid. Returns .false. without writing m%SectAvgInflow when it
!! does not apply or when any batched call reports a status other than ErrID_None: the caller then runs the pin's
!! per-node body from scratch, which reproduces the pin's partial outputs and messages exactly.
logical function SectAvgInflow_batched(t, p, p_AD, u, RotInflow, m, errStat, errMsg)
   real(DbKi),                   intent(in   )  :: t
   type(RotParameterType),       intent(in   )  :: p
   type(AD_ParameterType),       intent(in   )  :: p_AD
   type(RotInputType),           intent(in   )  :: u
   type(RotInflowType),          intent(in   )  :: RotInflow
   type(RotMiscVarType),         intent(inout)  :: m
   integer(IntKi),               intent(  out)  :: errStat
   character(*),                 intent(  out)  :: errMsg
   real(ReKi)              :: x_hat_disk(3), r_H(3), dpsi, PosOffset(3), wgt
   real(ReKi), allocatable :: SectAcc(:,:)
   real(ReKi), pointer     :: SectPos(:,:), SectVel(:,:), rA(:,:), avg(:,:)
   type(c_ptr)             :: cp1, cp2, cp3, cp4
   integer(intKi)          :: k, nN, nNd, nPts, nPer
   integer(intKi)          :: errStat2
   character(ErrMsgLen)    :: errMsg2
   logical                 :: ok
   SectAvgInflow_batched = .false.
   errStat = ErrID_None
   errMsg  = ""
   nNd = p%NumBlNds; nPer = p_AD%SA_nPerSec
   nN = p%NumBlades * nNd; nPts = nN * nPer
   ! MHK with SeaState: WaveField_GetWaveVelAcc_AD carries m%WaveField_m from point to point; the pin's per-node
   ! body is kept for it (orchestrator decision Q2, card)
   ok = ofk_bi_enabled() /= 0 .and. associated(p_AD%FlowField) .and. p_AD%SA_Weighting == SA_Wgt_Uniform &
        .and. nPer > 0 .and. nN > 0 .and. .not. (p%MHK /= MHK_None .and. p_AD%CompSeaSt)
   ! pointwise wind only (whitelist): Point_FieldType returns values by index IStart + i - 1, User_FieldType is unknown
   if (ok) ok = any(p_AD%FlowField%FieldType == [Uniform_FieldType, Grid3D_FieldType, Grid4D_FieldType])
   if (ok) ok = OFK_BI_SECT_BUFFERS(m, int(nPts, c_int), int(nN, c_int), cp1, cp2, cp3, cp4) == 0
   if (.not. ok) return
   call c_f_pointer(cp1, SectPos, [3, nPts]); call c_f_pointer(cp2, SectVel, [3, nPts])
   call c_f_pointer(cp3, rA, [3, nN]);        call c_f_pointer(cp4, avg, [3, nN])
   SectVel = 0.0_ReKi
   wgt  = 1.0_ReKi/p_AD%SA_nPerSec
   dpsi = (p_AD%SA_PsiFwd-p_AD%SA_PsiBwd)/(p_AD%SA_nPerSec-1)
   x_hat_disk = real(u%HubMotion%Orientation(1,:,1), ReKi)
   r_H = u%HubMotion%Position(:,1) + u%HubMotion%TranslationDisp(:,1)
   do k = 1, p%NumBlades
      if (OFK_BI_SECT_POINTS(int(nNd, c_int), int(nPer, c_int), u%BladeMotion(k)%Position, u%BladeMotion(k)%TranslationDisp, &
                              r_H, x_hat_disk, p_AD%SA_PsiBwd, dpsi, SectPos(:, (k-1)*nNd*nPer+1:), rA(:, (k-1)*nNd+1:)) /= 0) return
   end do
   if (p%MHK /= MHK_None) then
      PosOffset = [0.0_ReKi, 0.0_ReKi, p%WtrDpth]
   else
      PosOffset = 0.0_ReKi
   end if
   call IfW_FlowField_GetVelAcc(p_AD%FlowField, 1_IntKi, t, SectPos, SectVel, SectAcc, errStat=errStat2, errMsg=errMsg2, &
                                PosOffset=PosOffset)
   if (errStat2 /= ErrID_None) return   ! any status: the per-node body reproduces the pin's outputs and messages
   if (OFK_BI_SECT_AVG(int(nN, c_int), int(nPer, c_int), SectVel, wgt, avg) /= 0) return
   if (p%TwrPotent /= TwrPotent_none .or. p%TwrShadow /= TwrShadow_none) then
      call TwrInflArray( p, u, RotInflow, m, rA, avg, errStat2, errMsg2)
      if (errStat2 /= ErrID_None) return   ! (CheckTwrInfl fatal: nothing written) the pin body, from scratch
   end if
   m%SectAvgInflow(:, 1:nNd, 1:p%NumBlades) = reshape(avg, [3, nNd, p%NumBlades])
   SectAvgInflow_batched = .true.
end function SectAvgInflow_batched
! OFK-BI-BATCHED-END

! ---- DiskAvgValues (pin :3867-3945): K3, else the pin's body
subroutine DiskAvgValues_ofk(p, u, RotInflow, m, x_hat_disk, y_hat_disk, z_hat_disk, Azimuth)
   type(RotParameterType),  intent(in   )  :: p
   type(RotInputType),      intent(in   )  :: u
   type(RotInflowType),     intent(in   )  :: RotInflow
   type(RotMiscVarType),    intent(inout)  :: m
   real(R8Ki),              intent(  out)  :: x_hat_disk(3)
   real(R8Ki), optional,    intent(  out)  :: y_hat_disk(3)
   real(R8Ki), optional,    intent(  out)  :: z_hat_disk(3)
   real(R8Ki), optional,    intent(  out)  :: Azimuth(p%NumBlades)
   if (.not. DiskAvgValues_kernel(p, u, RotInflow, m, x_hat_disk, y_hat_disk, z_hat_disk, Azimuth)) &
      call DiskAvgValues_ref(p, u, RotInflow, m, x_hat_disk, y_hat_disk, z_hat_disk, Azimuth)
end subroutine

! ---- SetInputsForBEMT (pin :3548-3865): K4, else the pin's body
subroutine SetInputsForBEMT_ofk(p, p_AD, u, RotInflow, m, indx, errStat, errMsg)
   type(RotParameterType),  intent(in   )  :: p
   type(AD_ParameterType),  intent(in   )  :: p_AD
   type(RotInputType),      intent(in   )  :: u
   type(RotInflowType),     intent(in   )  :: RotInflow
   type(RotMiscVarType),    intent(inout)  :: m
   integer,                 intent(in   )  :: indx
   integer(IntKi),          intent(  out)  :: ErrStat
   character(*),            intent(  out)  :: ErrMsg
   if (.not. SetInputsForBEMT_kernel(p, p_AD, u, RotInflow, m, indx, ErrStat, ErrMsg)) &
      call SetInputsForBEMT_ref(p, p_AD, u, RotInflow, m, indx, ErrStat, ErrMsg)
end subroutine

! In the overlay the K4 kernel path calls the (shimmed) StorePitchAndAzimuth; here that is the _ofk routine.
#define StorePitchAndAzimuth StorePitchAndAzimuth_ofk
! OFK-BI-K34-BEGIN (these three functions are inserted verbatim in the AeroDyn.f90 overlay)
!> OpenFAST-kokkos unit 5 S4 (bemt-inputs, tests/bemt-inputs/unit.md): the arrays K3/K4 read and write are allocated
!! with the shapes the kernels index (as AD_Init leaves them). Anything else: .false., the pin's body.
logical function BEMTInputs_ok(p, u, RotInflow, m, geom)
   type(RotParameterType),  intent(in   )  :: p
   type(RotInputType),      intent(in   )  :: u
   type(RotInflowType),     intent(in   )  :: RotInflow
   type(RotMiscVarType),    intent(in   )  :: m
   logical,                 intent(in   )  :: geom   ! K4 (SetInputsForBEMT) also reads the blade meshes' geometry
   integer(intKi)                          :: k, nB, nN
   BEMTInputs_ok = .false.
   nB = p%NumBlades; nN = p%NumBlNds
   if (nB < 1 .or. nN < 1) return
   if (.not. allocated(m%DisturbedInflow) .or. .not. allocated(u%BladeMotion) .or. .not. allocated(u%BladeRootMotion)) return
   if (.not. allocated(RotInflow%Blade) .or. .not. allocated(u%HubMotion%Orientation)) return
   if (size(m%DisturbedInflow,1) /= 3 .or. size(m%DisturbedInflow,2) /= nN .or. size(m%DisturbedInflow,3) < nB) return
   if (size(u%BladeMotion) < nB .or. size(u%BladeRootMotion) < nB .or. size(RotInflow%Blade) < nB) return
   if (size(u%HubMotion%Orientation,3) < 1) return
   do k = 1, nB
      if (.not. allocated(RotInflow%Blade(k)%InflowVel) .or. .not. allocated(u%BladeMotion(k)%TranslationVel)) return
      if (.not. allocated(u%BladeRootMotion(k)%Orientation)) return
      if (size(RotInflow%Blade(k)%InflowVel,1) /= 3 .or. size(RotInflow%Blade(k)%InflowVel,2) < nN) return
      if (size(u%BladeMotion(k)%TranslationVel,1) /= 3 .or. size(u%BladeMotion(k)%TranslationVel,2) < nN) return
      if (size(u%BladeRootMotion(k)%Orientation,3) < 1) return
      if (geom) then
         if (u%BladeMotion(k)%NNodes /= nN .or. u%BladeRootMotion(k)%NNodes < 1) return
         if (.not. allocated(u%BladeMotion(k)%TranslationDisp)) return   ! (Position: every committed mesh has it)
         if (.not. allocated(u%BladeMotion(k)%Orientation) .or. .not. allocated(u%BladeMotion(k)%RotationVel)) return
         if (.not. allocated(u%BladeRootMotion(k)%TranslationDisp)) return
         if (size(u%BladeMotion(k)%RotationVel,2) < nN .or. size(u%BladeMotion(k)%Orientation,3) < nN) return
      end if
   end do
   BEMTInputs_ok = .true.
end function BEMTInputs_ok

!> OpenFAST-kokkos unit 5 S4: DiskAvgValues through the K3 kernel. .false. (nothing written): the pin's body.
logical function DiskAvgValues_kernel(p, u, RotInflow, m, x_hat_disk, y_hat_disk, z_hat_disk, Azimuth)
   type(RotParameterType),  intent(in   )  :: p
   type(RotInputType),      intent(in   )  :: u
   type(RotInflowType),     intent(in   )  :: RotInflow
   type(RotMiscVarType),    intent(inout)  :: m
   real(R8Ki),              intent(  out)  :: x_hat_disk(3)
   real(R8Ki), optional,    intent(  out)  :: y_hat_disk(3)
   real(R8Ki), optional,    intent(  out)  :: z_hat_disk(3)
   real(R8Ki), optional,    intent(  out)  :: Azimuth(p%NumBlades)
   integer(intKi)                          :: k
   DiskAvgValues_kernel = .false.
   if (ofk_bi_enabled() == 0) return
   if ((present(y_hat_disk) .neqv. present(z_hat_disk)) .or. (present(y_hat_disk) .neqv. present(Azimuth))) return
   if (.not. BEMTInputs_ok(p, u, RotInflow, m, .false.)) return
   do k = 1, p%NumBlades
      if (OFK_BI_BLADE(int(k-1, c_int), int(p%NumBlades, c_int), RotInflow%Blade(k)%InflowVel, &
                       u%BladeMotion(k)%TranslationVel, u%BladeRootMotion(k)%Orientation) /= 0) return
   end do
   DiskAvgValues_kernel = OFK_BI_DISK_AVG(int(p%NumBlades, c_int), int(p%NumBlNds, c_int), u%HubMotion%Orientation(:,:,1), &
                             m%DisturbedInflow, m%AvgDiskVel, m%AvgDiskVelDist, m%V_diskAvg, m%V_dot_x, x_hat_disk, &
                             y_hat_disk, z_hat_disk, Azimuth) == 0
end function DiskAvgValues_kernel

!> OpenFAST-kokkos unit 5 S4: SetInputsForBEMT through the K4 kernel (one call per rotor; K4 runs K3 and the K1 bodies),
!! with StorePitchAndAzimuth (K1 shim) first and the UserProp copy last, as in the pin. .false.: the pin's body, from
!! scratch (it overwrites everything written here): an AeroProjMod other than 1..3 (WrScr + STOP), polar with fewer than
!! 2 nodes (the pin reads drdz(2,k)), arrays not as AD_Init leaves them, any status from StorePitchAndAzimuth.
logical function SetInputsForBEMT_kernel(p, p_AD, u, RotInflow, m, indx, ErrStat, ErrMsg)
   type(RotParameterType),  intent(in   )  :: p
   type(AD_ParameterType),  intent(in   )  :: p_AD
   type(RotInputType),      intent(in   )  :: u
   type(RotInflowType),     intent(in   )  :: RotInflow
   type(RotMiscVarType),    intent(inout)  :: m
   integer,                 intent(in   )  :: indx
   integer(IntKi),          intent(  out)  :: ErrStat
   character(*),            intent(  out)  :: ErrMsg
   integer(intKi)                          :: k, nB, nN, rc
   integer(IntKi)                          :: ErrStat2
   character(ErrMsgLen)                    :: ErrMsg2
   SetInputsForBEMT_kernel = .false.
   ErrStat = ErrID_None
   ErrMsg  = ""
   nB = p%NumBlades; nN = p%NumBlNds
   if (ofk_bi_enabled() == 0) return
   if (p%AeroProjMod /= APM_BEM_NoSweepPitchTwist .and. p%AeroProjMod /= APM_BEM_Polar .and. p%AeroProjMod /= APM_LiftingLine) return
   if (p%AeroProjMod == APM_BEM_Polar .and. nN < 2) return
   if (.not. BEMTInputs_ok(p, u, RotInflow, m, .true.)) return
   if (.not. allocated(u%HubMotion%TranslationDisp)) return
   if (.not. allocated(u%HubMotion%RotationVel)) return
   if (.not. allocated(m%orientationAnnulus) .or. .not. allocated(m%Toe) .or. .not. allocated(m%Cant)) return
   if (any(shape(m%orientationAnnulus) /= [3, 3, nN, nB]) .or. any(shape(m%Toe) /= [nN, nB]) .or. any(shape(m%Cant) /= [nN, nB])) return
   if (p_AD%SectAvg) then
      if (.not. allocated(m%SectAvgInflow)) return
      if (any(shape(m%SectAvgInflow) /= [3, nN, nB])) return
   end if
   if (.not. allocated(m%BEMT_u(indx)%psi_s) .or. .not. allocated(m%BEMT_u(indx)%rLocal)) return
   if (.not. allocated(m%BEMT_u(indx)%drdz) .or. .not. allocated(m%BEMT_u(indx)%theta)) return
   if (.not. allocated(m%BEMT_u(indx)%toeAngle) .or. .not. allocated(m%BEMT_u(indx)%cantAngle)) return
   if (.not. allocated(m%BEMT_u(indx)%Vx) .or. .not. allocated(m%BEMT_u(indx)%Vy) .or. .not. allocated(m%BEMT_u(indx)%Vz)) return
   if (.not. allocated(m%BEMT_u(indx)%xVelCorr) .or. .not. allocated(m%BEMT_u(indx)%omega_z)) return
   if (size(m%BEMT_u(indx)%psi_s) /= nB) return
   if (any(shape(m%BEMT_u(indx)%rLocal) /= [nN, nB]) .or. any(shape(m%BEMT_u(indx)%drdz) /= [nN, nB])) return
   if (any(shape(m%BEMT_u(indx)%theta) /= [nN, nB]) .or. any(shape(m%BEMT_u(indx)%toeAngle) /= [nN, nB])) return
   if (any(shape(m%BEMT_u(indx)%cantAngle) /= [nN, nB]) .or. any(shape(m%BEMT_u(indx)%Vx) /= [nN, nB])) return
   if (any(shape(m%BEMT_u(indx)%Vy) /= [nN, nB]) .or. any(shape(m%BEMT_u(indx)%Vz) /= [nN, nB])) return
   if (any(shape(m%BEMT_u(indx)%xVelCorr) /= [nN, nB]) .or. any(shape(m%BEMT_u(indx)%omega_z) /= [nN, nB])) return

   call StorePitchAndAzimuth(p, u, m, ErrStat2, ErrMsg2)
   if (ErrStat2 /= ErrID_None) return
   do k = 1, nB
      if (OFK_BI_BLADE(int(k-1, c_int), int(nB, c_int), RotInflow%Blade(k)%InflowVel, u%BladeMotion(k)%TranslationVel, &
                       u%BladeRootMotion(k)%Orientation, u%BladeMotion(k)%Position, u%BladeMotion(k)%TranslationDisp, &
                       u%BladeMotion(k)%Orientation, u%BladeMotion(k)%RotationVel, u%BladeRootMotion(k)%Position, &
                       u%BladeRootMotion(k)%TranslationDisp) /= 0) return
   end do
   associate (b => m%BEMT_u(indx))
      if (p_AD%SectAvg) then
         rc = OFK_BI_BEMT(int(nB, c_int), int(nN, c_int), int(p%AeroProjMod, c_int), int(p%BEM_Mod, c_int), PiBy2, &
                 u%HubMotion%Orientation(:,:,1), u%HubMotion%Position(:,1), u%HubMotion%TranslationDisp(:,1), &
                 u%HubMotion%RotationVel(:,1), m%DisturbedInflow, m%SectAvgInflow, m%AvgDiskVel, m%AvgDiskVelDist, &
                 m%V_diskAvg, m%V_dot_x, m%Yaw, m%tilt, m%orientationAnnulus, m%Toe, m%Cant, b%V0, b%x_hat_disk, &
                 b%Un_disk, b%omega, b%chi0, b%psiSkewOffset, b%psi_s, b%rLocal, b%drdz, b%theta, b%toeAngle, &
                 b%cantAngle, b%Vx, b%Vy, b%Vz, b%xVelCorr, b%omega_z, b%TSR)
      else
         rc = OFK_BI_BEMT(int(nB, c_int), int(nN, c_int), int(p%AeroProjMod, c_int), int(p%BEM_Mod, c_int), PiBy2, &
                 u%HubMotion%Orientation(:,:,1), u%HubMotion%Position(:,1), u%HubMotion%TranslationDisp(:,1), &
                 u%HubMotion%RotationVel(:,1), m%DisturbedInflow, m%DisturbedInflow, m%AvgDiskVel, m%AvgDiskVelDist, &
                 m%V_diskAvg, m%V_dot_x, m%Yaw, m%tilt, m%orientationAnnulus, m%Toe, m%Cant, b%V0, b%x_hat_disk, &
                 b%Un_disk, b%omega, b%chi0, b%psiSkewOffset, b%psi_s, b%rLocal, b%drdz, b%theta, b%toeAngle, &
                 b%cantAngle, b%Vx, b%Vy, b%Vz, b%xVelCorr, b%omega_z, b%TSR)
      end if
   end associate
   if (rc /= 0) return

   !..........................
   ! User/Control property for AFI
   !..........................
   m%BEMT_u(indx)%UserProp = u%UserProp
   SetInputsForBEMT_kernel = .true.
end function SetInputsForBEMT_kernel
! OFK-BI-K34-END
#undef StorePitchAndAzimuth

end module bi_shim_l0

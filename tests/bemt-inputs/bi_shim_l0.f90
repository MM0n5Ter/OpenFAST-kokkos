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
             TwistToeCant_FromLocalPolar_ofk, SetSectAvgInflow_ofk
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
#else
#define OFK_BI_NSPT ofk_bi_nspt_r4
#define OFK_BI_LL ofk_bi_ll_r4
#define OFK_BI_REL2HUB ofk_bi_rel2hub_r4
#define OFK_BI_TTC ofk_bi_ttc_r4
#define OFK_BI_SECT_POINTS ofk_bi_sect_points_r4
#define OFK_BI_SECT_AVG ofk_bi_sect_avg_r4
#define OFK_BI_SECT_BUFFERS ofk_bi_sect_buffers_r4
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

end module bi_shim_l0

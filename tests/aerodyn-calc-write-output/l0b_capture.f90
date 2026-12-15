module calc_write_output_l0b
   use AeroDyn_Types
   use FVW_Types, only: FVW_PackMisc, FVW_UnpackMisc, FVW_PackOutput, FVW_UnpackOutput
   use ModReg
   implicit none
   private
   public :: capture_before, capture_after, load_snapshot, write_result

   character(*), parameter :: format_id = 'ofk-calc-write-output-l0b-1'
   type :: mesh_ref
      type(MeshType), pointer :: mesh => null()
   end type

contains

   subroutine check(status, message)
      integer, intent(in) :: status
      character(*), intent(in) :: message
      if (status /= ErrID_None) error stop trim(message)
   end subroutine

   subroutine open_snapshot(file, writing, rf)
      character(*), intent(in) :: file
      logical, intent(in) :: writing
      type(RegFile), intent(out) :: rf
      integer :: unit, status
      character(ErrMsgLen) :: message
      character(len(format_id)) :: identifier
      if (writing) then
         open(newunit=unit, file=file, status='new', access='stream', form='unformatted', action='write')
         call InitRegFile(rf, unit, status, message)
         call check(status, message)
         call RegPack(rf, format_id)
      else
         open(newunit=unit, file=file, status='old', access='stream', form='unformatted', action='read')
         call OpenRegFile(rf, unit, status, message)
         call check(status, message)
         call RegUnpack(rf, identifier)
         call check(rf%ErrStat, rf%ErrMsg)
         if (identifier /= format_id) error stop 'unknown snapshot format'
      end if
   end subroutine

   subroutine finish_snapshot(rf)
      type(RegFile), intent(inout) :: rf
      integer :: status
      character(ErrMsgLen) :: message
      call CloseRegFile(rf, status, message)
      call check(status, message)
   end subroutine

   ! List the caller meshes and the working meshes of the two line-to-point
   ! maps. Ordering is part of the capture format.
   subroutine mesh_list(u, y, m, refs)
      type(RotInputType), target, intent(in) :: u
      type(RotOutputType), target, intent(in) :: y
      type(RotMiscVarType), target, intent(in) :: m
      type(mesh_ref), allocatable, intent(out) :: refs(:)
      integer :: k, first, blades

      blades = size(y%BladeLoad)
      allocate(refs(11 + 8*blades))
      refs(1:11) = [mesh_ref(u%HubMotion), mesh_ref(y%HubLoad), mesh_ref(u%NacelleMotion), mesh_ref(y%NacelleLoad), &
         mesh_ref(u%TowerMotion), mesh_ref(y%TowerLoad), mesh_ref(u%TFinMotion), mesh_ref(y%TFinLoad), &
         mesh_ref(u%GSMotion), mesh_ref(y%GSLoad), mesh_ref(m%HubLoad)]
      do k=1,blades
         first = 12 + 8*(k-1)
         refs(first:first+7) = [mesh_ref(u%BladeMotion(k)), mesh_ref(y%BladeLoad(k)), &
            mesh_ref(u%BladeRootMotion(k)), mesh_ref(m%BladeRootLoad(k)), &
            mesh_ref(m%B_L_2_H_P(k)%Augmented_Ln2_Src), mesh_ref(m%B_L_2_H_P(k)%Lumped_Points_Src), &
            mesh_ref(m%B_L_2_R_P(k)%Augmented_Ln2_Src), mesh_ref(m%B_L_2_R_P(k)%Lumped_Points_Src)]
      end do
   end subroutine

   subroutine pack_mesh_metadata(rf, mesh)
      type(RegFile), intent(inout) :: rf
      type(MeshType), intent(in) :: mesh
      call RegPack(rf, mesh%RemapFlag)
      call RegPack(rf, mesh%nextelem)
   end subroutine

   subroutine unpack_mesh_metadata(rf, mesh)
      type(RegFile), intent(inout) :: rf
      type(MeshType), intent(inout) :: mesh
      call RegUnpack(rf, mesh%RemapFlag)
      call RegUnpack(rf, mesh%nextelem)
   end subroutine

   subroutine pack_graph(rf, refs)
      type(RegFile), intent(inout) :: rf
      type(mesh_ref), intent(in) :: refs(:)
      type(MeshType), pointer :: partner
      integer :: i, j, peer

      do i=1,size(refs)
         if (.not. refs(i)%mesh%Initialized) cycle
         partner => refs(i)%mesh%SiblingMesh
         peer = 0
         if (associated(partner)) then
            if (.not. associated(partner%SiblingMesh, refs(i)%mesh)) error stop 'non-reciprocal mesh sibling'
            peer = -1
            do j=1,size(refs)
               if (.not. associated(partner, refs(j)%mesh)) cycle
               peer = j
               exit
            end do
         end if
         call pack_mesh_metadata(rf, refs(i)%mesh)
         call RegPack(rf, peer)
         if (peer == -1) then
            ! A time-history motion mesh supplied to Calc_WriteOutput may be
            ! a copy. Capture the actual sibling rather than linking the copy.
            call MeshPack(rf, partner)
            call pack_mesh_metadata(rf, partner)
         end if
      end do
   end subroutine

   subroutine link_sibling(primary, secondary)
      type(MeshType), target, intent(inout) :: primary, secondary
      type(MeshType) :: saved
      integer :: status, cursor
      character(ErrMsgLen) :: message

      if (.not. primary%Committed .or. .not. secondary%Committed) error stop 'sibling mesh is uncommitted'
      if (primary%nNodes /= secondary%nNodes) error stop 'sibling node count mismatch'
      if (any(primary%Position /= secondary%Position) .or. &
          any(primary%RefOrientation /= secondary%RefOrientation)) error stop 'sibling geometry mismatch'
      call MeshCopy(secondary, saved, MESH_NEWCOPY, status, message)
      call check(status, message)
      cursor = secondary%nextelem
      call MeshDestroy(secondary, status, message)
      call check(status, message)
      call MeshCopy(primary, secondary, MESH_SIBLING, status, message, IOS=saved%IOS, &
         Force=saved%FieldMask(MASKID_FORCE), Moment=saved%FieldMask(MASKID_MOMENT), &
         Orientation=saved%FieldMask(MASKID_ORIENTATION), TranslationDisp=saved%FieldMask(MASKID_TRANSLATIONDISP), &
         TranslationVel=saved%FieldMask(MASKID_TRANSLATIONVEL), RotationVel=saved%FieldMask(MASKID_ROTATIONVEL), &
         TranslationAcc=saved%FieldMask(MASKID_TRANSLATIONACC), RotationAcc=saved%FieldMask(MASKID_ROTATIONACC), &
         nScalars=saved%nScalars)
      call check(status, message)
      call MeshCopy(saved, secondary, MESH_UPDATECOPY, status, message)
      call check(status, message)
      secondary%nextelem = cursor
      call MeshDestroy(saved, status, message)
      call check(status, message)
   end subroutine

   subroutine unpack_graph(rf, refs, external, internal_count, external_count, remap_count)
      type(RegFile), intent(inout) :: rf
      type(mesh_ref), intent(in) :: refs(:)
      type(MeshType), allocatable, target, intent(out) :: external(:)
      integer, intent(out) :: internal_count, external_count, remap_count
      integer :: i, j
      integer :: peers(size(refs))

      peers = 0
      allocate(external(size(refs)))
      internal_count = 0
      external_count = 0
      remap_count = 0
      do i=1,size(refs)
         if (.not. refs(i)%mesh%Initialized) cycle
         call unpack_mesh_metadata(rf, refs(i)%mesh)
         if (refs(i)%mesh%RemapFlag) remap_count = remap_count + 1
         call RegUnpack(rf, peers(i))
         call check(rf%ErrStat, rf%ErrMsg)
         if (peers(i) == -1) then
            call MeshUnpack(rf, external(i))
            call unpack_mesh_metadata(rf, external(i))
            call check(rf%ErrStat, rf%ErrMsg)
         end if
      end do

      do i=1,size(refs)
         j = peers(i)
         if (j < -1 .or. j > size(refs) .or. j == i) error stop 'invalid sibling index'
         if (j > 0) then
            if (peers(j) /= i) error stop 'inconsistent sibling indices'
            if (j < i) cycle
            if (refs(i)%mesh%RemapFlag .neqv. refs(j)%mesh%RemapFlag) error stop 'inconsistent sibling remap flags'
            call link_sibling(refs(i)%mesh, refs(j)%mesh)
            internal_count = internal_count + 1
         else if (j == -1) then
            if (refs(i)%mesh%RemapFlag .neqv. external(i)%RemapFlag) error stop 'inconsistent external remap flags'
            call link_sibling(refs(i)%mesh, external(i))
            external_count = external_count + 1
         end if
      end do
   end subroutine

   subroutine capture_before(stem, p, p_ad, u, inflow, x, m, m_ad, y, other, xd, indx, irot)
      character(*), intent(out) :: stem
      type(RotParameterType), intent(in) :: p
      type(AD_ParameterType), intent(in) :: p_ad
      type(RotInputType), target, intent(in) :: u
      type(RotInflowType), intent(in) :: inflow
      type(RotContinuousStateType), intent(in) :: x
      type(RotMiscVarType), target, intent(in) :: m
      type(AD_MiscVarType), target, intent(in) :: m_ad
      type(RotOutputType), target, intent(in) :: y
      type(RotOtherStateType), intent(in) :: other
      type(RotDiscreteStateType), intent(in) :: xd
      integer, intent(in) :: indx, irot
      character(1024) :: directory
      character(32) :: limit_text
      character(8) :: number
      integer :: status, limit
      integer, save :: captures=0
      type(RegFile) :: rf
      type(mesh_ref), allocatable :: refs(:)

      stem = ''
      call get_environment_variable('OFK_CAPTURE_DIR', directory, status=status)
      if (status == 1 .or. len_trim(directory) == 0) return
      call check(status, 'invalid OFK_CAPTURE_DIR')
      call get_environment_variable('OFK_CAPTURE_MAX', limit_text, status=status)
      limit = 20
      if (status == 0) then
         read(limit_text,*,iostat=status) limit
         call check(status, 'invalid OFK_CAPTURE_MAX')
      end if
      if (captures >= limit) return
      captures = captures+1
      write(number,'(i8.8)') captures
      stem = trim(directory)//'/call-'//number

      ! Calc_WriteOutput receives the active rotor as an alias into m_ad.
      if (.not. same_rotor(m_ad%rotors(irot), m)) error stop 'unexpected rotor state association'
      call open_snapshot(trim(stem)//'.in', .true., rf)
      call RegPack(rf, [indx, irot, size(m_ad%rotors)])
      call AD_PackRotParameterType(rf, p)
      call AD_PackParam(rf, p_ad)
      call AD_PackRotInputType(rf, u)
      call AD_PackRotInflowType(rf, inflow)
      call AD_PackRotContinuousStateType(rf, x)
      call AD_PackRotMiscVarType(rf, m)
      call FVW_PackMisc(rf, m_ad%FVW)
      call FVW_PackOutput(rf, m_ad%FVW_y)
      call AD_PackRotOutputType(rf, y)
      call AD_PackRotOtherStateType(rf, other)
      call AD_PackRotDiscreteStateType(rf, xd)
      call mesh_list(u, y, m, refs)
      call pack_graph(rf, refs)
      call finish_snapshot(rf)
   end subroutine

   logical function same_rotor(a, b)
      type(RotMiscVarType), target, intent(in) :: a, b
      type(RotMiscVarType), pointer :: p
      p => a
      same_rotor = associated(p, b)
   end function

   subroutine capture_after(stem, u, y, m, status, message)
      character(*), intent(in) :: stem, message
      type(RotInputType), target, intent(in) :: u
      type(RotOutputType), target, intent(in) :: y
      type(RotMiscVarType), target, intent(in) :: m
      integer, intent(in) :: status
      if (len_trim(stem) /= 0) call write_result(trim(stem)//'.expected', u, y, m, status, message)
   end subroutine

   subroutine load_snapshot(file, p, p_ad, u, inflow, x, m_ad, y, other, xd, indx, irot, external)
      character(*), intent(in) :: file
      type(RotParameterType), intent(out) :: p
      type(AD_ParameterType), intent(out) :: p_ad
      type(RotInputType), target, intent(out) :: u
      type(RotInflowType), intent(out) :: inflow
      type(RotContinuousStateType), intent(out) :: x
      type(AD_MiscVarType), target, intent(out) :: m_ad
      type(RotOutputType), target, intent(out) :: y
      type(RotOtherStateType), intent(out) :: other
      type(RotDiscreteStateType), intent(out) :: xd
      integer, intent(out) :: indx, irot
      type(MeshType), allocatable, target, intent(out) :: external(:)
      type(RegFile) :: rf
      integer :: header(3), internal_count, external_count, remap_count
      type(mesh_ref), allocatable :: refs(:)

      call open_snapshot(file, .false., rf)
      call RegUnpack(rf, header)
      call check(rf%ErrStat, rf%ErrMsg)
      indx = header(1)
      irot = header(2)
      if (irot < 1 .or. irot > header(3)) error stop 'invalid rotor index'
      allocate(m_ad%rotors(header(3)))
      call AD_UnpackRotParameterType(rf, p)
      call AD_UnpackParam(rf, p_ad)
      call AD_UnpackRotInputType(rf, u)
      call AD_UnpackRotInflowType(rf, inflow)
      call AD_UnpackRotContinuousStateType(rf, x)
      call AD_UnpackRotMiscVarType(rf, m_ad%rotors(irot))
      call FVW_UnpackMisc(rf, m_ad%FVW)
      call FVW_UnpackOutput(rf, m_ad%FVW_y)
      call AD_UnpackRotOutputType(rf, y)
      call AD_UnpackRotOtherStateType(rf, other)
      call AD_UnpackRotDiscreteStateType(rf, xd)
      call check(rf%ErrStat, rf%ErrMsg)
      call mesh_list(u, y, m_ad%rotors(irot), refs)
      call unpack_graph(rf, refs, external, internal_count, external_count, remap_count)
      close(rf%Unit)
      if (internal_count + external_count == 0) error stop 'snapshot has no siblings'
      if (.not. m_ad%rotors(irot)%HubLoad%Initialized) error stop 'snapshot has no hub destination'
      print '(a,5(1x,i0))', 'wake/sample/internal-siblings/external-siblings/remap flags:', &
         p_ad%Wake_Mod, indx, internal_count, external_count, remap_count
   end subroutine

   subroutine write_result(file, u, y, m, status, message)
      character(*), intent(in) :: file, message
      type(RotInputType), target, intent(in) :: u
      type(RotOutputType), target, intent(in) :: y
      type(RotMiscVarType), target, intent(in) :: m
      integer, intent(in) :: status
      type(RegFile) :: rf
      type(mesh_ref), allocatable :: refs(:)
      integer :: k

      call open_snapshot(file, .true., rf)
      call RegPack(rf, status)
      call RegPack(rf, message)
      call RegPackAlloc(rf, m%AllOuts)
      call RegPackAlloc(rf, m%Vind_i)
      call MeshPack(rf, m%HubLoad)
      do k=1,size(y%BladeLoad)
         call MeshPack(rf, m%BladeRootLoad(k))
         call NWTC_Library_PackMeshMapType(rf, m%B_L_2_H_P(k))
         call NWTC_Library_PackMeshMapType(rf, m%B_L_2_R_P(k))
      end do
      call AD_PackRotInputType(rf, u)
      call AD_PackRotOutputType(rf, y)
      call mesh_list(u, y, m, refs)
      call pack_graph(rf, refs)
      call finish_snapshot(rf)
   end subroutine
end module

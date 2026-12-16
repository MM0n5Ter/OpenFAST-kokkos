!> Base of the generated type views (notes/types-views.md). Hand-written.
!!
!! Fortran owns every registry type. C++ reads and writes the same memory through a "view":
!! a bind(C) record of addresses and array descriptors that a generated routine fills from a
!! Fortran object. This module holds the array descriptor, the kind check and the one
!! hand-written view, MeshType (ModMesh_Types.f90 is not registry-generated).
!!
!! Compiled into nwtclibs by src/cmake/ofk_overlay.cmake when OPENFAST_KOKKOS=ON.
!! The C++ side is src/modules/kokkos/src/types/ofk_views.hpp; the two layouts must match.
module ofk_views_base
   use iso_c_binding
   use Precision, only: ReKi, DbKi, R8Ki, SiKi, IntKi
   use ModMesh_Types, only: MeshType
   use NWTC_Library_Types, only: OutParmType
   implicit none
   private
   public :: ofk_arr, OFK_MAXRANK, ofk_handle, ofk_views_anchor_base

   integer, parameter :: OFK_MAXRANK = 5

   !> One array (or one character scalar, rank 0). data is null when the field is not allocated,
   !! not associated, empty or (pointer fields only) not contiguous; alloc tells the first two from the others. Elements are elem_bytes apart.
   type, bind(C) :: ofk_arr
      type(c_ptr)             :: data = c_null_ptr
      integer(c_int64_t)      :: elem_bytes = 0
      integer(c_int32_t)      :: rank = 0
      integer(c_int32_t)      :: lb(OFK_MAXRANK) = 1
      integer(c_int32_t)      :: n(OFK_MAXRANK) = 0
      integer(c_int32_t)      :: alloc = 0   !< 1 when the field is allocated or associated (also when it is empty)
   end type ofk_arr

   type, bind(C) :: MeshType_V
      type(c_ptr)   :: initialized = c_null_ptr
      type(c_ptr)   :: committed = c_null_ptr
      type(c_ptr)   :: Nnodes = c_null_ptr
      type(ofk_arr) :: fieldmask
      type(ofk_arr) :: Position
      type(ofk_arr) :: RefOrientation
      type(ofk_arr) :: Force
      type(ofk_arr) :: Moment
      type(ofk_arr) :: Orientation
      type(ofk_arr) :: TranslationDisp
      type(ofk_arr) :: RotationVel
      type(ofk_arr) :: TranslationVel
      type(ofk_arr) :: RotationAcc
      type(ofk_arr) :: TranslationAcc
      type(ofk_arr) :: Scalars
   end type MeshType_V

   type, bind(C) :: OutParmType_V
      type(c_ptr)   :: Indx = c_null_ptr
      type(ofk_arr) :: Name
      type(ofk_arr) :: Units
      type(c_ptr)   :: SignM = c_null_ptr
   end type OutParmType_V

   !> Address of a Fortran object, to pass to C++. The result is valid while the actual argument
   !! exists and is not reallocated. The actual argument need not have the TARGET attribute: every
   !! compiler we build with passes a scalar of derived type by reference.
   interface ofk_handle
      module procedure H_MeshType
      module procedure H_OutParmType
   end interface

contains

   !> Link anchor: does nothing. The generated ofk_views_anchor_<Mod> call it, so that a Fortran reference keeps this
   !! object (whose view routines only C++ calls) in the link.
   subroutine ofk_views_anchor_base()
   end subroutine

   function H_MeshType(x) result(h)
      type(MeshType), intent(in), target :: x
      type(c_ptr) :: h
      h = c_loc(x)
   end function

   function H_OutParmType(x) result(h)
      type(OutParmType), intent(in), target :: x
      type(c_ptr) :: h
      h = c_loc(x)
   end function

   !> View of OutParmType (NWTC_Library_Types.f90): one selected output channel.
   subroutine V_OutParmType(obj, v) bind(C, name='ofk_view_OutParmType')
      type(c_ptr), value :: obj
      type(OutParmType_V), intent(out) :: v
      type(OutParmType), pointer :: p
      call c_f_pointer(obj, p)
      v%Indx = c_loc(p%Indx)
      v%Name%elem_bytes = len(p%Name)
      v%Name%data = c_loc(p%Name(1:1))
      v%Units%elem_bytes = len(p%Units)
      v%Units%data = c_loc(p%Units(1:1))
      v%SignM = c_loc(p%SignM)
   end subroutine V_OutParmType

   !> Bytes of the Fortran kinds, for the C++ side to check its typedefs against.
   subroutine ofk_views_kinds(b_re, b_db, b_r8, b_si, b_int, b_logical, maxrank) bind(C, name='ofk_views_kinds')
      integer(c_int), intent(out) :: b_re, b_db, b_r8, b_si, b_int, b_logical, maxrank
      logical :: l
      b_re = storage_size(1.0_ReKi)/8
      b_db = storage_size(1.0_DbKi)/8
      b_r8 = storage_size(1.0_R8Ki)/8
      b_si = storage_size(1.0_SiKi)/8
      b_int = storage_size(1_IntKi)/8
      b_logical = storage_size(l)/8
      maxrank = OFK_MAXRANK
   end subroutine

   subroutine V_MeshType(obj, v) bind(C, name='ofk_view_MeshType')
      type(c_ptr), value :: obj
      type(MeshType_V), intent(out) :: v
      type(MeshType), pointer :: p
      call c_f_pointer(obj, p)
      v%initialized = c_loc(p%initialized)
      v%committed = c_loc(p%committed)
      v%Nnodes = c_loc(p%Nnodes)
      v%fieldmask%rank = 1
      v%fieldmask%elem_bytes = storage_size(p%fieldmask)/8
      v%fieldmask%alloc = 1
      v%fieldmask%lb(1:1) = lbound(p%fieldmask)
      v%fieldmask%n(1:1) = shape(p%fieldmask)
      v%fieldmask%data = c_loc(p%fieldmask(1))
      v%Position%rank = 2
      v%Position%elem_bytes = storage_size(p%Position)/8
      if (associated(p%Position)) then
         v%Position%alloc = 1
         v%Position%lb(1:2) = lbound(p%Position)
         v%Position%n(1:2) = shape(p%Position)
         if (size(p%Position) > 0 .and. is_contiguous(p%Position)) v%Position%data = c_loc(p%Position(lbound(p%Position,1),lbound(p%Position,2)))
      end if
      v%RefOrientation%rank = 3
      v%RefOrientation%elem_bytes = storage_size(p%RefOrientation)/8
      if (associated(p%RefOrientation)) then
         v%RefOrientation%alloc = 1
         v%RefOrientation%lb(1:3) = lbound(p%RefOrientation)
         v%RefOrientation%n(1:3) = shape(p%RefOrientation)
         if (size(p%RefOrientation) > 0 .and. is_contiguous(p%RefOrientation)) &
            v%RefOrientation%data = c_loc(p%RefOrientation(lbound(p%RefOrientation,1),lbound(p%RefOrientation,2),lbound(p%RefOrientation,3)))
      end if
      v%Force%rank = 2
      v%Force%elem_bytes = storage_size(p%Force)/8
      if (allocated(p%Force)) then
         v%Force%alloc = 1
         v%Force%lb(1:2) = lbound(p%Force)
         v%Force%n(1:2) = shape(p%Force)
         if (size(p%Force) > 0) v%Force%data = c_loc(p%Force(lbound(p%Force,1),lbound(p%Force,2)))
      end if
      v%Moment%rank = 2
      v%Moment%elem_bytes = storage_size(p%Moment)/8
      if (allocated(p%Moment)) then
         v%Moment%alloc = 1
         v%Moment%lb(1:2) = lbound(p%Moment)
         v%Moment%n(1:2) = shape(p%Moment)
         if (size(p%Moment) > 0) v%Moment%data = c_loc(p%Moment(lbound(p%Moment,1),lbound(p%Moment,2)))
      end if
      v%Orientation%rank = 3
      v%Orientation%elem_bytes = storage_size(p%Orientation)/8
      if (allocated(p%Orientation)) then
         v%Orientation%alloc = 1
         v%Orientation%lb(1:3) = lbound(p%Orientation)
         v%Orientation%n(1:3) = shape(p%Orientation)
         if (size(p%Orientation) > 0) v%Orientation%data = c_loc(p%Orientation(lbound(p%Orientation,1),lbound(p%Orientation,2),lbound(p%Orientation,3)))
      end if
      v%TranslationDisp%rank = 2
      v%TranslationDisp%elem_bytes = storage_size(p%TranslationDisp)/8
      if (allocated(p%TranslationDisp)) then
         v%TranslationDisp%alloc = 1
         v%TranslationDisp%lb(1:2) = lbound(p%TranslationDisp)
         v%TranslationDisp%n(1:2) = shape(p%TranslationDisp)
         if (size(p%TranslationDisp) > 0) v%TranslationDisp%data = c_loc(p%TranslationDisp(lbound(p%TranslationDisp,1),lbound(p%TranslationDisp,2)))
      end if
      v%RotationVel%rank = 2
      v%RotationVel%elem_bytes = storage_size(p%RotationVel)/8
      if (allocated(p%RotationVel)) then
         v%RotationVel%alloc = 1
         v%RotationVel%lb(1:2) = lbound(p%RotationVel)
         v%RotationVel%n(1:2) = shape(p%RotationVel)
         if (size(p%RotationVel) > 0) v%RotationVel%data = c_loc(p%RotationVel(lbound(p%RotationVel,1),lbound(p%RotationVel,2)))
      end if
      v%TranslationVel%rank = 2
      v%TranslationVel%elem_bytes = storage_size(p%TranslationVel)/8
      if (allocated(p%TranslationVel)) then
         v%TranslationVel%alloc = 1
         v%TranslationVel%lb(1:2) = lbound(p%TranslationVel)
         v%TranslationVel%n(1:2) = shape(p%TranslationVel)
         if (size(p%TranslationVel) > 0) v%TranslationVel%data = c_loc(p%TranslationVel(lbound(p%TranslationVel,1),lbound(p%TranslationVel,2)))
      end if
      v%RotationAcc%rank = 2
      v%RotationAcc%elem_bytes = storage_size(p%RotationAcc)/8
      if (allocated(p%RotationAcc)) then
         v%RotationAcc%alloc = 1
         v%RotationAcc%lb(1:2) = lbound(p%RotationAcc)
         v%RotationAcc%n(1:2) = shape(p%RotationAcc)
         if (size(p%RotationAcc) > 0) v%RotationAcc%data = c_loc(p%RotationAcc(lbound(p%RotationAcc,1),lbound(p%RotationAcc,2)))
      end if
      v%TranslationAcc%rank = 2
      v%TranslationAcc%elem_bytes = storage_size(p%TranslationAcc)/8
      if (allocated(p%TranslationAcc)) then
         v%TranslationAcc%alloc = 1
         v%TranslationAcc%lb(1:2) = lbound(p%TranslationAcc)
         v%TranslationAcc%n(1:2) = shape(p%TranslationAcc)
         if (size(p%TranslationAcc) > 0) v%TranslationAcc%data = c_loc(p%TranslationAcc(lbound(p%TranslationAcc,1),lbound(p%TranslationAcc,2)))
      end if
      v%Scalars%rank = 2
      v%Scalars%elem_bytes = storage_size(p%Scalars)/8
      if (allocated(p%Scalars)) then
         v%Scalars%alloc = 1
         v%Scalars%lb(1:2) = lbound(p%Scalars)
         v%Scalars%n(1:2) = shape(p%Scalars)
         if (size(p%Scalars) > 0) v%Scalars%data = c_loc(p%Scalars(lbound(p%Scalars,1),lbound(p%Scalars,2)))
      end if
   end subroutine V_MeshType

end module ofk_views_base

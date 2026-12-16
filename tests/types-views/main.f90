!> Round-trip test of the type views (notes/types-views.md). The per-module tests are generated
!! (gen/<Mod>_ViewsTest.{f90,cpp}); the MeshType test below is hand-written like its view.
program ofk_types_views_test
   use iso_c_binding
   use NWTC_Library
   use ofk_views_base
   use BEMT_Types, only: BEMT_ConstraintStateType
   use BEMT_Views, only: ofk_handle
   use AirfoilInfo_ViewsTest
   use UnsteadyAero_ViewsTest
   use AeroAcoustics_ViewsTest
   use BEMT_ViewsTest
   use DBEMT_ViewsTest
   use FVW_ViewsTest
   use AeroDyn_ViewsTest
   use AeroDyn_Inflow_ViewsTest
   use AeroDyn_Driver_ViewsTest
   implicit none
   interface
      function ofk_vt_kinds() bind(C, name='ofk_vt_kinds') result(ok)
         import :: c_int
         integer(c_int) :: ok
      end function
      subroutine ofk_vt_mesh(h, nfail) bind(C, name='ofk_vt_mesh')
         import :: c_ptr, c_int
         type(c_ptr), value :: h
         integer(c_int), intent(inout) :: nfail
      end subroutine
      subroutine ofk_vt_outparm(h, nfail) bind(C, name='ofk_vt_outparm')
         import :: c_ptr, c_int
         type(c_ptr), value :: h
         integer(c_int), intent(inout) :: nfail
      end subroutine
      subroutine ofk_vt_alloc(h, state, nfail) bind(C, name='ofk_vt_alloc')
         import :: c_ptr, c_int
         type(c_ptr), value :: h
         integer(c_int), value :: state
         integer(c_int), intent(inout) :: nfail
      end subroutine
   end interface
   integer :: nfail, ntypes, nfields

   nfail = 0; ntypes = 0; nfields = 0
   if (ofk_vt_kinds() /= 1) then
      nfail = nfail + 1
      write(*,'(a)') 'FAIL: the C++ kinds (ReKi, Logical, ...) do not match this Fortran build'
   end if
   call test_mesh(nfail)
   call test_outparm(nfail)
   call test_alloc(nfail)
   call RunAll_AirfoilInfo(nfail, ntypes, nfields)
   call RunAll_UnsteadyAero(nfail, ntypes, nfields)
   call RunAll_AeroAcoustics(nfail, ntypes, nfields)
   call RunAll_BEMT(nfail, ntypes, nfields)
   call RunAll_DBEMT(nfail, ntypes, nfields)
   call RunAll_FVW(nfail, ntypes, nfields)
   call RunAll_AeroDyn(nfail, ntypes, nfields)
   call RunAll_AeroDyn_Inflow(nfail, ntypes, nfields)
   call RunAll_AeroDyn_Driver(nfail, ntypes, nfields)
   write(*,'(a,i0,a,i0,a,i0,a)') 'types-views: ', ntypes, ' types, ', nfields, ' fields, MeshType; ', nfail, ' failures'
   if (nfail /= 0) then
      write(*,'(a)') 'types-views: FAIL'
      error stop 1
   end if
   write(*,'(a)') 'types-views: PASS'

contains

   !> OutParmType (hand-written view): C++ checks the four fields and overwrites them.
   subroutine test_outparm(nfail)
      integer, intent(inout) :: nfail
      type(OutParmType), target :: op(2)
      integer(c_int) :: nc
      op(1)%Indx = 7;  op(1)%Name = 'RtAeroFxh'; op(1)%Units = '(N)'; op(1)%SignM = -1
      op(2)%Indx = 0;  op(2)%Name = 'x';         op(2)%Units = '';    op(2)%SignM = 1
      nc = 0
      call ofk_vt_outparm(ofk_handle(op(1)), nc)
      nfail = nfail + nc
      if (op(1)%Indx /= 8 .or. op(1)%SignM /= 1 .or. op(1)%Name /= 'B1N1Fx' .or. op(1)%Units /= '(kN)' &
          .or. op(2)%Indx /= 0 .or. op(2)%SignM /= 1 .or. op(2)%Name /= 'x') then
         nfail = nfail + 1
         write(*,'(a)') 'FAIL (Fortran reads what C++ wrote): OutParmType'
      end if
   end subroutine

   !> allocated() of a view is Fortran's: false when not allocated, true when allocated with no elements.
   subroutine test_alloc(nfail)
      integer, intent(inout) :: nfail
      type(BEMT_ConstraintStateType), target :: z
      integer(c_int) :: nc
      nc = 0
      call ofk_vt_alloc(ofk_handle(z), 0_c_int, nc)
      allocate(z%phi(0,3))
      call ofk_vt_alloc(ofk_handle(z), 1_c_int, nc)
      deallocate(z%phi); allocate(z%phi(2,3))
      call ofk_vt_alloc(ofk_handle(z), 2_c_int, nc)
      nfail = nfail + nc
   end subroutine

   subroutine test_mesh(nfail)
      integer, intent(inout) :: nfail
      type(MeshType), target :: m
      integer(IntKi) :: ErrStat, i, j
      character(ErrMsgLen) :: ErrMsg
      integer(c_int) :: nc
      call MeshCreate(BlankMesh=m, IOS=COMPONENT_INPUT, Nnodes=3, ErrStat=ErrStat, ErrMess=ErrMsg, &
                      Force=.true., Moment=.true., Orientation=.true., TranslationDisp=.true.)
      do i = 1, 3
         call MeshPositionNode(m, i, real([i, 2*i, 3*i], ReKi), ErrStat, ErrMsg)
         call MeshConstructElement(m, ELEMENT_POINT, ErrStat, ErrMsg, i)
      end do
      call MeshCommit(m, ErrStat, ErrMsg)
      if (ErrStat >= AbortErrLev) then
         nfail = nfail + 1
         write(*,'(2a)') 'FAIL: mesh setup: ', trim(ErrMsg)
         return
      end if
      do i = 1, 3
         do j = 1, 3
            m%Force(j,i) = 10*i + j
            m%TranslationDisp(j,i) = 20*i + j
            m%Moment(j,i) = 0
         end do
      end do
      nc = 0
      call ofk_vt_mesh(ofk_handle(m), nc)
      nfail = nfail + nc
      do i = 1, 3
         do j = 1, 3
            if (m%Moment(j,i) /= 100*i + j) then
               nfail = nfail + 1
               write(*,'(a)') 'FAIL (Fortran reads what C++ wrote): MeshType%Moment'
            end if
         end do
      end do
      call MeshDestroy(m, ErrStat, ErrMsg)
   end subroutine

end program

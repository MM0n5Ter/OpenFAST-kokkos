program vtk_exception_probe
   use ieee_arithmetic
   use NWTC_Library
   use AeroDyn_Types, only: AD_VTK_BLSurfaceType
   use AeroDyn_IO, only: candidate => AD_SetVTKDefaultBladeParams
   use AeroDyn_IO_ref, only: oracle => AD_SetVTKDefaultBladeParams
   use probe_copy, only: checked => AD_SetVTKDefaultBladeParams, fail_alloc, split_hits
   implicit none
   type(MeshType) :: mesh
   type(AD_VTK_BLSurfaceType) :: a,b
   real(ReKi),target :: p(3,5)
   real(ReKi) :: c(5)
   integer :: sa,sb,n,j,k
   character(ErrMsgLen) :: ta,tb
   character(32) :: arg
   logical :: fa,fb

   call get_command_argument(1,arg)
   sa=0
   sb=0
   ta=''
   tb=''
   c=[2,3,4,5,6]
   p=0
   p(1,:)=[0,10,22,50,100]
   mesh%NNodes=5
   mesh%Position=>p
   select case(arg)
   case('E03')
      fail_alloc=.true.
      call checked(mesh,a,5,1,3,sa,ta,c)
      print *,sa,trim(ta)
      if (allocated(a%AirfoilCoords).or.sa/=ErrID_Fatal.or.index(ta,'2640')==0) error stop 'injection'
   case('witness')
      ! Test-only initialized storage is poisoned in probe_copy before the loops.
      call checked(mesh,a,5,1,3,sa,ta)
      call oracle(mesh,b,5,1,3,sb,tb)
      if (split_hits/=1.or.any(transfer(a%AirfoilCoords,[0])/=transfer(b%AirfoilCoords,[0]))) error stop 'witness'
      print *, 'F equality hits',split_hits,' words overwritten',size(a%AirfoilCoords)
   case('E04')
      p=0
      do n=1,2
         mesh%NNodes=n
         mesh%Position=>p(:,:n)
         do j=0,1
            sa=0
            sb=0
            ta=''
            tb=''
            call ieee_set_flag(ieee_invalid,.false.)
            if (j==1) then
               call oracle(mesh,a,n,1,1,sa,ta,c)
            else
               call oracle(mesh,a,n,1,1,sa,ta)
            end if
            call ieee_get_flag(ieee_invalid,fa)
            call ieee_set_flag(ieee_invalid,.false.)
            if (j==1) then
               call candidate(mesh,b,n,1,1,sb,tb,c)
            else
               call candidate(mesh,b,n,1,1,sb,tb)
            end if
            call ieee_get_flag(ieee_invalid,fb)
            k=count(ieee_is_nan(a%AirfoilCoords))
            print '(a,3i5,2l3)','E04 n/present/NaN/invalid ',n,j,k,fa,fb
            if (sa/=sb.or.ta/=tb.or.(fa.neqv.fb)) error stop 'E04 state'
            if (any(shape(a%AirfoilCoords)/=[2,66,n]).or.any(shape(b%AirfoilCoords)/=[2,66,n])) error stop 'E04 shape'
            if (any(transfer(a%AirfoilCoords,[0])/=transfer(b%AirfoilCoords,[0]))) error stop 'E04 observed payload'
            deallocate(a%AirfoilCoords,b%AirfoilCoords)
         end do
      end do
      call ieee_set_flag(ieee_invalid,.false.)
   case('empty')
      mesh%NNodes=0
      mesh%Position=>p(:,:0)
      call checked(mesh,a,0,1,0,sa,ta)
   case('tip')
      call checked(mesh,a,6,1,3,sa,ta)
   case('root')
      call checked(mesh,a,5,0,3,sa,ta)
   case('cyl')
      call checked(mesh,a,5,1,6,sa,ta)
   case('short')
      call checked(mesh,a,5,1,3,sa,ta,c(:4))
   case default
      error stop 'unknown probe'
   end select
end program

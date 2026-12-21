program l0_tower
   use iso_fortran_env, only: int32, int64
   use ieee_arithmetic, only: ieee_is_finite
   use NWTC_Library, only: ReKi, SiKi, ErrMsgLen
   use AeroDyn_Types, only: AD_InitOutputType, AD_InputType, AD_VTK_RotSurfaceType
   use AeroDyn_IO, only: candidate=>AD_SetVTKSurface
   use AeroDyn_IO_ref, only: oracle=>AD_SetVTKSurface
   implicit none
   integer(int64) :: state
   integer :: seed, i, n, f, total
   open(newunit=f,file='radii.bin',access='stream',form='unformatted',status='new')
   state=1
   total=0
   call check(0,1)
   call check(3,2)
   call check(17,3)
   call check(1001,4)
   call check(51,5)
   do seed=1,7,6
      state=seed
      do i=1,200
         n=3+int(draw()*128)
         call check(n,6)
      end do
   end do
   close(f)
   print *, 'PASS pairs=405 radii=',total
contains
   real(ReKi) function draw()
      state=mod(48271_int64*state,2147483647_int64)
      draw=real(state,ReKi)/2147483647._ReKi
   end function

   subroutine check(count,group)
      integer, intent(in) :: count,group
      type(AD_InitOutputType) :: ia,ib
      type(AD_InputType) :: ua,ub
      type(AD_VTK_RotSurfaceType), allocatable :: a(:),b(:)
      real(ReKi), target :: xyz(3,2*count,2),other(3,2*count,2),before(3,2*count,2)
      real(ReKi) :: x,y,z
      integer :: nr,j,k,m,sa,sb
      character(ErrMsgLen) :: ta,tb
      nr=merge(2,1,group==5)
      allocate(ia%rotors(nr),ua%rotors(nr),ub%rotors(nr))
      xyz=-991
      do j=1,nr
         m=count-3*(j-1)
         allocate(ia%rotors(j)%BladeShape(1),ua%rotors(j)%BladeMotion(1),ub%rotors(j)%BladeMotion(1))
         allocate(ia%rotors(j)%BladeShape(1)%AirfoilCoords(2,4,3))
         ia%rotors(j)%BladeShape(1)%AirfoilCoords=-31.5_SiKi*j
         ua%rotors(j)%TowerMotion%NNodes=m
         ub%rotors(j)%TowerMotion%NNodes=m
         if (m==0) cycle
         do k=1,m
            x=draw()
            y=draw()
            z=draw()
            if (group==4) then
               xyz(:,2*k-1,j)=[150*x-74,200*y-100,100*z+0.25_ReKi*k]
            else
               xyz(:,k,j)=[150*x-74,200*y-100,100*z+0.25_ReKi*k]
            end if
         end do
         if (group==2) then
            xyz(1:3,:,j)=0
            xyz(3,2:3,j)=[87.6_ReKi,175.2_ReKi]
         end if
         if (group==3) xyz(1:3,m,j)=xyz(1:3,1,j)
         if (group==4) then
            ua%rotors(j)%TowerMotion%Position=>xyz(:,1:2*m:2,j)
            ub%rotors(j)%TowerMotion%Position=>other(:,1:2*m:2,j)
         else
            ua%rotors(j)%TowerMotion%Position=>xyz(1:3,1:m,j)
            ub%rotors(j)%TowerMotion%Position=>other(1:3,1:m,j)
         end if
      end do
      ib=ia
      before=xyz
      other=xyz
      call oracle(ia,ua,a,sa,ta)
      call candidate(ib,ub,b,sb,tb)
      if (sa/=0.or.sb/=0.or.ta/=tb.or.ta/='') error stop 'status'
      if (size(a)/=nr.or.size(b)/=nr) error stop 'rotors'
      if (any(before/=xyz).or.any(before/=other)) error stop 'input'
      do j=1,nr
         m=count-3*(j-1)
         if (allocated(ia%rotors(j)%BladeShape(1)%AirfoilCoords).or. &
             allocated(ib%rotors(j)%BladeShape(1)%AirfoilCoords)) error stop 'move'
         if (any(a(j)%BladeShape(1)%AirfoilCoords/=-31.5_SiKi*j).or. &
             any(b(j)%BladeShape(1)%AirfoilCoords/=-31.5_SiKi*j)) error stop 'profile'
         if (allocated(a(j)%TowerRad).neqv.allocated(b(j)%TowerRad)) error stop 'allocation'
         if (.not.allocated(a(j)%TowerRad).and.m==0) cycle
         if (size(a(j)%TowerRad)/=m.or.size(b(j)%TowerRad)/=m) error stop 'extent'
         if (any(.not.ieee_is_finite(a(j)%TowerRad))) error stop 'nonfinite'
         if (group==2) then
            if (any(abs(a(j)%TowerRad-[3._SiKi,1.935_SiKi,0.87_SiKi])>1.e-5_SiKi)) error stop 'taper'
         end if
         do k=1,m
            if (transfer(a(j)%TowerRad(k),0_int32)/=transfer(b(j)%TowerRad(k),0_int32)) then
               print *, 'FAIL group,n,k',group,m,k,a(j)%TowerRad(k),b(j)%TowerRad(k)
               error stop 'radius bits'
            end if
         end do
         write(f) b(j)%TowerRad
         total=total+m
      end do
      if (group==5) then
         a(2)%TowerRad=-17
         b(2)%TowerRad=-17
         call oracle(ia,ua,a,sa,ta)
         call candidate(ib,ub,b,sb,tb)
         if (sa/=0.or.sb/=0.or.ta/=tb.or.any(a(2)%TowerRad/=-17).or.any(b(2)%TowerRad/=-17)) error stop 'cached'
      end if
   end subroutine
end program

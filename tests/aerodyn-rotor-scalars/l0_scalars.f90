program probe
   use iso_fortran_env, only: int64,int8
   use NWTC_Library, only: ReKi,R8Ki
   use AeroDyn_Types, only: RotInputType
   use AeroDyn_IO_ref, only: Calc_Omega, Calc_Chi0
   use AeroDyn_IO, only: speed=>Calc_Omega, skew=>Calc_Chi0
   implicit none
   type(RotInputType) :: u
   real(ReKi), parameter :: tol=50._ReKi*epsilon(1._ReKi)
   real(ReKi) :: v(3),x,a,b
   real(R8Ki) :: theta
   integer(int64) :: state
   integer :: seed,i,j,fail(2),narrowed
   allocate(u%HubMotion%RotationVel(3,1),u%HubMotion%Orientation(3,3,1))
   open(11,file='scalars.bin',status='new',form='unformatted',access='stream')
   fail=0
   narrowed=0
   do seed=1,7,6
      state=seed
      do i=1,10000
         theta=randval()
         u%HubMotion%Orientation(:,:,1)=reshape([cos(theta),-sin(theta),0._R8Ki, &
            sin(theta),cos(theta),0._R8Ki,0._R8Ki,0._R8Ki,1._R8Ki],[3,3])
         do j=1,3
            v(j)=randval()
         end do
         u%HubMotion%RotationVel(:,1)=v
         a=Calc_Omega(u)
         b=speed(u)
         write(11) b
         if (different(a,b)) fail(1)=fail(1)+1
         if (different(a,dot_product(v,real(u%HubMotion%Orientation(1,:,1),ReKi)))) narrowed=narrowed+1
         x=randval()
         select case(i)
         case(1:4)
            v=0
            if (i==2) v(1)=nearest(tol,-1._ReKi)
            if (i==3) v(1)=tol
            if (i==4) v(1)=nearest(tol,1._ReKi)
            x=0
         case(5:9)
            v=[3,4,0]
            x=5*(i-7)
         end select
         a=Calc_Chi0(v,x)
         b=skew(v,x)
         write(11) b
         if (different(a,b)) fail(2)=fail(2)+1
         if (i<=3.and.a/=0) error stop 'inclusive zero'
         if (i==4.and.a<=0) error stop 'above tolerance'
      end do
   end do
   print '(a,3(",",i0))','mismatches_speed_skew_narrowed',fail,narrowed
   if (any(fail/=0)) error stop 'bits'
   if (ReKi/=R8Ki.and.narrowed==0) error stop 'precision control'
   close(11)
contains
   real(R8Ki) function randval()
      state=mod(48271_int64*state,2147483647_int64)
      randval=state*1.e-8_R8Ki-10._R8Ki
   end function
   logical function different(lhs,rhs)
      real(ReKi), intent(in) :: lhs,rhs
      different=any(transfer(lhs,[0_int8])/=transfer(rhs,[0_int8]))
   end function
end program

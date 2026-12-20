program l0_radius
   use iso_fortran_env, only: int8, int64
   use NWTC_Library, only: ReKi, R8Ki
   use AeroDyn_Types, only: RotParameterType, RotInputType
   use AeroDyn_IO, only: candidate=>Calc_MaxRadius
   use AeroDyn_IO_ref, only: oracle=>Calc_MaxRadius
   implicit none
   integer :: f,seed,i,nb,nn,pairs
   integer(int64) :: state
   open(newunit=f,file='radius.bin',access='stream',form='unformatted',status='new')
   state=1
   pairs=0
   call check(0,7,1)
   call check(3,0,1)
   call check(1,1,2)
   call check(3,5,3)
   call check(2,4,4)
   call check(4,1001,5)
   do seed=1,7,6
      state=seed
      do i=1,200
         nb=1+mod(next(),6)
         nn=1+mod(next(),130)
         call check(nb,nn,6)
      end do
   end do
   close(f)
   print *, 'PASS pairs=',pairs
contains
   integer function next()
      state=mod(state*48271_int64,2147483647_int64)
      next=int(state)
   end function

   pure real(ReKi) function through_pure(p,u)
      type(RotParameterType), intent(in) :: p
      type(RotInputType), intent(in) :: u
      through_pure=candidate(p,u)
   end function

   subroutine check(blades,n,group)
      integer, intent(in) :: blades,n,group
      type(RotParameterType) :: p
      type(RotInputType) :: u
      real(ReKi), target :: pos(3,2*n+1,blades),hub(3,1)
      real(ReKi) :: saved(3,2*n+1,blades),a,b,expected
      real(R8Ki) :: theta,phi,c,s,v,w,axes(3,3)
      integer :: j,k,l,stride
      pairs=pairs+1
      p%NumBlades=blades
      p%NumBlNds=n
      allocate(u%HubMotion%Orientation(3,3,1),u%BladeMotion(blades))
      hub(:,1)=[-13,27,5]
      axes=0
      do j=1,3
         axes(j,j)=1
      end do
      expected=0
      if (group==4) then
         axes=reshape([0,0,1,1,0,0,0,1,0],[3,3])
         expected=13
      else if (group==3) then
         expected=5
      else if (group>=5) then
         theta=next()/1.e9_R8Ki
         phi=next()/1.e9_R8Ki
         c=cos(theta)
         s=sin(theta)
         v=cos(phi)
         w=sin(phi)
         axes(1,:)=[c*v,s*v,-w]
         axes(2,:)=[-s,c,0._R8Ki]
         axes(3,:)=[c*w,s*w,v]
      end if
      u%HubMotion%Orientation(:,:,1)=axes
      pos=15000
      stride=merge(2,1,group==5)
      if (n>0.and.blades>0) then
         u%HubMotion%Position=>hub
         do k=1,blades
            u%BladeMotion(k)%NNodes=n
            u%BladeMotion(k)%Position=>pos(:,1:2*n+1:stride,k)
            do j=1,n
               u%BladeMotion(k)%Position(:,j)=hub(:,1)
               if (group>=5) then
                  do l=1,3
                     u%BladeMotion(k)%Position(l,j)=(mod(next(),200001)-100000)/721._ReKi
                  end do
               end if
            end do
         end do
         if (group==2) pos(1,1,1)=900
         if (group==3) pos(:,3,1)=hub(:,1)+[900,3,4]
         if (group==4) pos(:,n,blades)=hub(:,1)+[5,900,12]
      end if
      saved=pos
      a=oracle(p,u)
      b=through_pure(p,u)
      if (group<=4.and.a/=expected) error stop 'geometry'
      if (any(transfer(a,[0_int8])/=transfer(b,[0_int8]))) then
         print *, 'FAIL pair',pairs,a,b
         error stop 'radius bits'
      end if
      if (any(pos/=saved).or.any(hub(:,1)/=[-13,27,5]).or.any(axes/=u%HubMotion%Orientation(:,:,1))) error stop 'input'
      if (group==5.and.candidate(p,u)/=a) error stop 'reuse'
      write(f) b
   end subroutine
end program

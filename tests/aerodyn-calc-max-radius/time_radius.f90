program time_radius
   use iso_fortran_env, only: int64,int8
   use NWTC_Library, only: ReKi
   use AeroDyn_Types, only: RotParameterType,RotInputType
   use AeroDyn_IO, only: candidate=>Calc_MaxRadius
   use AeroDyn_IO_ref, only: oracle=>Calc_MaxRadius
   implicit none
   integer, parameter :: sizes(5)=[3,17,51,101,1001]
   integer :: j
   integer(int64) :: rate
   call system_clock(count_rate=rate)
   if (rate<=0) error stop 'clock'
   print '(a)', 'nodes,batch,calls,pin_ns,on_ns'
   do j=1,size(sizes)
      call measure(sizes(j))
   end do
contains
   subroutine measure(n)
      integer, intent(in) :: n
      type(RotParameterType) :: p
      type(RotInputType) :: u
      real(ReKi), target :: xyz(3,n,3),hub(3,1)
      integer :: k,i,batch,turn,side,reps
      integer(int64) :: start,finish
      real(8) :: ns(0:1),sums(0:1)
      p%NumBlades=3
      p%NumBlNds=n
      allocate(u%HubMotion%Orientation(3,3,1),u%BladeMotion(3))
      u%HubMotion%Orientation=0
      hub=0
      u%HubMotion%Position=>hub
      do k=1,3
         u%HubMotion%Orientation(k,k,1)=1
         u%BladeMotion(k)%Position=>xyz(:,:,k)
         u%BladeMotion(k)%NNodes=n
         do i=1,n
            xyz(:,i,k)=[0.125_ReKi*i,0.05_ReKi*k,100._ReKi*(i-1)/(n-1)]
         end do
      end do
      reps=max(2000,2000000/n)
      do batch=0,10
         sums=0
         do turn=0,1
            side=mod(batch+turn,2)
            call system_clock(start)
            do i=1,reps
               hub(3,1)=mod(i,17)*0.001_ReKi
               if (side==0) then
                  sums(0)=sums(0)+oracle(p,u)
               else
                  sums(1)=sums(1)+candidate(p,u)
               end if
            end do
            call system_clock(finish)
            if (finish<=start) error stop 'clock resolution'
            ns(side)=1.d9*(finish-start)/rate/reps
         end do
         if (sums(0)<=0.or.any(transfer(sums(0),[0_int8])/=transfer(sums(1),[0_int8]))) error stop 'sum bits'
         if (batch>0) print '(i0,2(",",i0),2(",",f0.3))',n,batch,reps,ns
      end do
   end subroutine
end program

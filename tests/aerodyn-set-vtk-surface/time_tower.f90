program time_tower
   use iso_fortran_env, only: int32, int64
   use NWTC_Library, only: ReKi, SiKi, ErrMsgLen
   use AeroDyn_Types, only: AD_InitOutputType, AD_InputType, AD_VTK_RotSurfaceType
   use AeroDyn_IO, only: candidate=>AD_SetVTKSurface
   use AeroDyn_IO_ref, only: oracle=>AD_SetVTKSurface
   implicit none
   integer, parameter :: sizes(5)=[3,13,51,101,1001]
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
      type(AD_InitOutputType) :: init
      type(AD_InputType) :: u
      type(AD_VTK_RotSurfaceType), allocatable :: surface(:)
      real(ReKi), target :: xyz(3,n)
      real(SiKi) :: expected(n)
      integer :: k,batch,turn,side,f,count,stat,reps
      integer(int64) :: start,finish
      character(ErrMsgLen) :: msg
      real(8) :: ns(0:1)
      allocate(init%rotors(1),u%rotors(1))
      allocate(init%rotors(1)%BladeShape(0),u%rotors(1)%BladeMotion(0))
      u%rotors(1)%TowerMotion%NNodes=n
      u%rotors(1)%TowerMotion%Position=>xyz
      if (n==13) then
         open(newunit=f,file='tower.bin',status='old',access='stream',form='unformatted')
         read(f) count
         if (count/=n) error stop 'wrong MHK tower'
         read(f) xyz,expected
         close(f)
      else
         do k=1,n
            xyz(:,k)=[0.03_ReKi*k,0.015_ReKi*k,100._ReKi*(k-1)/(n-2)]
         end do
         call oracle(init,u,surface,stat,msg)
         if (stat/=0) error stop 'oracle'
         expected=surface(1)%TowerRad
         deallocate(surface)
      end if
      reps=max(5000,2000000/(n+50))
      do batch=0,10
         do turn=0,1
            side=mod(batch+turn,2)
            call system_clock(start)
            do k=1,reps
               if (side==0) then
                  call oracle(init,u,surface,stat,msg)
               else
                  call candidate(init,u,surface,stat,msg)
               end if
               if (stat/=0) error stop 'surface setup'
               if (k<reps) deallocate(surface)
            end do
            call system_clock(finish)
            if (finish<=start) error stop 'clock resolution'
            if (any(transfer(surface(1)%TowerRad,[0_int32])/=transfer(expected,[0_int32]))) error stop 'tower bits'
            deallocate(surface)
            ns(side)=1.d9*(finish-start)/rate/reps
         end do
         if (batch>0) print '(i0,2(",",i0),2(",",f0.3))', n,batch,reps,ns
      end do
   end subroutine
end program

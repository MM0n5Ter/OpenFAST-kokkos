program time_blade
   use iso_fortran_env, only: int64
   use NWTC_Library, only: NWTC_Init, ErrMsgLen
   use AeroDyn_Types, only: AD_BladePropsType, APM_LiftingLine
   use AeroDyn_IO, only: candidate=>ReadBladeInputs
   use AeroDyn_IO_ref, only: oracle=>ReadBladeInputs
   implicit none
   integer(int64) :: rate,start,finish
   integer, parameter :: reps=100
   integer :: batch,turn,side,k,stat
   character(ErrMsgLen) :: msg
   logical :: flag
   real(8) :: ns(0:1)
   call NWTC_Init(EchoLibVer=.false.)
   call system_clock(count_rate=rate)
   print '(a)', 'nodes,batch,calls,pin_ns,on_ns'
   do batch=0,10
      do turn=0,1
         side=mod(batch+turn,2)
         call system_clock(start)
         do k=1,reps
            block
               type(AD_BladePropsType) :: b
               flag=.false.
               if (side==0) then
                  call oracle('blade.dat',b,APM_LiftingLine,-1,flag,stat,msg)
               else
                  call candidate('blade.dat',b,APM_LiftingLine,-1,flag,stat,msg)
               end if
               if (stat/=0.or..not.flag.or.b%NumBlNds/=51) error stop 'invalid read'
            end block
         end do
         call system_clock(finish)
         if (finish<=start.or.rate<=0) error stop 'timer'
         ns(side)=1.d9*(finish-start)/rate/reps
      end do
      if (batch>0) print '(i0,2(",",i0),2(",",f0.3))',51,batch,reps,ns
   end do
end program

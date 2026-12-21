program time_selection
   use iso_fortran_env, only: int64
   use NWTC_Library
   use AeroDyn_Types
   use AeroDyn_AllBldNdOuts_IO, only: candidate=>AllBldNdOuts_SetParameters
   use AeroDyn_AllBldNdOuts_IO_ref, only: reference=>AllBldNdOuts_SetParameters
   implicit none
   type(AD_InputFile) :: data
   type(RotParameterType) :: p
   type(AD_ParameterType) :: ad
   integer :: stream,ua,n,batch,pass,i,stat
   integer, parameter :: reps=50000
   integer(int64) :: start,finish,rate
   character(ErrMsgLen) :: msg
   logical :: port
   real(8) :: ns(0:1)
   open(newunit=stream,file='input.bin',access='stream',form='unformatted',status='old')
   read(stream) p%NumBlades,p%NumBlNds,p%MHK,ad%Wake_Mod,ua,data%BldNd_BladesOut,n,data%BldNd_BlOutNd_Str
   ad%UA_Flag=ua==1
   data%BldNd_NumOuts=n
   allocate(data%BldNd_OutList(n))
   read(stream) data%BldNd_OutList
   close(stream)
   call system_clock(count_rate=rate)
   if (rate<=0.or.n/=12) error stop 'unexpected fixture or timer'
   print '(a)','batch,pin_ns,on_ns'
   do batch=0,10
      do pass=0,1
         port=mod(batch+pass,2)==1
         call system_clock(start)
         do i=1,reps
            if (port) then
               call candidate(data,p,ad,stat,msg)
            else
               call reference(data,p,ad,stat,msg)
            end if
            if (stat/=0.or.p%BldNd_TotNumOuts/=24) error stop 'setup failed'
            deallocate(p%BldNd_OutParam,p%BldNd_BlOutNd)
         end do
         call system_clock(finish)
         if (finish<=start) error stop 'invalid elapsed time'
         ns(merge(1,0,port))=1.d9*(finish-start)/rate/reps
      end do
      if (batch>0) print '(i0,2(",",f0.3))',batch,ns
   end do
end program

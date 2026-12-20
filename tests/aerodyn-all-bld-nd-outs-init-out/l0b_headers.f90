program replay_headers
   use iso_fortran_env, only: int64
   use NWTC_Library
   use AeroDyn_Types
   use AeroDyn_AllBldNdOuts_IO, only: trial=>AllBldNdOuts_InitOut
   use AeroDyn_AllBldNdOuts_IO_ref, only: pin=>AllBldNdOuts_InitOut
   implicit none
   type(RotParameterType) :: p
   type(RotInitOutputType) :: init
   type(RotInputFile) :: data
   integer :: stream,i,nb,nn,nc,offset,n,stat,want_stat,batch,pass,reps,j
   integer(int64) :: t0,t1,rate
   character(ErrMsgLen) :: msg,want_msg
   character(ChanLen), allocatable :: names(:),units(:)
   character(1024) :: file
   logical :: on
   real(8) :: times(0:1)

   call get_command_argument(1,file)
   open(newunit=stream,file=trim(file),access='stream',form='unformatted',status='old')
   read(stream) nb,nn,nc,p%NumBlNds,p%NumBlades,p%NumOuts,p%AA%NumOuts
   offset=p%NumOuts+p%AA%NumOuts
   n=offset+nb*nn*nc
   if (min(nb,nn,nc)<1.or.offset<0) error stop 'empty capture'
   p%BldNd_BladesOut=nb
   p%BldNd_NumNodesOut=nn
   p%BldNd_NumOuts=nc
   p%BldNd_TotNumOuts=n-offset
   allocate(p%BldNd_BlOutNd(nn),p%BldNd_OutParam(nc))
   allocate(init%WriteOutputHdr(n),init%WriteOutputUnt(n),names(n),units(n))
   read(stream) p%BldNd_BlOutNd
   do i=1,nc
      associate(c=>p%BldNd_OutParam(i))
         read(stream) c%Name,c%Units,c%Indx,c%SignM
      end associate
   enddo
   read(stream) init%WriteOutputHdr(:offset),init%WriteOutputUnt(:offset)
   read(stream) want_stat,want_msg,names,units
   close(stream)
   if (want_stat/=0.or.all(names(offset+1:)==' ')) error stop 'invalid capture'
   call system_clock(count_rate=rate)
   if (rate<=0) error stop 'timer'
   reps=max(1,200000/(n-offset))
   print '(a)','batch,ordinary_and_aa,slots,reps,pin_ns,on_ns'
   do batch=0,10
      do pass=0,1
         on=mod(batch+pass,2)==1
         init%WriteOutputHdr(offset+1:)='guard'
         init%WriteOutputUnt(offset+1:)='guard'
         call system_clock(t0)
         do j=1,merge(1,reps,batch==0)
            if (on) then
               call trial(init,p,data,stat,msg)
            else
               call pin(init,p,data,stat,msg)
            endif
            if (stat/=want_stat) error stop 'status'
         enddo
         call system_clock(t1)
         if (msg/=want_msg.or.any(names/=init%WriteOutputHdr).or.any(units/=init%WriteOutputUnt)) error stop 'replay'
         if (batch>0.and.t1<=t0) error stop 'timer resolution'
         times(merge(1,0,on))=1.d9*(t1-t0)/rate/reps
      enddo
      if (batch>0) print '(4(i0,","),f0.3,",",f0.3)',batch,offset,n-offset,reps,times
   enddo
end program

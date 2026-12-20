program l0_nodes
   use NWTC_Library
   use AeroDyn_Types
   use AeroDyn_AllBldNdOuts_IO, only: trial=>AllBldNdOuts_SetParameters
   use AeroDyn_AllBldNdOuts_IO_ref, only: pin=>AllBldNdOuts_SetParameters
   implicit none
   type(RotParameterType) :: a,b
   integer :: input,output,count,k,n,blades,channels,width,occupied,sa,sb,used
   character(1024) :: spec
   character(ErrMsgLen) :: ma,mb

   open(newunit=input,file='cases.bin',access='stream',form='unformatted',status='old')
   open(newunit=output,file='nodes.bin',access='stream',form='unformatted',status='new')
   read(input) count
   do k=1,count
      read(input) n,blades,channels,width,occupied,spec
      call exercise(.true.,a,sa,ma(:width))
      call exercise(.false.,b,sb,mb(:width))
      call check(sa==sb.and.ma(:width)==mb(:width),'diagnostic')
      used=b%BldNd_NumNodesOut
      call check(a%BldNd_NumNodesOut==used.and.a%BldNd_NumOuts==b%BldNd_NumOuts.and. &
           a%BldNd_BladesOut==b%BldNd_BladesOut.and.a%BldNd_TotNumOuts==b%BldNd_TotNumOuts,'counts')
      write(output) sb,mb(:width),b%BldNd_BladesOut,used,b%BldNd_NumOuts,b%BldNd_TotNumOuts
      if (used>0) then
         call check(used<=n.and.occupied==0,'extent')
         call check(all(a%BldNd_BlOutNd(:used)==b%BldNd_BlOutNd(:used)),'nodes')
         write(output) b%BldNd_BlOutNd(:used)
      end if
      call check(allocated(a%BldNd_OutParam).eqv.allocated(b%BldNd_OutParam),'channel allocation')
      if (allocated(b%BldNd_OutParam)) then
         call check(size(a%BldNd_OutParam)==1.and.size(b%BldNd_OutParam)==1,'channel extent')
         associate(x=>a%BldNd_OutParam(1),y=>b%BldNd_OutParam(1))
            call check(x%Name==y%Name.and.x%Units==y%Units.and.x%Indx==y%Indx.and.x%SignM==y%SignM,'channel')
            write(output) y%Indx,y%SignM,y%Name,y%Units
         end associate
      endif
   enddo
   close(input)
   close(output)
   print '(a,i0)','PASS nodes=',count
contains
   subroutine check(ok,label)
      logical, intent(in) :: ok
      character(*), intent(in) :: label
      if (.not.ok) then
         print '(a,i0,2a)','FAIL pair=',k,' field=',label
         error stop 'node mismatch'
      endif
   end subroutine
   subroutine exercise(reference,p,stat,msg)
      logical, intent(in) :: reference
      type(RotParameterType), intent(out) :: p
      integer(IntKi), intent(out) :: stat
      character(*), intent(out) :: msg
      type(AD_ParameterType) :: ad
      type(AD_InputFile) :: data
      p%NumBlades=3
      p%NumBlNds=n
      p%BldNd_NumOuts=77
      p%BldNd_TotNumOuts=88
      ad%Wake_Mod=1
      data%BldNd_BladesOut=blades
      data%BldNd_NumOuts=channels
      data%BldNd_BlOutNd_Str=spec
      allocate(data%BldNd_OutList(2))
      data%BldNd_OutList(1)='VUndxi'
      data%BldNd_OutList(2)='BAD-TAIL'
      if (occupied/=0) then
         allocate(p%BldNd_BlOutNd(-1:2))
         p%BldNd_BlOutNd=101
      endif
      if (reference) then
         call pin(data,p,ad,stat,msg)
      else
         call trial(data,p,ad,stat,msg)
      endif
      call check(allocated(p%BldNd_BlOutNd),'node allocation')
      if (occupied/=0) then
         call check(lbound(p%BldNd_BlOutNd,1)==-1.and.size(p%BldNd_BlOutNd)==4.and.all(p%BldNd_BlOutNd==101),'retained')
      else
         call check(lbound(p%BldNd_BlOutNd,1)==1.and.size(p%BldNd_BlOutNd)==n,'bounds')
      endif
      call check(p%NumBlades==3.and.p%NumBlNds==n.and.ad%Wake_Mod==1,'parameters')
      call check(data%BldNd_BladesOut==blades.and.data%BldNd_NumOuts==channels.and.data%BldNd_BlOutNd_Str==spec.and. &
           data%BldNd_OutList(1)=='VUndxi'.and.data%BldNd_OutList(2)=='BAD-TAIL','input')
   end subroutine
end program

! GNU stream harness for the public initialization routine.
program l0_headers
   use NWTC_Library
   use AeroDyn_Types
   use AeroDyn_AllBldNdOuts_IO, only: trial=>AllBldNdOuts_InitOut
   use AeroDyn_AllBldNdOuts_IO_ref, only: pin=>AllBldNdOuts_InitOut
   implicit none
   integer :: input,output,count,k,nb,nn,nc,nall,regular,acoustic,width,lo,tail,last,i,sa,sb
   integer, allocatable :: nodes(:)
   type(OutParmType), allocatable :: channels(:)
   type(RotInitOutputType) :: a,b
   character(ErrMsgLen) :: ma,mb

   open(newunit=input,file='cases.bin',access='stream',form='unformatted',status='old')
   open(newunit=output,file='headers.bin',access='stream',form='unformatted',status='new')
   read(input) count
   do k=1,count
      read(input) nb,nn,nc,nall,regular,acoustic,width,lo,tail
      allocate(nodes(nn),channels(nc))
      read(input) nodes
      do i=1,nc
         read(input) channels(i)%Name,channels(i)%Units,channels(i)%Indx,channels(i)%SignM
      end do
      last=regular+acoustic+nb*nn*nc+tail
      call exercise(.true.,a,sa,ma(:width))
      call exercise(.false.,b,sb,mb(:width))
      call check(sa==sb.and.ma(:width)==mb(:width),'diagnostic')
      write(output) sa,ma(:width)
      if (last>0) then
         call check(all(a%WriteOutputHdr==b%WriteOutputHdr),'header')
         call check(all(a%WriteOutputUnt==b%WriteOutputUnt),'units')
         write(output) b%WriteOutputHdr,b%WriteOutputUnt
      endif
      deallocate(nodes,channels)
   enddo
   close(input)
   close(output)
   print '(a,i0)','PASS headers=',count
contains
   subroutine check(condition,field)
      logical, intent(in) :: condition
      character(*), intent(in) :: field
      if (.not.condition) then
         print '(a,i0,2a)','FAIL pair=',k,' field=',field
         error stop 'header mismatch'
      endif
   end subroutine

   subroutine exercise(reference,init,stat,msg)
      logical, intent(in) :: reference
      type(RotInitOutputType), intent(out) :: init
      integer(IntKi), intent(out) :: stat
      character(*), intent(out) :: msg
      type(RotParameterType) :: p
      type(RotInputFile) :: data
      p%NumBlades=nb
      p%NumBlNds=nall
      p%NumOuts=regular
      p%AA%NumOuts=acoustic
      p%BldNd_BladesOut=nb
      p%BldNd_NumNodesOut=nn
      p%BldNd_NumOuts=nc
      p%BldNd_TotNumOuts=nb*nn*nc
      if (p%BldNd_TotNumOuts>0) then
         allocate(p%BldNd_BlOutNd(nn+2),p%BldNd_OutParam(nc))
         p%BldNd_BlOutNd(:nn)=nodes
         p%BldNd_BlOutNd(nn+1:)=-777
         p%BldNd_OutParam=channels
      endif
      if (last>0) then
         allocate(init%WriteOutputHdr(lo:last),init%WriteOutputUnt(lo:last))
         init%WriteOutputHdr='guard-name'
         init%WriteOutputUnt='guard-unit'
      endif
      if (reference) then
         call pin(init,p,data,stat,msg)
      else
         call trial(init,p,data,stat,msg)
      endif
      call check(allocated(init%WriteOutputHdr).eqv.(last>0),'header allocation')
      call check(allocated(init%WriteOutputUnt).eqv.(last>0),'unit allocation')
      if (last>0) then
         call check(lbound(init%WriteOutputHdr,1)==lo.and.ubound(init%WriteOutputHdr,1)==last,'header bounds')
         call check(lbound(init%WriteOutputUnt,1)==lo.and.ubound(init%WriteOutputUnt,1)==last,'unit bounds')
      endif
      call check(p%BldNd_TotNumOuts==nb*nn*nc.and.p%NumOuts==regular.and.p%AA%NumOuts==acoustic,'counts')
      if (nb*nn*nc>0) then
         call check(all(p%BldNd_BlOutNd(:nn)==nodes).and.all(p%BldNd_BlOutNd(nn+1:)==-777),'nodes')
         call check(all(p%BldNd_OutParam%Name==channels%Name).and.all(p%BldNd_OutParam%Units==channels%Units),'channel text')
         call check(all(p%BldNd_OutParam%Indx==channels%Indx).and.all(p%BldNd_OutParam%SignM==channels%SignM),'channel indices')
      endif
   end subroutine
end program

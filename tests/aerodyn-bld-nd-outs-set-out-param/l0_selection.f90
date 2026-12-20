! GNU differential test. Only STRIDE builds expose the private helper in test copies.
program l0_selection
   use NWTC_Library
   use AeroDyn_Types
   use AeroDyn_AllBldNdOuts_IO, only: setup=>AllBldNdOuts_SetParameters, headers=>AllBldNdOuts_InitOut, &
      writer=>Calc_WriteAllBldNdOutput
   use AeroDyn_AllBldNdOuts_IO_ref, only: ref=>AllBldNdOuts_SetParameters, refhdr=>AllBldNdOuts_InitOut, &
      refwriter=>Calc_WriteAllBldNdOutput
#ifdef STRIDE
   use AeroDyn_AllBldNdOuts_IO, only: lookup=>BldNdOuts_SetOutParam
   use AeroDyn_AllBldNdOuts_IO_ref, only: reflookup=>BldNdOuts_SetOutParam
#endif
   implicit none
   integer :: input, dump, count, k, n, blades, wake, mhk, ua, width, probe
   character(1024) :: nodes
   character(ChanLen), allocatable :: names(:)
   type(RotParameterType) :: a,b
   type(AD_ParameterType) :: pa,pb
   integer(IntKi) :: sa,sb
   character(ErrMsgLen) :: ma,mb

   open(newunit=input,file='cases.bin',access='stream',form='unformatted',status='old')
   open(newunit=dump,file='pairs.bin',access='stream',form='unformatted',status='new')
   read(input) count
   do k=1,count
      read(input) n,blades,wake,mhk,ua,width,probe,nodes
      allocate(names(n+2))
      read(input) names
      call exercise(.true.,a,pa,sa,ma(:width))
      call exercise(.false.,b,pb,sb,mb(:width))
      call compare()
      if (probe==3) then
         call downstream(.true.,a,pa)
         call downstream(.false.,b,pb)
      endif
      deallocate(names)
   enddo
   close(input)
   close(dump)
   print '(a,i0)','PASS pairs=',count
contains
   subroutine require(ok,field)
      logical, intent(in) :: ok
      character(*), intent(in) :: field
      if (.not.ok) then
         print '(a,i0,2a)','FAIL pair=',k,' field=',field
         error stop 'selection mismatch'
      endif
   end subroutine

   subroutine exercise(oracle,p,ad,stat,msg)
      logical, intent(in) :: oracle
      type(RotParameterType), intent(out) :: p
      type(AD_ParameterType), intent(out) :: ad
      integer(IntKi), intent(out) :: stat
      character(*), intent(out) :: msg
      type(AD_InputFile) :: data
#ifdef STRIDE
      character(ChanLen) :: storage(2*n+3), saved(2*n+3)
#endif
      p%NumBlades=2
      p%NumBlNds=5
      p%NumOuts=3
      p%AA%NumOuts=2
      p%MHK=merge(MHK_FixedBottom,MHK_None,mhk==1)
      ad%Wake_Mod=wake
      ad%UA_Flag=ua==1
      data%BldNd_NumOuts=n
      data%BldNd_BladesOut=blades
      data%BldNd_BlOutNd_Str=nodes
      allocate(data%BldNd_OutList(-1:n))
      data%BldNd_OutList=names
      if (probe==1) then
         allocate(p%BldNd_OutParam(-1:0))
         p%BldNd_OutParam=OutParmType(777,'keep','units',-1)
      else if (probe==2) then
         allocate(p%BldNd_BlOutNd(-2:1))
         p%BldNd_BlOutNd=909
      endif
#ifdef STRIDE
      p%BldNd_NumOuts=n
      storage='guard'
      storage(2:2*n:2)=names(:n)
      saved=storage
      if (oracle) then
         call reflookup(storage(2:2*n:2),p,ad,stat,msg)
      else
         call lookup(storage(2:2*n:2),p,ad,stat,msg)
      endif
      call require(all(storage==saved),'stride guards')
#else
      if (oracle) then
         call ref(data,p,ad,stat,msg)
      else
         call setup(data,p,ad,stat,msg)
      endif
#endif
      call require(all(data%BldNd_OutList==names).and.lbound(data%BldNd_OutList,1)==-1,'request guard')
      call require(data%BldNd_BlOutNd_Str==nodes.and.data%BldNd_NumOuts==n.and.data%BldNd_BladesOut==blades,'input')
      call require(p%NumBlades==2.and.p%NumBlNds==5.and.p%NumOuts==3.and.p%AA%NumOuts==2,'rotor')
      call require(ad%Wake_Mod==wake.and.(ad%UA_Flag.eqv.(ua==1)),'wake')
      call require(p%MHK==merge(MHK_FixedBottom,MHK_None,mhk==1),'MHK')
   end subroutine

   subroutine compare()
      integer :: i,nn
      call require(sa==sb,'status')
      call require(ma(:width)==mb(:width),'message')
      call require(a%BldNd_NumOuts==b%BldNd_NumOuts.and.a%BldNd_BladesOut==b%BldNd_BladesOut.and. &
         a%BldNd_NumNodesOut==b%BldNd_NumNodesOut.and.a%BldNd_TotNumOuts==b%BldNd_TotNumOuts,'counts')
      nn=a%BldNd_NumNodesOut
      write(dump) sa,ma(:width),a%BldNd_BladesOut,a%BldNd_NumOuts,nn,a%BldNd_TotNumOuts
#ifndef STRIDE
      call require(allocated(a%BldNd_BlOutNd).and.allocated(b%BldNd_BlOutNd),'node allocation')
      if (probe==2) then
         call require(lbound(a%BldNd_BlOutNd,1)==-2.and.lbound(b%BldNd_BlOutNd,1)==-2.and. &
            size(a%BldNd_BlOutNd)==4.and.size(b%BldNd_BlOutNd)==4,'retained bounds')
         call require(all(a%BldNd_BlOutNd==909).and.all(b%BldNd_BlOutNd==909),'retained nodes')
      else
         call require(lbound(a%BldNd_BlOutNd,1)==1.and.lbound(b%BldNd_BlOutNd,1)==1.and. &
            size(a%BldNd_BlOutNd)==5.and.size(b%BldNd_BlOutNd)==5,'node bounds')
         if (nn>0) then
            call require(all(a%BldNd_BlOutNd(:nn)==b%BldNd_BlOutNd(:nn)),'used nodes')
            write(dump) a%BldNd_BlOutNd(:nn)
         endif
      endif
#endif
      call require(allocated(a%BldNd_OutParam).eqv.allocated(b%BldNd_OutParam),'allocation')
      if (.not.allocated(a%BldNd_OutParam)) then
         write(dump) 0
         return
      endif
      call require(lbound(a%BldNd_OutParam,1)==merge(-1,1,probe==1).and. &
         lbound(b%BldNd_OutParam,1)==lbound(a%BldNd_OutParam,1),'parameter bounds')
      call require(size(a%BldNd_OutParam)==merge(2,n,probe==1).and.size(b%BldNd_OutParam)==size(a%BldNd_OutParam),'extent')
      write(dump) size(a%BldNd_OutParam)
      do i=lbound(a%BldNd_OutParam,1),ubound(a%BldNd_OutParam,1)
         associate(x=>a%BldNd_OutParam(i),y=>b%BldNd_OutParam(i))
            call require(x%Name==y%Name,'name')
            call require(x%Indx==y%Indx,'index')
            call require(x%SignM==y%SignM,'sign')
            call require(x%Units==y%Units,'units')
            write(dump) x%Name,x%Indx,x%Units,x%SignM
         end associate
      enddo
   end subroutine

   subroutine downstream(oracle,p,ad)
      logical, intent(in) :: oracle
      type(RotParameterType), intent(in) :: p
      type(AD_ParameterType), intent(in) :: ad
      type(RotInitOutputType) :: init
      type(RotInputFile) :: data
      type(RotInputType) :: u
      type(RotMiscVarType) :: m
      type(AD_MiscVarType) :: mad
      type(RotContinuousStateType) :: x
      type(RotOutputType) :: y
      type(RotOtherStateType) :: other
      type(RotInflowType) :: flow
      integer :: i,j,blade,node,channel,stat
      character(ErrMsgLen) :: msg
      character(ChanLen) :: label
      real(ReKi) :: expected
      allocate(init%WriteOutputHdr(19),init%WriteOutputUnt(19),y%WriteOutput(19))
      init%WriteOutputHdr='guard'
      init%WriteOutputUnt='guard'
      y%WriteOutput=-777
      if (oracle) then
         call refhdr(init,p,data,stat,msg)
      else
         call headers(init,p,data,stat,msg)
      endif
      call require(stat==0.and.msg=='','header status')
      allocate(u%HubMotion%Orientation(3,3,1),flow%Blade(2),m%R_li(3,3,5,2),m%orientationAnnulus(3,3,5,2))
      u%HubMotion%Orientation=0
      do i=1,3
         u%HubMotion%Orientation(i,i,1)=1
      enddo
      do blade=1,2
         allocate(flow%Blade(blade)%InflowVel(3,5))
         do j=1,5
            flow%Blade(blade)%InflowVel(:,j)=100*blade+j
         enddo
      enddo
      if (oracle) then
         call refwriter(p,ad,u,m,mad,x,y,other,flow,1,1,stat,msg)
      else
         call writer(p,ad,u,m,mad,x,y,other,flow,1,1,stat,msg)
      endif
      call require(stat==0.and.msg=='','writer status')
      do i=1,19
         if (i<=5.or.i>17) then
            call require(init%WriteOutputHdr(i)=='guard'.and.init%WriteOutputUnt(i)=='guard'.and.y%WriteOutput(i)==-777,'guards')
         else
            channel=1+(i-6)/6
            blade=1+mod((i-6)/3,2)
            node=p%BldNd_BlOutNd(1+mod(i-6,3))
            write(label,'("AB",i1,"N",i3.3,a)') blade,node,trim(names(channel))
            expected=merge(100*blade+node,0,channel==1)
            call require(init%WriteOutputHdr(i)==label.and.init%WriteOutputUnt(i)==p%BldNd_OutParam(channel)%Units,'header')
            call require(y%WriteOutput(i)==expected,'writer payload')
         endif
      enddo
   end subroutine
end program

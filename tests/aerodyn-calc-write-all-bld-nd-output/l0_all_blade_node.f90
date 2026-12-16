program l0_all_blade_node
   use, intrinsic :: iso_fortran_env, only: int8
   use NWTC_Library
   use AeroDyn_Types
   use ModReg, only: RegFile, InitRegFile
   use FVW_Types, only: FVW_PackMisc
   use AeroDyn_AllBldNdOuts_IO, only: candidate => Calc_WriteAllBldNdOutput, setup => AllBldNdOuts_SetParameters, &
      headers => AllBldNdOuts_InitOut, BldNd_MaxOutPts
   use AeroDyn_AllBldNdOuts_IO_ref, only: oracle => Calc_WriteAllBldNdOutput, reference_setup => AllBldNdOuts_SetParameters, &
      reference_headers => AllBldNdOuts_InitOut
   implicit none

   include 'channel_inventory.inc'
   integer, parameter :: nodes=5
   real(R8Ki), parameter :: turn(3,3)=reshape([0.0_R8Ki,0.0_R8Ki,-1.0_R8Ki, &
      0.0_R8Ki,1.0_R8Ki,0.0_R8Ki,1.0_R8Ki,0.0_R8Ki,0.0_R8Ki],[3,3])
   real(R8Ki), parameter :: identity(3,3)=reshape([1.0_R8Ki,0.0_R8Ki,0.0_R8Ki, &
      0.0_R8Ki,1.0_R8Ki,0.0_R8Ki,0.0_R8Ki,0.0_R8Ki,1.0_R8Ki],[3,3])
   character(40) :: test_name, mode
   integer :: test_calls=0, total=0
   logical :: seen(BldNd_MaxOutPts)=.false.
   type options
      integer :: wake=WakeMod_BEMT, blades=3, requested=2, sample=1, rotor=1, spare=3
      logical :: ua=.true., states=.true., mhk=.true., clearance=.true.
      real(ReKi) :: scale=1.0_ReKi
   end type
   type fixture
      type(RotParameterType) :: p
      type(AD_ParameterType) :: p_ad
      type(RotInputType) :: u
      type(RotMiscVarType) :: m
      type(AD_MiscVarType) :: m_ad
      type(RotContinuousStateType) :: x
      type(RotOutputType) :: y
      type(RotOtherStateType) :: other
      type(RotInflowType) :: inflow
   end type

   call NWTC_Init(EchoLibVer=.false.)
   if (command_argument_count() > 0) then
      call get_command_argument(1,mode)
      call isolated_geomphi(mode)
      stop
   end if
   call layout()
   call noops()
   call unknown_ids()
   call setup_cases()
   call channel_dispatch()
   call frame_projection()
   call samples_and_olaf()
   call sectional_edges()
   call state_edges()
   call random_cases()
   call require(all(seen),'missing positive dispatcher IDs')
   print '(a,i0,a,i0)', 'DISPATCH ids=',count(seen),' paired_calls=',total

contains
   subroutine require(ok,message)
      logical, intent(in) :: ok
      character(*), intent(in) :: message
      if (ok) return
      print '(a)', trim(test_name)//': '//message
      error stop 1
   end subroutine

   subroutine start(name)
      character(*), intent(in) :: name
      test_name=name
      test_calls=0
   end subroutine

   subroutine passed()
      print '(a,i0)', 'PASS '//trim(test_name)//' calls=',test_calls
   end subroutine

   subroutine same(a,b,label)
      real(ReKi), intent(in) :: a(:),b(:)
      character(*), intent(in) :: label
      integer :: i
      call require(size(a)==size(b),label//' size')
      do i=1,size(a)
         if (all(transfer(a(i),[0_int8])==transfer(b(i),[0_int8]))) cycle
         print *, 'index',i,'original',a(i),'oracle/expected',b(i)
         call require(.false.,label)
      end do
   end subroutine

   subroutine seed_output(y,count_values)
      type(RotOutputType), intent(inout) :: y
      integer, intent(in) :: count_values
      integer :: i
      if (allocated(y%WriteOutput)) deallocate(y%WriteOutput)
      y%WriteOutput=[(-8000.0_ReKi-real(i,ReKi)/4,i=1,count_values)]
   end subroutine

   subroutine make_mesh(mesh,n,blade,loads)
      type(MeshType), intent(inout) :: mesh
      integer, intent(in) :: n,blade
      logical, intent(in) :: loads
      integer :: j,status
      character(ErrMsgLen) :: message
      real(ReKi) :: position(3)
      call MeshCreate(mesh,merge(COMPONENT_OUTPUT,COMPONENT_INPUT,loads),n,status,message, &
         Force=loads,Moment=loads,Orientation=.not.loads,TranslationVel=.not.loads)
      call require(status==ErrID_None,trim(message))
      do j=1,n
         position=[0.125_ReKi*blade,real(j-1,ReKi),-0.25_ReKi]
         call MeshPositionNode(mesh,j,position,status,message,turn)
         call require(status==ErrID_None,trim(message))
      end do
      if (n==1) then
         call MeshConstructElement(mesh,ELEMENT_POINT,status,message,p1=1)
         call require(status==ErrID_None,trim(message))
      else
         do j=1,n-1
            call MeshConstructElement(mesh,ELEMENT_LINE2,status,message,p1=j,p2=j+1)
            call require(status==ErrID_None,trim(message))
         end do
      end if
      call MeshCommit(mesh,status,message)
      call require(status==ErrID_None,trim(message))
      do j=1,n
         if (loads) then
            mesh%Force(:,j)=[real(j,ReKi),-3.0_ReKi*blade,2.25_ReKi]
            mesh%Moment(:,j)=[-1.5_ReKi,real(j+blade,ReKi),0.25_ReKi]
         else
            mesh%Orientation(:,:,j)=turn
            mesh%TranslationVel(:,j)=[real(j,ReKi),-1.25_ReKi,0.25_ReKi*blade]
         end if
      end do
   end subroutine

   subroutine init(f,o)
      type(fixture), intent(out) :: f
      type(options), intent(in) :: o
      real(ReKi) :: grid(nodes,o%blades),vector(nodes),dyad
      integer :: j,k,t,b
      b=o%blades
      f%p%NumBlades=b
      f%p%NumBlNds=nodes
      f%p%NumOuts=3
      f%p%AA%numOuts=2
      f%p%MHK=merge(MHK_FixedBottom,MHK_None,o%mhk)
      f%p%airDens=1.25_ReKi
      f%p%KinVisc=1.25e-5_ReKi
      f%p%SpdSound=343.0_ReKi
      f%p_ad%Wake_Mod=o%wake
      f%p_ad%UA_Flag=o%ua
      allocate(f%u%BladeMotion(b),f%y%BladeLoad(b),f%inflow%Blade(b))
      allocate(f%m%R_li(3,3,nodes,b),f%m%orientationAnnulus(3,3,nodes,b), &
               f%m%Vind_i(3,nodes,b),f%m%DisturbedInflow(3,nodes,b))
      if (o%mhk) allocate(f%m%BladeBuoyLoad(b))
      if (o%states .and. o%wake/=WakeMod_FVW) allocate(f%x%BEMT%UA%element(nodes,b))
      call make_mesh(f%u%HubMotion,1,0,.false.)
      do k=1,b
         call make_mesh(f%u%BladeMotion(k),nodes,k,.false.)
         call make_mesh(f%y%BladeLoad(k),nodes,k,.true.)
         if (o%mhk) call make_mesh(f%m%BladeBuoyLoad(k),nodes,k+5,.true.)
         allocate(f%inflow%Blade(k)%InflowVel(3,nodes))
         do j=1,nodes
            dyad=o%scale*(real(j,ReKi)/8 + real(k,ReKi)/4)
            grid(j,k)=dyad
            f%m%R_li(:,:,j,k)=transpose(turn)
            f%m%orientationAnnulus(:,:,j,k)=identity
            f%inflow%Blade(k)%InflowVel(:,j)=[dyad,-2*dyad,3*dyad]
            f%m%DisturbedInflow(:,j,k)=[2*dyad,-4*dyad,dyad]
            f%m%Vind_i(:,j,k)=[-dyad,4*dyad,-2*dyad]
            if (allocated(f%x%BEMT%UA%element)) then
               f%x%BEMT%UA%element(j,k)%x(1:5)=[1,2,3,4,5]*real(dyad,R8Ki)
            end if
         end do
      end do
      f%m%X=3*grid
      f%m%Y=-2*grid
      f%m%Y(1,1)=-0.0_ReKi
      f%m%M=grid/4
      f%m%Cant=grid/16
      f%m%Toe=-grid/32
      f%m%SigmaCavit=grid+7
      f%m%SigmaCavitCrit=grid+8
      f%m%GSClrnc=grid-25
      if (o%clearance) f%m%TwrClrnc=grid+1
      if (o%wake == WakeMod_FVW) then
         allocate(f%p_ad%FVW%Bld2Wings(2,b),f%p_ad%FVW%W(2*b),f%m_ad%FVW%W(2*b))
         f%p_ad%FVW%Bld2Wings(1,:)=[(b-k+1,k=1,b)]
         f%p_ad%FVW%Bld2Wings(2,:)=[(b+k,k=1,b)]
         do k=1,2*b
            vector=grid(:,1)+k/8.0_ReKi
            f%p_ad%FVW%W(k)%chord_LL=1+vector
            f%m_ad%FVW%W(k)%BN_AxInd = 1.0_ReKi/8 + vector/2.0_ReKi
            f%m_ad%FVW%W(k)%BN_TanInd = 2.0_ReKi/8 + vector/3.0_ReKi
            f%m_ad%FVW%W(k)%BN_Re = 3.0_ReKi/8 + vector/4.0_ReKi
            f%m_ad%FVW%W(k)%BN_Vrel = 4.0_ReKi/8 + vector/5.0_ReKi
            f%m_ad%FVW%W(k)%BN_alpha = 5.0_ReKi/8 + vector/6.0_ReKi
            f%m_ad%FVW%W(k)%BN_phi = 6.0_ReKi/8 + vector/7.0_ReKi
            f%m_ad%FVW%W(k)%PitchAndTwist = 7.0_ReKi/8 + vector/8.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cl = 8.0_ReKi/8 + vector/9.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cd = 9.0_ReKi/8 + vector/10.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cm = 10.0_ReKi/8 + vector/11.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cx = 11.0_ReKi/8 + vector/12.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cy = 12.0_ReKi/8 + vector/13.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cpmin = 13.0_ReKi/8 + vector/14.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cl_Static = 14.0_ReKi/8 + vector/15.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cd_Static = 15.0_ReKi/8 + vector/16.0_ReKi
            f%m_ad%FVW%W(k)%BN_Cm_Static = 16.0_ReKi/8 + vector/17.0_ReKi
            allocate(f%m_ad%FVW%W(k)%BN_UrelWind_s(3,nodes))
            f%m_ad%FVW%W(k)%BN_UrelWind_s(1,:)=2*vector
            f%m_ad%FVW%W(k)%BN_UrelWind_s(2,:)=-3*vector
            f%m_ad%FVW%W(k)%BN_UrelWind_s(3,:)=0
            if (o%ua) then
               allocate(f%m_ad%FVW%W(k)%m_UA%weight(nodes,1))
               f%m_ad%FVW%W(k)%m_UA%weight(:,1)=vector/4
            end if
         end do
      else
         f%p%BEMT%chord=1+grid
         do t=1,2
            f%m%BEMT_u(t)%Vx=2*grid+t
            f%m%BEMT_u(t)%Vy=-3*grid-t
            f%m%BEMT_u(t)%theta=grid/8+t/4.0_ReKi
         end do
         f%m%BEMT_y%Cl = 1.0_ReKi/16 + grid/3.0_ReKi
         f%m%BEMT_y%Cd = 2.0_ReKi/16 + grid/4.0_ReKi
         f%m%BEMT_y%Cm = 3.0_ReKi/16 + grid/5.0_ReKi
         f%m%BEMT_y%Cx = 4.0_ReKi/16 + grid/6.0_ReKi
         f%m%BEMT_y%Cy = 5.0_ReKi/16 + grid/7.0_ReKi
         f%m%BEMT_y%Cx_qs = 6.0_ReKi/16 + grid/8.0_ReKi
         f%m%BEMT_y%Cy_qs = 7.0_ReKi/16 + grid/9.0_ReKi
         f%m%BEMT_y%Vrel = 8.0_ReKi/16 + grid/10.0_ReKi
         f%m%BEMT_y%F = 9.0_ReKi/16 + grid/11.0_ReKi
         f%m%BEMT_y%k = 10.0_ReKi/16 + grid/12.0_ReKi
         f%m%BEMT_y%k_p = 11.0_ReKi/16 + grid/13.0_ReKi
         f%m%BEMT_y%axInduction = 12.0_ReKi/16 + grid/14.0_ReKi
         f%m%BEMT_y%axInduction_qs = 13.0_ReKi/16 + grid/15.0_ReKi
         f%m%BEMT_y%tanInduction = 14.0_ReKi/16 + grid/16.0_ReKi
         f%m%BEMT_y%tanInduction_qs = 15.0_ReKi/16 + grid/17.0_ReKi
         f%m%BEMT_y%phi = 16.0_ReKi/16 + grid/18.0_ReKi
         f%m%BEMT_y%phi_qs = 17.0_ReKi/16 + grid/19.0_ReKi
         f%m%BEMT_y%chi = 18.0_ReKi/16 + grid/20.0_ReKi
         f%m%BEMT_y%Cpmin = 19.0_ReKi/16 + grid/21.0_ReKi
         f%m%BEMT%BEM_weight=0.375_ReKi
         if (o%ua) f%m%BEMT%UA%weight=grid/4
         allocate(f%other%BEMT%ValidPhi(nodes,b))
         do j=1,nodes
            f%other%BEMT%ValidPhi(j,:)=mod(j,2)==1
         end do
      end if
   end subroutine

   subroutine destroy(f)
      type(fixture), intent(inout) :: f
      integer :: j,status
      character(ErrMsgLen) :: message
      call MeshDestroy(f%u%HubMotion,status,message)
      call require(status==ErrID_None,trim(message))
      do j=1,f%p%NumBlades
         call MeshDestroy(f%u%BladeMotion(j),status,message)
         call require(status==ErrID_None,trim(message))
         call MeshDestroy(f%y%BladeLoad(j),status,message)
         call require(status==ErrID_None,trim(message))
         if (allocated(f%m%BladeBuoyLoad)) then
            call MeshDestroy(f%m%BladeBuoyLoad(j),status,message)
            call require(status==ErrID_None,trim(message))
         end if
      end do
   end subroutine

   subroutine setup_one(f,o,names,selection,ref)
      type(fixture), intent(out) :: f
      type(options), intent(in) :: o
      character(*), intent(in) :: names(:),selection
      logical, intent(in) :: ref
      type(AD_InputFile) :: deck
      integer :: status
      character(ErrMsgLen) :: message
      call init(f,o)
      call make_deck(deck,names,selection,o%requested)
      if (ref) then
         call reference_setup(deck,f%p,f%p_ad,status,message)
      else
         call setup(deck,f%p,f%p_ad,status,message)
      end if
      call require(status==ErrID_None,trim(message))
      call seed_output(f%y,f%p%NumOuts+f%p%AA%numOuts+f%p%BldNd_TotNumOuts+o%spare)
   end subroutine

   subroutine make_deck(deck,names,selection,requested)
      type(AD_InputFile), intent(out) :: deck
      character(*), intent(in) :: names(:), selection
      integer, intent(in) :: requested
      deck%BldNd_BladesOut=requested
      deck%BldNd_NumOuts=size(names)
      deck%BldNd_BlOutNd_Str=selection
      allocate(deck%BldNd_OutList(size(names)))
      deck%BldNd_OutList=names
   end subroutine

   subroutine snapshot(f,bytes)
      type(fixture), intent(in) :: f
      integer(int8), allocatable, intent(out) :: bytes(:)
      type(RegFile) :: rf
      integer :: stream,status,n,j
      character(ErrMsgLen) :: message
      open(newunit=stream,status='scratch',access='stream',form='unformatted')
      call InitRegFile(rf,stream,status,message)
      call require(status==ErrID_None,trim(message))
      call AD_PackRotParameterType(rf,f%p)
      call AD_PackParam(rf,f%p_ad)
      call AD_PackRotInputType(rf,f%u)
      call AD_PackRotMiscVarType(rf,f%m)
      call FVW_PackMisc(rf,f%m_ad%FVW)
      call AD_PackRotContinuousStateType(rf,f%x)
      call AD_PackRotOtherStateType(rf,f%other)
      call AD_PackRotInflowType(rf,f%inflow)
      do j=1,size(f%y%BladeLoad)
         call MeshPack(rf,f%y%BladeLoad(j))
      end do
      call require(rf%ErrStat==ErrID_None,trim(rf%ErrMsg))
      inquire(unit=stream,size=n)
      allocate(bytes(n))
      read(stream,pos=1) bytes
      close(stream)
   end subroutine

   subroutine matched(a,b,o,expected_status)
      type(fixture), target, intent(inout) :: a,b
      type(options), intent(in) :: o
      integer,intent(in) :: expected_status
      integer :: sa,sb,j,channel
      character(ErrMsgLen) :: ma,mb
      integer(int8),allocatable :: before(:),after(:)
      call snapshot(a,before)
      call candidate(a%p,a%p_ad,a%u,a%m,a%m_ad,a%x,a%y,a%other,a%inflow,o%sample,o%rotor,sa,ma)
      call snapshot(a,after)
      call require(size(before)==size(after),'candidate input record size')
      call require(all(before==after),'candidate changed inputs or load meshes')
      call snapshot(b,before)
      call oracle(b%p,b%p_ad,b%u,b%m,b%m_ad,b%x,b%y,b%other,b%inflow,o%sample,o%rotor,sb,mb)
      call snapshot(b,after)
      call require(size(before)==size(after),'oracle input record size')
      call require(all(before==after),'oracle changed inputs or load meshes')
      call require(sa==sb.and.sa==expected_status.and.ma==mb,'status or complete diagnostic')
      call same(a%y%WriteOutput,b%y%WriteOutput,'complete output buffer')
      if (a%p%BldNd_BladesOut>0 .and. a%p%BldNd_NumNodesOut>0) then
         do j=1,a%p%BldNd_NumOuts
            channel=a%p%BldNd_OutParam(j)%Indx
            if (channel>0.and.channel<=size(seen)) seen(channel)=.true.
         end do
      end if
      total=total+1
      test_calls=test_calls+1
   end subroutine

   subroutine sentinels(f,written)
      type(fixture), intent(in) :: f
      integer, intent(in) :: written
      integer :: j,prefix,n
      prefix=f%p%numOuts+f%p%AA%numOuts
      n=size(f%y%WriteOutput)
      call same(f%y%WriteOutput(:prefix),[(-8000.0_ReKi-real(j,ReKi)/4,j=1,prefix)],'ordinary and AA prefix')
      call same(f%y%WriteOutput(prefix+written+1:n), &
         [(-8000.0_ReKi-real(j,ReKi)/4,j=prefix+written+1,n)],'untouched suffix')
   end subroutine

   subroutine exercise(o,names,selection)
      type(options), intent(in) :: o
      character(*), intent(in) :: names(:),selection
      type(fixture), target :: a,b
      call setup_one(a,o,names,selection,.false.)
      call setup_one(b,o,names,selection,.true.)
      call matched(a,b,o,ErrID_None)
      call sentinels(a,a%p%BldNd_TotNumOuts)
      call destroy(a)
      call destroy(b)
   end subroutine

   subroutine layout()
      type(fixture), target :: a,b
      type(options) :: o
      type(RotInputFile) :: input
      type(RotInitOutputType) :: ha,hb
      character(ChanLen) :: names(3)
      character(ErrMsgLen) :: ma,mb
      character(7) :: prefix
      integer :: sa,sb,n,j,k,c,i
      call start('layout_and_aliases')
      o=options()
      names=[character(ChanLen)::'VUNDXI','VUNDXI','STVZI']
      call setup_one(a,o,names,'5,1,5',.false.)
      call setup_one(b,o,names,'5,1,5',.true.)
      call matched(a,b,o,ErrID_None)
      call sentinels(a,18)
      n=5+a%p%BldNd_TotNumOuts
      allocate(ha%WriteOutputHdr(n),ha%WriteOutputUnt(n),hb%WriteOutputHdr(n),hb%WriteOutputUnt(n))
      ha%WriteOutputHdr='prefix'
      ha%WriteOutputUnt='prefix'
      hb=ha
      call headers(ha,a%p,input,sa,ma)
      call reference_headers(hb,b%p,input,sb,mb)
      call require(sa==ErrID_None.and.sa==sb.and.ma==mb,'header diagnostics')
      call require(all(ha%WriteOutputHdr==hb%WriteOutputHdr).and.all(ha%WriteOutputUnt==hb%WriteOutputUnt),'header parity')
      call require(all(ha%WriteOutputHdr(:5)=='prefix').and.all(ha%WriteOutputUnt(:5)=='prefix'),'header prefix')
      i=5
      do c=1,3
         do k=1,2
            do j=1,3
               i=i+1
               write(prefix,'(a,i1,a,i3.3)') 'AB',k,'N',a%p%BldNd_BlOutNd(j)
               call require(ha%WriteOutputHdr(i)==prefix//trim(names(c)),'header order')
               if (c<3) then
                  call same(a%y%WriteOutput(i:i),[a%inflow%Blade(k)%InflowVel(1,a%p%BldNd_BlOutNd(j))],'wind ordering')
               else
                  call same(a%y%WriteOutput(i:i),[a%u%BladeMotion(k)%TranslationVel(3,a%p%BldNd_BlOutNd(j))],'motion ordering')
               end if
            end do
         end do
      end do
      call destroy(a)
      call destroy(b)
      call exercise(options(spare=0),[character(ChanLen)::'CM','CMA','FN','FXA'],'ROOT')
      call passed()
   end subroutine

   subroutine noops()
      type(fixture), target :: a,b
      type(options) :: o
      integer :: k
      call start('disabled_and_zero_extent')
      do k=1,5
         o=options(wake=merge(WakeMod_FVW,WakeMod_BEMT,k==2))
         call setup_one(a,o,[character(ChanLen)::'VUNDXI'],'ALL',.false.)
         call setup_one(b,o,[character(ChanLen)::'VUNDXI'],'ALL',.true.)
         select case(k)
         case(1:2)
            a%p%BldNd_BladesOut=1-k
            b%p%BldNd_BladesOut=1-k
         case(3:4)
            a%p%BldNd_NumOuts=3-k
            b%p%BldNd_NumOuts=3-k
         case(5)
            a%p%BldNd_NumNodesOut=0
            b%p%BldNd_NumNodesOut=0
         end select
         call matched(a,b,o,ErrID_None)
         call sentinels(a,0)
         call destroy(a)
         call destroy(b)
      end do
      call setup_one(a,options(ua=.false.),[character(ChanLen)::'UA_X1','DEBUG1','DEBUG2','DEBUG3'],'TIP',.false.)
      call setup_one(b,options(ua=.false.),[character(ChanLen)::'UA_X1','DEBUG1','DEBUG2','DEBUG3'],'TIP',.true.)
      call matched(a,b,options(ua=.false.),ErrID_None)
      call same(a%y%WriteOutput(6:13),[ (0.0_ReKi,k=1,8) ],'zero bits')
      call sentinels(a,8)
      call destroy(a)
      call destroy(b)
      call passed()
   end subroutine

   subroutine unknown_ids()
      type(fixture), target :: a,b
      type(options) :: o
      integer :: k
      call start('runtime_unknown_id')
      o=options(requested=1)
      do k=1,3
         call setup_one(a,o,[character(ChanLen)::'VUNDXI','VUNDYI','VUNDZI'],'ROOT',.false.)
         call setup_one(b,o,[character(ChanLen)::'VUNDXI','VUNDYI','VUNDZI'],'ROOT',.true.)
         a%p%BldNd_OutParam(k)%Indx=-13
         b%p%BldNd_OutParam(k)%Indx=-13
         call matched(a,b,o,ErrID_Fatal)
         select case(k)
         case(1)
            call same(a%y%WriteOutput(6:7),a%inflow%Blade(1)%InflowVel(2:3,1),'unknown first does not advance')
         case(2)
            call same(a%y%WriteOutput(6:7),a%inflow%Blade(1)%InflowVel([1,3],1),'unknown middle does not advance')
         case(3)
            call same(a%y%WriteOutput(6:7),a%inflow%Blade(1)%InflowVel(1:2,1),'unknown last does not advance')
         end select
         call sentinels(a,2)
         call destroy(a)
         call destroy(b)
      end do
      call passed()
   end subroutine

   subroutine setup_cases()
      integer :: k
      call start('nodal_setup_and_headers')
      call check_setup('ALL',1,'VUNDXI',ErrID_None,[1,2,3,4,5])
      call check_setup('tIp',1,'VUNDXI',ErrID_None,[5])
      call check_setup('ROOT',1,'VUNDXI',ErrID_None,[1])
      call check_setup('5,1,5',1,'VUNDXI',ErrID_None,[5,1,5])
      call check_setup('"4,2"',1,'VUNDXI',ErrID_None,[4,2])
      call check_setup('0',1,'VUNDXI',ErrID_Fatal,[integer::])
      call check_setup('6',1,'VUNDXI',ErrID_Fatal,[integer::])
      call check_setup('BAD',1,'VUNDXI',ErrID_Fatal,[integer::])
      call check_setup('ALL',-1,'VUNDXI',ErrID_None,[integer::])
      call check_setup('ALL',0,'VUNDXI',ErrID_None,[integer::])
      call check_setup('2',4,'',ErrID_Warn,[2])
      call check_setup('2',4,'VUNDXI',ErrID_None,[2])
      call check_setup('2',1,'-Cl',ErrID_Severe,[2])
      call check_setup('2',1,'UNKNOWN_NODAL',ErrID_Fatal,[integer::])
      do k=999,1000
         call header_limit(k)
      end do
      call passed()
   end subroutine

   subroutine check_setup(selection,blades,name,expected,nodelist)
      character(*), intent(in) :: selection,name
      integer,intent(in) :: blades,expected,nodelist(:)
      type(RotParameterType) :: a,b
      type(AD_ParameterType) :: pa,pb
      type(AD_InputFile) :: deck
      integer :: sa,sb
      character(ErrMsgLen) :: ma,mb
      a%NumBlades=3
      a%NumBlNds=nodes
      b=a
      pa%Wake_Mod=WakeMod_BEMT
      pb=pa
      if (len_trim(name)==0) then
         call make_deck(deck,[character(ChanLen)::],selection,blades)
      else
         call make_deck(deck,[name],selection,blades)
      end if
      call setup(deck,a,pa,sa,ma)
      call reference_setup(deck,b,pb,sb,mb)
      if (sa/=expected .or. sa/=sb) print *, 'setup statuses', sa,sb,expected,trim(ma)
      call require(sa==sb.and.sa==expected.and.ma==mb,'setup: '//selection//' '//name)
      call require(a%BldNd_BladesOut==b%BldNd_BladesOut.and.a%BldNd_NumNodesOut==b%BldNd_NumNodesOut.and. &
         a%BldNd_TotNumOuts==b%BldNd_TotNumOuts,'setup counts')
      if (expected/=ErrID_Fatal) then
         call require(a%BldNd_BladesOut==max(0,min(blades,3)), 'setup clipping')
         call require(a%BldNd_NumNodesOut==size(nodelist),'expected selected node count')
         call require(all(a%BldNd_BlOutNd(:size(nodelist))==nodelist).and. &
            all(b%BldNd_BlOutNd(:size(nodelist))==nodelist),'expected selected nodes')
      end if
      call require(allocated(a%BldNd_OutParam).eqv.allocated(b%BldNd_OutParam),'channel allocation')
      if (allocated(a%BldNd_OutParam)) then
         call require(all(a%BldNd_OutParam%Indx==b%BldNd_OutParam%Indx).and. &
            all(a%BldNd_OutParam%Name==b%BldNd_OutParam%Name).and. &
            all(a%BldNd_OutParam%Units==b%BldNd_OutParam%Units).and. &
            all(a%BldNd_OutParam%SignM==b%BldNd_OutParam%SignM),'channel metadata')
         if (name=='-Cl') call require(a%BldNd_OutParam(1)%Name=='Cl'.and.a%BldNd_OutParam(1)%SignM==1,'negative channel normalization')
      end if
      test_calls=test_calls+1
   end subroutine

   subroutine header_limit(n)
      integer,intent(in) :: n
      type(RotParameterType) :: p
      type(RotInitOutputType) :: a,b
      type(RotInputFile) :: input
      integer :: sa,sb
      character(ErrMsgLen) :: ma,mb
      p%NumBlNds=n
      p%BldNd_BladesOut=1
      p%BldNd_NumOuts=1
      p%BldNd_NumNodesOut=1
      p%BldNd_BlOutNd=[n]
      allocate(p%BldNd_OutParam(1))
      p%BldNd_OutParam(1)%Name='Cl'
      p%BldNd_OutParam(1)%Units='(-)'
      allocate(a%WriteOutputHdr(1),a%WriteOutputUnt(1),b%WriteOutputHdr(1),b%WriteOutputUnt(1))
      call headers(a,p,input,sa,ma)
      call reference_headers(b,p,input,sb,mb)
      call require(sa==sb.and.sa==merge(ErrID_None,ErrID_Severe,n==999).and.ma==mb,'header node limit status')
      call require(all(a%WriteOutputHdr==b%WriteOutputHdr).and.all(a%WriteOutputUnt==b%WriteOutputUnt),'header node limit bytes')
      call require(a%WriteOutputHdr(1)==merge('AB1N999Cl','AB1N***Cl',n==999),'header node limit expected bytes')
      test_calls=test_calls+1
   end subroutine

   subroutine channel_dispatch()
      call start('public_dispatch_inventory')
      call exercise(options(),stock_channels,'5,1,4')
      call exercise(options(wake=WakeMod_FVW),stock_channels,'ALL')
      call exercise(options(wake=WakeMod_FVW,rotor=2,ua=.false.,mhk=.false.),stock_channels,'2,1')
      call exercise(options(ua=.false.,mhk=.false.),stock_channels,'TIP')
      call passed()
   end subroutine

   subroutine frame_projection()
      type(fixture), target :: a,b
      type(options) :: o
      call start('frames_and_load_projection')
      o=options(requested=1)
      call setup_one(a,o,[character(ChanLen)::'VUNDXI','VUNDXA','VUNDXL','VUNDX','FXI','FXL','FXP','MBXA'], &
         'ROOT',.false.)
      call setup_one(b,o,[character(ChanLen)::'VUNDXI','VUNDXA','VUNDXL','VUNDX','FXI','FXL','FXP','MBXA'], &
         'ROOT',.true.)
      call matched(a,b,o,ErrID_None)
      call same(a%y%WriteOutput(6:9),[0.375_ReKi,1.125_ReKi,-1.125_ReKi,0.375_ReKi],'independent wind frames')
      call same(a%y%WriteOutput(10:12),[1.0_ReKi,-2.25_ReKi,2.25_ReKi],'independent load frames')
      call sentinels(a,8)
      call destroy(a)
      call destroy(b)
      call exercise(options(requested=3),[character(ChanLen)::'VUNDYP','STVZP','MYL','VINDXA'],'1')
      call passed()
   end subroutine

   subroutine samples_and_olaf()
      integer :: k
      type(fixture), target :: a,b
      type(options) :: o
      character(ChanLen), parameter :: fields(*)=[character(ChanLen)::'ALPHA','THETA','PHI','VX','VY','VINDX','VINDY', &
         'RE','VREL','CL','CD','CN','CT','FL','FD','FN','FT','GAM','DYNP','M']
      call start('bemt_samples_and_angles')
      do k=1,2
         o=options(sample=k)
         call setup_one(a,o,fields,'ALL',.false.)
         call setup_one(b,o,fields,'ALL',.true.)
         a%m%BEMT_u(k)%theta(:,1)=0.0_ReKi
         a%m%BEMT_y%phi(:,1)=[-Pi,Pi,nearest(Pi,-1.0_ReKi),nearest(Pi,1.0_ReKi),nearest(-Pi,-1.0_ReKi)]
         b%m%BEMT_u(k)%theta(:,1)=a%m%BEMT_u(k)%theta(:,1)
         b%m%BEMT_y%phi(:,1)=a%m%BEMT_y%phi(:,1)
         call matched(a,b,o,ErrID_None)
         call require(all(abs(a%y%WriteOutput(6:10))<=180.0_ReKi+spacing(180.0_ReKi)),'wrapped alpha interval')
         call require(a%y%WriteOutput(6)>0.and.a%y%WriteOutput(7)>0.and.a%y%WriteOutput(9)<0,'alpha endpoints')
         call destroy(a)
         call destroy(b)
         call exercise(options(wake=WakeMod_none,sample=k),fields,'5,2')
      end do
      call passed()
      call start('fvw_rotor_and_wing_offsets')
      do k=1,2
         o=options(wake=WakeMod_FVW,rotor=k)
         call setup_one(a,o,[character(ChanLen)::'VREL','FN','ALPHA','RE'],'5,2',.false.)
         call setup_one(b,o,[character(ChanLen)::'VREL','FN','ALPHA','RE'],'5,2',.true.)
         call matched(a,b,o,ErrID_None)
         call same(a%y%WriteOutput(6:7), &
            a%m_ad%FVW%W(a%p_ad%FVW%Bld2Wings(k,1))%BN_Vrel([5,2]),'first mapped wing')
         call destroy(a)
         call destroy(b)
         call exercise(o,fields,'5,2,1')
      end do
      call passed()
   end subroutine

   subroutine sectional_edges()
      type(fixture), target :: a,b
      type(options) :: o
      integer :: cw(3),k
      call start('section_coefficients_and_flow')
      call exercise(options(requested=3),[character(ChanLen)::'CL','CD','CM','CX','CY','CN','CT','FL','FD', &
         'FX','FY','FN','FT','MM','GAM','DYNP','RE','M','CPMIN'],'1,5,1')
      call exercise(options(wake=WakeMod_FVW,requested=3,rotor=2),[character(ChanLen)::'CL','CD','CM','CX','CY', &
         'CN','CT','FL','FD','FX','FY','FN','FT','MM','GAM','DYNP','RE','M','CPMIN'],'2,1,5')
      call passed()
      call start('quasisteady_and_bem_debug')
      call exercise(options(),stock_channels(:28),'1,3')
      call exercise(options(wake=WakeMod_FVW),stock_channels(:28),'1,3')
      call setup_one(a,options(wake=WakeMod_FVW),[character(ChanLen)::'CL_QS','CD_QS','CM_QS'],'TIP',.false.)
      cw=a%p%BldNd_OutParam%Indx
      call require(all(cw>0),'valid FVW static IDs')
      call destroy(a)
      o=options()
      call setup_one(a,o,[character(ChanLen)::'CL_QS','CD_QS','CM_QS'],'TIP',.false.)
      call setup_one(b,o,[character(ChanLen)::'CL_QS','CD_QS','CM_QS'],'TIP',.true.)
      call require(all(a%p%BldNd_OutParam%Indx==0),'BEMT public static-coefficient mask')
      a%p%BldNd_OutParam%Indx=cw
      b%p%BldNd_OutParam%Indx=cw
      call matched(a,b,o,ErrID_None)
      call same(a%y%WriteOutput(6:11),[(0.0_ReKi,k=1,6)],'BEMT direct static branch')
      call destroy(a)
      call destroy(b)
      call passed()
   end subroutine

   subroutine state_edges()
      type(fixture), target :: a,b
      type(options) :: o
      integer :: ids(2),k
      call start('clearance_and_geomphi')
      call exercise(options(),[character(ChanLen)::'CLRNC','GEOMPHI','CHI','CURVE','TOE'],'ALL')
      call exercise(options(clearance=.false.),[character(ChanLen)::'CLRNC','GEOMPHI','CHI','CURVE','TOE'],'ALL')
      call setup_one(a,options(),[character(ChanLen)::'GEOMPHI','CHI'],'TIP',.false.)
      ids=a%p%BldNd_OutParam%Indx
      call destroy(a)
      o=options(wake=WakeMod_FVW)
      call setup_one(a,o,[character(ChanLen)::'GEOMPHI','CHI'],'TIP',.false.)
      call setup_one(b,o,[character(ChanLen)::'GEOMPHI','CHI'],'TIP',.true.)
      call require(all(a%p%BldNd_OutParam%Indx==0),'public FVW geometry mask')
      a%p%BldNd_OutParam%Indx=ids
      b%p%BldNd_OutParam%Indx=ids
      call matched(a,b,o,ErrID_None)
      call same(a%y%WriteOutput(6:9),[(0.0_ReKi,k=1,4)],'direct FVW geometry zero')
      call destroy(a)
      call destroy(b)
      call passed()
      call start('ua_weights_and_states')
      call exercise(options(),[character(ChanLen)::'UA_FLAG','UA_X1','UA_X2','UA_X3','UA_X4','UA_X5'],'2,4')
      call exercise(options(states=.false.),[character(ChanLen)::'UA_FLAG','UA_X1','UA_X2','UA_X3','UA_X4','UA_X5'],'2,4')
      call exercise(options(ua=.false.,states=.false.),[character(ChanLen)::'UA_FLAG','UA_X1'],'ALL')
      call exercise(options(wake=WakeMod_FVW,rotor=2),[character(ChanLen)::'UA_FLAG','UA_X5'],'ALL')
      call exercise(options(wake=WakeMod_FVW,ua=.false.),[character(ChanLen)::'UA_FLAG','UA_X1'],'ALL')
      call passed()
      call start('mhk_buoyancy_and_cavitation')
      do k=1,2
         call exercise(options(mhk=k==1),[character(ChanLen)::'FBXI','FBYP','FBZL','FBXA','MBZI','MBXL','MBYA', &
            'SGCAV','SIGCR','CPMIN','FXI'],'ALL')
      end do
      call exercise(options(wake=WakeMod_FVW,rotor=2),[character(ChanLen)::'SGCAV','SIGCR','CPMIN','FBXI'],'ALL')
      call passed()
   end subroutine

   subroutine random_cases()
      type(options) :: o
      type(fixture), target :: a,b
      character(ChanLen) :: names(16)
      character(24) :: selection
      integer,allocatable :: seed_vector(:)
      integer :: nseed,seed,j,trial
      real(ReKi) :: rolls(24)
      call random_seed(size=nseed)
      allocate(seed_vector(nseed))
      do seed=1,7,6
         if (seed==1) then
            call start('seeded_layout_and_state_1')
         else
            call start('seeded_layout_and_state_7')
         end if
         seed_vector=seed
         call random_seed(put=seed_vector)
         do trial=1,200
            call random_number(rolls)
            names=stock_channels(1+int(rolls(1:16)*size(stock_channels)))
            o=options(wake=merge(WakeMod_BEMT,WakeMod_FVW,rolls(17)<0.5_ReKi), &
                 requested=1+int(rolls(18)*3),sample=1+int(2*rolls(19)),rotor=1+int(2*rolls(20)), &
                 spare=mod(trial,5),ua=mod(trial,2)==0,states=mod(trial,3)==0,mhk=mod(trial,7)>3, &
                 clearance=mod(trial,4)>1,scale=0.25_ReKi+rolls(21)*2)
            write(selection,'(i0,a,i0,a,i0)') (1+int(nodes*rolls(j)),',',j=22,23),1+int(nodes*rolls(24))
            call setup_one(a,o,names,trim(selection),.false.)
            call setup_one(b,o,names,trim(selection),.true.)
            call matched(a,b,o,ErrID_None)
            call sentinels(a,a%p%BldNd_TotNumOuts)
            call destroy(a)
            call destroy(b)
         end do
         call passed()
      end do
   end subroutine

   subroutine isolated_geomphi(selected_mode)
      character(*),intent(in) :: selected_mode
      type(fixture),target :: a
      type(options) :: o
      integer :: status
      character(ErrMsgLen) :: message
      call start(trim(selected_mode))
      o=options(requested=1)
      call setup_one(a,o,[character(ChanLen)::'GEOMPHI'],'1,5',selected_mode=='geomphi-oracle')
      deallocate(a%other%BEMT%ValidPhi)
      select case(selected_mode)
      case('geomphi-oracle')
         call oracle(a%p,a%p_ad,a%u,a%m,a%m_ad,a%x,a%y,a%other,a%inflow,o%sample,o%rotor,status,message)
      case('geomphi-original')
         call candidate(a%p,a%p_ad,a%u,a%m,a%m_ad,a%x,a%y,a%other,a%inflow,o%sample,o%rotor,status,message)
      case default
         error stop 'unknown diagnostic mode'
      end select
      call require(status==ErrID_None.and.message=='','GeomPhi diagnostic')
      call same(a%y%WriteOutput(6:7),[1.0_ReKi,1.0_ReKi],'GeomPhi no ValidPhi fallback')
      call sentinels(a,2)
      print '(a)', 'PASS zero-diagnostic GeomPhi fallback writes ones'
      call destroy(a)
   end subroutine
end program

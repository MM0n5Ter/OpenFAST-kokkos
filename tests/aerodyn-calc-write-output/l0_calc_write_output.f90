program l0_calc_write_output
   use, intrinsic :: iso_fortran_env, only: int8
   use NWTC_Library
   use AeroDyn_Types
   use AeroDyn_IO_Params
   use BEMT_Types, only: BEMMod_2D, BEMMod_3D
   use AeroDyn_IO, only: candidate => Calc_WriteOutput
   use AeroDyn_IO_ref, only: oracle => Calc_WriteOutput
   implicit none

   integer, parameter :: nodes=9, tower_nodes=3
   real(ReKi), parameter :: sentinel=-812.25_ReKi
   real(R8Ki), parameter :: turn(3,3)=reshape([0.0_R8Ki,0.0_R8Ki,-1.0_R8Ki, &
      0.0_R8Ki,1.0_R8Ki,0.0_R8Ki,1.0_R8Ki,0.0_R8Ki,0.0_R8Ki],[3,3])
   type options
      integer :: blades=2, blade_out=2, tower_out=2, clearance=0
      integer :: wake=WakeMod_BEMT, sample=1, rotor=1, model=BEMMod_2D
      logical :: mhk=.false., drag=.false., tail=.false., repeat=.false.
      real(ReKi) :: axial=3.5_ReKi, wind(3)=[3.5_ReKi,0.625_ReKi,-0.75_ReKi], scale=1.0_ReKi
   end type
   type fixture
      type(RotParameterType) :: p
      type(AD_ParameterType) :: p_ad
      type(RotInputType) :: u
      type(RotInflowType) :: inflow
      type(RotContinuousStateType) :: x
      type(RotOtherStateType) :: other
      type(RotDiscreteStateType) :: xd
      type(RotMiscVarType) :: m
      type(AD_MiscVarType) :: m_ad
      type(RotOutputType) :: y
   end type

   type(options) :: opt
   integer :: i,j,k,nseed,seed,trial
   integer,allocatable :: seed_vector(:)
   real(ReKi) :: draws(9), threshold, lower, higher
   character(40) :: case_name
   character(72) :: detail=''

   call NWTC_Init()

   case_name='tower_node_gather'
   call exercise(options(tower_out=0))
   call exercise(options(tower_out=3))
   call passed()
   case_name='blade_gather_and_frames'
   call exercise(options(blade_out=0))
   call exercise(options(blade_out=1))
   call exercise(options(blade_out=nodes))
   call passed()
   case_name='mhk_nacelle_and_tailfin'
   do i=0,1
      do j=0,1
         do k=0,1
            call exercise(options(mhk=i==1,drag=j==1,tail=k==1))
         end do
      end do
   end do
   call passed()
   case_name='clearance_allocation'
   do i=0,3
      call exercise(options(clearance=i,blade_out=nodes))
   end do
   call passed()
   case_name='zero_blades_and_output_limits'
   call exercise(options(blades=0,blade_out=0,wake=WakeMod_BEMT))
   call exercise(options(blades=0,blade_out=0,wake=WakeMod_FVW))
   call exercise(options(blades=1))
   call exercise(options(blades=3))
   call exercise(options(blades=4))
   call passed()
   case_name='hub_and_root_load_transfer'
   call exercise(options(blades=2,repeat=.true.,mhk=.true.))
   call exercise(options(blades=4,repeat=.true.))
   call passed()
   case_name='rotor_coefficient_threshold'
   threshold=0.04_ReKi
   lower=nearest(threshold,-1.0_ReKi)
   higher=nearest(threshold,1.0_ReKi)
   call exercise(options(axial=0.0_ReKi))
   call exercise(options(axial=-0.0_ReKi))
   do i=-1,1,2
      call exercise(options(axial=i*lower))
      call exercise(options(axial=i*threshold))
      call exercise(options(axial=i*higher))
   end do
   call passed()
   case_name='bemt_samples_and_angles'
   do i=1,2
      do j=0,1
         call exercise(options(sample=i,model=merge(BEMMod_2D,BEMMod_3D,j==0),blade_out=nodes))
      end do
      call exercise(options(sample=i,wake=WakeMod_none,blade_out=nodes))
   end do
   call passed()
   case_name='fvw_wing_map_and_skew'
   call exercise(options(wake=WakeMod_FVW,rotor=1))
   call exercise(options(wake=WakeMod_FVW,rotor=2,axial=-3.5_ReKi))
   call exercise(options(wake=WakeMod_FVW,axial=0.0_ReKi,wind=[0.0_ReKi,0.0_ReKi,0.0_ReKi]))
   do i=-1,1,2
      call exercise(options(wake=WakeMod_FVW,axial=i*1.125_ReKi,wind=[1.0_ReKi,0.0_ReKi,0.0_ReKi]))
      call exercise(options(wake=WakeMod_FVW,axial=i*real(epsilon(1.0_SiKi),ReKi)))
      call exercise(options(wake=WakeMod_FVW,axial=i*real(100*epsilon(1.0_SiKi),ReKi)))
   end do
   call passed()
   case_name='partial_writes_and_repeat'
   call exercise(options(wake=WakeMod_BEMT,blades=4,repeat=.true.,blade_out=1))
   call exercise(options(wake=WakeMod_FVW,rotor=2,repeat=.true.,blade_out=0))
   call interleave()
   call passed()

   case_name='seeded_valid_fixtures'
   call random_seed(size=nseed)
   allocate(seed_vector(nseed))
   do seed=1,7,6
      seed_vector=seed
      call random_seed(put=seed_vector)
      do trial=1,200
         call random_number(draws)
         opt=options(blades=1+int(draws(1)*4),blade_out=int(draws(2)*(nodes+1)),tower_out=int(draws(3)*4), &
                     clearance=int(draws(4)*4),wake=merge(WakeMod_FVW,WakeMod_BEMT,draws(5)<0.5_ReKi), &
                     sample=1+int(2*draws(6)),rotor=1+int(2*draws(7)),mhk=draws(8)<0.5_ReKi, &
                     drag=draws(9)<0.5_ReKi,tail=mod(trial,2)==0,axial=8*draws(6)-4, &
                     wind=8*draws(1:3)-4,scale=0.5_ReKi+int(16*draws(7))/8.0_ReKi)
         write(detail,'(a,i0,a,i0)') 'seed=',seed,' fixture=',trial
         call exercise(opt)
      end do
      print '(a,i0,a)', 'PASS seeded_valid_fixtures seed ',seed,' (200 fixtures)'
   end do

contains
   subroutine passed()
      print '(a)', 'PASS '//trim(case_name)
   end subroutine

   subroutine require(ok,name)
      logical,intent(in)::ok
      character(*),intent(in)::name
      if (ok) return
      print '(a)', trim(case_name)//' '//trim(detail)//': '//name
      error stop 1
   end subroutine

   subroutine checked(status,message)
      integer,intent(in)::status
      character(*),intent(in)::message
      call require(status==ErrID_None,trim(message))
   end subroutine

   subroutine bits(a,b,name)
      real(ReKi),intent(in)::a(:),b(:)
      character(*),intent(in)::name
      integer :: n
      call require(size(a)==size(b),name//' size')
      do n=1,size(a)
         if (any(transfer(a(n),[0_int8])/=transfer(b(n),[0_int8]))) then
            print *, 'element',n,' candidate',a(n),' reference',b(n)
            call require(.false.,name)
         end if
      end do
   end subroutine

   subroutine bits8(a,b,name)
      real(R8Ki),intent(in)::a(:),b(:)
      character(*),intent(in)::name
      call require(size(a)==size(b),name//' size')
      call require(all(transfer(a,[0_int8])==transfer(b,[0_int8])),name)
   end subroutine

   subroutine make_mesh(mesh,n,blade,loads)
      type(MeshType),intent(inout)::mesh
      integer,intent(in)::n,blade
      logical,intent(in)::loads
      integer::j,status
      real(ReKi)::position(3)
      character(ErrMsgLen)::message
      call MeshCreate(mesh,merge(COMPONENT_OUTPUT,COMPONENT_INPUT,loads),n,status,message, &
                      Force=loads,Moment=loads,Orientation=.not.loads,TranslationDisp=.not.loads, &
                      TranslationVel=.not.loads,RotationVel=.not.loads)
      call checked(status,message)
      do j=1,n
         position=[0.25_ReKi*blade, real(j-1,ReKi), -0.125_ReKi*blade]
         call MeshPositionNode(mesh,j,position,status,message,turn)
         call checked(status,message)
      end do
      if (n==1) then
         call MeshConstructElement(mesh,ELEMENT_POINT,status,message,p1=1)
         call checked(status,message)
      else
         do j=1,n-1
            call MeshConstructElement(mesh,ELEMENT_LINE2,status,message,p1=j,p2=j+1)
            call checked(status,message)
         end do
      end if
      call MeshCommit(mesh,status,message)
      call checked(status,message)
      if (loads) then
         mesh%Force=sentinel
         mesh%Moment=sentinel
      else
         mesh%TranslationDisp=0
         do j=1,n
            mesh%Orientation(:,:,j)=turn
            mesh%TranslationVel(:,j)=[real(j,ReKi),-1.25_ReKi,real(blade,ReKi)]
            mesh%RotationVel(:,j)=[0.125_ReKi,0.25_ReKi,2.5_ReKi]
         end do
      end if
   end subroutine

   subroutine init(f,o)
      type(fixture),intent(out)::f
      type(options),intent(in)::o
      integer :: n,b,j,k,t,status
      real(ReKi) :: z
      character(ErrMsgLen) :: message
      n=nodes
      b=o%blades
      associate(p=>f%p,u=>f%u,m=>f%m,wind=>f%inflow,y=>f%y,pd=>f%p_ad,md=>f%m_ad)
         p%NumBlades=b
         p%NumBlNds=n
         p%NumOuts=1
         p%NBlOuts=o%blade_out
         p%NTwOuts=o%tower_out
         p%BlOutNd=[n,1,4,2,3,5,6,8,7]
         p%TwOutNd(:3)=[3,1,2]
         p%BEM_Mod=o%model
         p%AirDens=1.25_ReKi
         p%KinVisc=1.5e-5_ReKi
         p%SpdSound=340.0_ReKi
         p%MHK=merge(MHK_FixedBottom,MHK_None,o%mhk)
         p%NacelleDrag=o%drag
         p%TFinAero=o%tail
         pd%Wake_Mod=o%wake
         allocate(p%TwrDiam(tower_nodes),p%BEMT%chord(n,b))
         p%TwrDiam=[0.5_ReKi,0.75_ReKi,1.25_ReKi]

         call make_mesh(u%HubMotion,1,0,.false.)
         call make_mesh(u%NacelleMotion,1,0,.false.)
         call make_mesh(u%TowerMotion,tower_nodes,0,.false.)
         call make_mesh(m%HubLoad,1,0,.true.)
         call make_mesh(m%TwrBuoyLoad,tower_nodes,0,.true.)
         m%TwrBuoyLoad%Force=2.5_ReKi
         m%TwrBuoyLoad%Moment=-1.25_ReKi
         allocate(u%BladeMotion(b),u%BladeRootMotion(b),y%BladeLoad(b),y%WriteOutput(2),wind%Blade(b))
         y%WriteOutput=sentinel
         allocate(m%BladeRootLoad(b),m%BladeBuoyLoad(b),m%B_L_2_H_P(b),m%B_L_2_R_P(b))
         allocate(m%AllOuts(0:MaxOutPts),m%Vind_i(3,n,b),m%W_Twr(tower_nodes), &
                  m%X_Twr(tower_nodes),m%Y_Twr(tower_nodes),wind%Tower%InflowVel(3,tower_nodes))
         do j=0,MaxOutPts
            m%AllOuts(j)=initial_channel(j)
         end do
         m%Vind_i=sentinel
         m%W_Twr=[1.5_ReKi,2.5_ReKi,4.0_ReKi]
         m%X_Twr=m%W_Twr*2
         m%Y_Twr=-m%W_Twr*3
         do j=1,tower_nodes
            wind%Tower%InflowVel(:,j)=[real(j,ReKi),real(2*j,ReKi),-1.25_ReKi]
         end do
         m%V_dot_x=o%axial
         m%V_DiskAvg=o%wind
         m%HubFB=[2.0_ReKi,3.0_ReKi,4.0_ReKi]
         m%HubMB=-m%HubFB
         m%NacFB=m%HubFB*2
         m%NacMB=m%HubMB*2
         m%NacDragF=m%HubFB*4
         m%NacDragM=m%HubMB*4
         m%NacFi=[12.0_ReKi,18.0_ReKi,24.0_ReKi]
         m%NacMi=-m%NacFi
         m%TFinAlpha=0.25_ReKi
         m%TFinRe=1000.0_ReKi
         m%TFinVrel=4.0_ReKi
         m%TFinVund_i=m%HubFB
         m%TFinVind_i=-m%HubFB
         m%TFinVrel_i=m%NacFB
         m%TFinSTV_i=m%NacMB
         m%TFinF_i=m%NacFi
         m%TFinM_i=m%NacMi
         allocate(m%orientationAnnulus(3,3,n,b),m%DisturbedInflow(3,n,b),m%Cant(n,b), &
                  m%SigmaCavitCrit(n,b),m%SigmaCavit(n,b),m%X(n,b),m%Y(n,b),m%M(n,b))
         if (btest(o%clearance,0)) allocate(m%TwrClrnc(n,b))
         if (btest(o%clearance,1)) allocate(m%GSClrnc(n,b))
         allocate(m%BEMT_y%Vrel(n,b),m%BEMT_y%phi(n,b),m%BEMT_y%axInduction(n,b),m%BEMT_y%tanInduction(n,b), &
                  m%BEMT_y%Cl(n,b),m%BEMT_y%Cx(n,b),m%BEMT_y%Cy(n,b),m%BEMT_y%Cm(n,b),m%BEMT_y%Cpmin(n,b))
         do t=1,2
            associate(bu=>m%BEMT_u(t))
               allocate(bu%rLocal(n,b),bu%Vx(n,b),bu%Vy(n,b),bu%theta(n,b),bu%psi_s(b))
               bu%omega=real(2*t,ReKi)
               bu%chi0=-0.125_ReKi*t
               bu%TSR=real(4+t,ReKi)
            end associate
         end do
         f%other%BEMT%DBEMT%tau1=1.75_ReKi

         do k=1,b
            call make_mesh(u%BladeMotion(k),n,k,.false.)
            call make_mesh(u%BladeRootMotion(k),1,k,.false.)
            call MeshCopy(u%BladeMotion(k),y%BladeLoad(k),MESH_SIBLING,status,message, &
                          IOS=COMPONENT_OUTPUT,force=.true.,moment=.true.)
            call checked(status,message)
            call MeshCopy(u%BladeRootMotion(k),m%BladeRootLoad(k),MESH_SIBLING,status,message, &
                          IOS=COMPONENT_OUTPUT,force=.true.,moment=.true.)
            call checked(status,message)
            call make_mesh(m%BladeBuoyLoad(k),n,k,.true.)
            m%BladeRootLoad(k)%Force=sentinel
            m%BladeRootLoad(k)%Moment=sentinel
            allocate(wind%Blade(k)%InflowVel(3,n))
            do j=1,n
               z=real(j+k,ReKi)
               y%BladeLoad(k)%Force(:,j)=o%scale*[z,-2.0_ReKi*k,real(j,ReKi)]
               y%BladeLoad(k)%Moment(:,j)=o%scale*[1.25_ReKi,0.5_ReKi,-z]
               m%BladeBuoyLoad(k)%Force(:,j)=-y%BladeLoad(k)%Force(:,j)
               m%BladeBuoyLoad(k)%Moment(:,j)=-y%BladeLoad(k)%Moment(:,j)
               wind%Blade(k)%InflowVel(:,j)=[z,2.0_ReKi,real(k,ReKi)]
               m%DisturbedInflow(:,j,k)=[z,-0.25_ReKi,real(-k,ReKi)]
               if (o%model==BEMMod_3D) then
                  m%orientationAnnulus(:,:,j,k)=transpose(turn)
               else
                  m%orientationAnnulus(:,:,j,k)=turn
               end if
               m%Cant(j,k)=-z/16
               m%SigmaCavit(j,k)=z/2
               m%SigmaCavitCrit(j,k)=z/4
               m%X(j,k)=z
               m%Y(j,k)=-2*z
               m%M(j,k)=3*z
               if (allocated(m%TwrClrnc)) m%TwrClrnc(j,k)=real(j,ReKi)
               if (allocated(m%GSClrnc)) m%GSClrnc(j,k)=real(n+1-j,ReKi)
               p%BEMT%chord(j,k)=z/4
               m%BEMT_y%Vrel(j,k)=z+1
               m%BEMT_y%phi(j,k)=real(j-5,ReKi)/2
               m%BEMT_y%axInduction(j,k)=z/32
               m%BEMT_y%tanInduction(j,k)=-z/64
               m%BEMT_y%Cl(j,k)=z/8
               m%BEMT_y%Cx(j,k)=z/16
               m%BEMT_y%Cy(j,k)=-z/16
               m%BEMT_y%Cm(j,k)=z/32
               m%BEMT_y%Cpmin(j,k)=-z/2
               do t=1,2
                  m%BEMT_u(t)%rLocal(j,k)=z+2*t
                  m%BEMT_u(t)%Vx(j,k)=z+t
                  m%BEMT_u(t)%Vy(j,k)=z-t
                  m%BEMT_u(t)%theta(j,k)=real(j-5,ReKi)*(-0.75_ReKi)*t
               end do
            end do
            m%BEMT_u(1)%psi_s(k)=-0.25_ReKi*k
            m%BEMT_u(2)%psi_s(k)=2.25_ReKi*Pi*k
            call MeshMapCreate(y%BladeLoad(k),m%HubLoad,m%B_L_2_H_P(k),status,message)
            call checked(status,message)
            call MeshMapCreate(y%BladeLoad(k),m%BladeRootLoad(k),m%B_L_2_R_P(k),status,message)
            call checked(status,message)
            if (allocated(m%B_L_2_H_P(k)%DisplacedPosition)) m%B_L_2_H_P(k)%DisplacedPosition=sentinel
            if (allocated(m%B_L_2_R_P(k)%DisplacedPosition)) m%B_L_2_R_P(k)%DisplacedPosition=sentinel
         end do
         if (o%wake==WakeMod_none) then
            m%BEMT_y%axInduction=0
            m%BEMT_y%tanInduction=0
         end if
         if (o%wake==WakeMod_FVW) call prepare_wings(f,b,n)
      end associate
   end subroutine

   subroutine interleave()
      type(fixture) :: a,b,c,d
      type(options) :: bem,fvw
      real(ReKi) :: previous(0:MaxOutPts)
      bem=options(blades=3,sample=2)
      fvw=options(blades=2,wake=WakeMod_FVW,rotor=2,scale=2.5_ReKi)
      call init(a,bem)
      call init(b,bem)
      call init(c,fvw)
      call init(d,fvw)
      call compare_call(a,b,bem)
      previous=a%m%AllOuts
      call compare_call(c,d,fvw)
      call bits(a%m%AllOuts,previous,'separate rotor state')
      call compare_call(a,b,bem)
      call bits(a%m%AllOuts,previous,'same-time rotor output')
      call release(a)
      call release(b)
      call release(c)
      call release(d)
   end subroutine

   subroutine prepare_wings(f,b,n)
      type(fixture),intent(inout)::f
      integer,intent(in)::b,n
      integer::k,j
      real(ReKi)::z
      associate(fp=>f%p_ad%FVW, fm=>f%m_ad%FVW, fy=>f%m_ad%FVW_y)
         allocate(fp%Bld2Wings(2,b),fp%W(2*b),fm%W(2*b),fy%W(2*b))
         do k=1,b
            fp%Bld2Wings(:,k)=[2*b+1-k,b+1-k]
         end do
         do k=1,2*b
            associate(w=>fm%W(k))
               allocate(fp%W(k)%chord_LL(n),fy%W(k)%Vind(3,n),w%BN_Vrel(n),w%BN_Re(n),w%BN_UrelWind_s(3,n), &
                        w%BN_AxInd(n),w%BN_TanInd(n),w%BN_alpha(n),w%PitchAndTwist(n),w%BN_phi(n),w%BN_Cpmin(n), &
                        w%BN_Cl(n),w%BN_Cd(n),w%BN_Cm(n),w%BN_Cx(n),w%BN_Cy(n))
               do j=1,n
                  z=real(10*k+j,ReKi)
                  fp%W(k)%chord_LL(j)=1+real(j,ReKi)/8
                  fy%W(k)%Vind(:,j)=[z,-z,z/2]
                  w%BN_Vrel(j)=z/4
                  w%BN_Re(j)=10000*z
                  w%BN_UrelWind_s(:,j)=[z,z/2,0.0_ReKi]
                  w%BN_AxInd(j)=z/256
                  w%BN_TanInd(j)=-z/512
                  w%BN_alpha(j)=-z/128
                  w%PitchAndTwist(j)=z/64
                  w%BN_phi(j)=z/32
                  w%BN_Cpmin(j)=-z/32
                  w%BN_Cl(j)=z/64
                  w%BN_Cd(j)=z/128
                  w%BN_Cm(j)=-z/64
                  w%BN_Cx(j)=z/128
                  w%BN_Cy(j)=-z/128
               end do
            end associate
         end do
      end associate
   end subroutine

   pure real(ReKi) function initial_channel(j)
      integer,intent(in)::j
      initial_channel=sentinel-real(j,ReKi)/4
   end function

   subroutine exercise(o)
      type(options),intent(in)::o
      type(fixture)::a,b
      real(ReKi)::prior(0:MaxOutPts)
      integer::iteration
      call init(a,o)
      call init(b,o)
      do iteration=1,merge(3,1,o%repeat)
         if (iteration>1) then
            prior=a%m%AllOuts
            call move_meshes(a,iteration)
            call move_meshes(b,iteration)
         end if
         call compare_call(a,b,o)
         if (iteration>1) call require(a%m%AllOuts(BPitch(1))==prior(BPitch(1)),'pitch on repeat')
      end do
      call release(a)
      call release(b)
   end subroutine

   subroutine move_meshes(f,iteration)
      type(fixture),intent(inout)::f
      integer,intent(in)::iteration
      integer::k
      do k=1,f%p%NumBlades
         f%u%BladeMotion(k)%TranslationDisp(1,:)=0.125_ReKi*iteration
         f%u%BladeRootMotion(k)%TranslationDisp(3,1)=-0.0625_ReKi*iteration
         f%y%BladeLoad(k)%RemapFlag=iteration==3
         f%m%BladeRootLoad(k)%RemapFlag=iteration==3
      end do
      f%u%HubMotion%TranslationDisp(1,1)=0.125_ReKi
      f%m%HubLoad%RemapFlag=iteration==3
   end subroutine

   subroutine compare_call(a,b,o)
      type(fixture),intent(inout)::a,b
      type(options),intent(in)::o
      integer::sa,sb,k,j,iw
      character(ErrMsgLen)::ma,mb
      real(ReKi)::expected(3)
      sa=-1
      sb=-2
      ma='candidate sentinel'
      mb='reference sentinel'
      call candidate(a%p,a%p_ad,a%u,a%inflow,a%x,a%m,a%m_ad,a%y,a%other,a%xd,o%sample,o%rotor,sa,ma)
      call oracle(b%p,b%p_ad,b%u,b%inflow,b%x,b%m,b%m_ad,b%y,b%other,b%xd,o%sample,o%rotor,sb,mb)
      call require(sa==sb.and.sa==ErrID_None.and.ma==mb.and.ma=='','status or message')
      call require(lbound(a%m%AllOuts,1)==0.and.ubound(a%m%AllOuts,1)==MaxOutPts,'AllOuts bounds')
      call bits(a%m%AllOuts,b%m%AllOuts,'AllOuts')
      call require(all(shape(a%m%Vind_i)==shape(b%m%Vind_i)),'Vind_i shape')
      call bits(reshape(a%m%Vind_i,[size(a%m%Vind_i)]),reshape(b%m%Vind_i,[size(b%m%Vind_i)]),'Vind_i')
      call compare_mesh(a%m%HubLoad,b%m%HubLoad,'hub destination')
      do k=1,o%blades
         call compare_mesh(a%m%BladeRootLoad(k),b%m%BladeRootLoad(k),'root destination')
         call compare_map(a%m%B_L_2_H_P(k),b%m%B_L_2_H_P(k),'hub map')
         call compare_map(a%m%B_L_2_R_P(k),b%m%B_L_2_R_P(k),'root map')
         call compare_mesh(a%y%BladeLoad(k),b%y%BladeLoad(k),'input blade load')
         do j=1,nodes
            expected=o%scale*[real(j+k,ReKi),-2.0_ReKi*k,real(j,ReKi)]
            call bits(a%y%BladeLoad(k)%Force(:,j),expected,'input force sentinel')
            call bits(a%y%BladeLoad(k)%Moment(:,j),o%scale*[1.25_ReKi,0.5_ReKi,-real(j+k,ReKi)],'input moment')
         end do
      end do
      call require(all(a%y%WriteOutput==sentinel).and.all(b%y%WriteOutput==sentinel),'caller WriteOutput changed')
      call require(a%p%NumBlades==o%blades.and.a%p%NBlOuts==o%blade_out.and.a%p%NTwOuts==o%tower_out, &
                   'input counts changed')
      call require(a%p_ad%Wake_Mod==o%wake.and.a%other%BEMT%DBEMT%tau1==1.75_ReKi,'input state changed')
      call require(all(a%inflow%Tower%InflowVel==b%inflow%Tower%InflowVel),'input inflow changed')
      call require(all(a%m%AllOuts(BPitch)==initial_pitch()),'pitch sentinel')
      call require(a%m%AllOuts(0)==initial_channel(0),'slot zero')
      if (o%tower_out==0) call require(a%m%AllOuts(TwNVrel(1))==initial_channel(TwNVrel(1)),'tower guard')
      if (o%tower_out>0) then
         call require(a%m%AllOuts(TwNVrel(1))==4.0_ReKi,'tower gather sentinel')
         call bits(a%m%AllOuts(TwNVUnd(:,1)),[-1.25_ReKi,6.0_ReKi,-3.0_ReKi],'tower rotated wind')
      end if
      if (.not.o%tail) call require(a%m%AllOuts(TFRe)==initial_channel(TFRe),'tail guard')
      if (o%tail) call require(a%m%AllOuts(TFRe)==1000,'tail value')
      if (.not.o%mhk) call require(a%m%AllOuts(HbFbx)==initial_channel(HbFbx),'buoyancy guard')
      if (o%mhk) call require(a%m%AllOuts(HbFbx)==4,'hub buoyancy rotation')
      if (o%mhk.or.o%drag) call require(a%m%AllOuts(NcFxi)==12,'nacelle total')
      if (.not.o%mhk.and..not.o%drag) call require(a%m%AllOuts(NcFxi)==initial_channel(NcFxi),'nacelle total guard')
      if (o%blades>0) then
         expected=0.0_ReKi
         do k=1,o%blades
            expected=expected+(nodes-1)*o%scale*[real(k,ReKi)+(nodes+1)/2.0_ReKi, &
                                                 -2.0_ReKi*k,(nodes+1)/2.0_ReKi]
         end do
         if (o%mhk) expected=expected+[4.0_ReKi,3.0_ReKi,-2.0_ReKi]
         call require(all(abs(a%m%AllOuts([RtAeroFxi,RtAeroFyi,RtAeroFzi])-expected) <= &
                          32*epsilon(1.0_ReKi)*max(abs(expected),1.0_ReKi)),'analytic integrated force')
      else
         call require(a%m%AllOuts(RtArea)==0.and.a%m%AllOuts(RtSpeed)==0,'zero-blade radius or speed')
      end if
      if (abs(o%axial)<0.04_ReKi.or.o%blades==0) then
         call bits(a%m%AllOuts([RtAeroCp,RtAeroCq,RtAeroCt]),[0.0_ReKi,0.0_ReKi,0.0_ReKi],'zero rotor coefficients')
      else
         call require(any(a%m%AllOuts([RtAeroCp,RtAeroCq,RtAeroCt])/=0),'nonzero rotor coefficients')
      end if
      if (o%blades>3) call require(all(a%m%Vind_i(:,:,4:)==sentinel),'per-blade induced velocity tail')
      if (o%blades>0.and.o%blade_out>0) then
         select case(o%clearance)
         case(0)
            call require(a%m%AllOuts(BNClrnc(1,1))==initial_channel(BNClrnc(1,1)),'clearance guard')
         case(1)
            call require(a%m%AllOuts(BNClrnc(1,1))==nodes,'tower clearance')
         case(2,3)
            call require(a%m%AllOuts(BNClrnc(1,1))==1,'support clearance minimum')
            if (o%clearance==3.and.o%blade_out>1) call require(a%m%AllOuts(BNClrnc(2,1))==1,'tower minimum')
         end select
      end if
      if (o%wake==WakeMod_FVW) then
         call require(a%m%AllOuts(DBEMTau1)==0,'FVW DBEMT slot')
         if (EqualRealNos(real(o%axial,SiKi),0.0_SiKi)) call require(a%m%AllOuts(RtTSR)==0,'FVW small axial guard')
         if (o%blades>0) then
            iw=a%p_ad%FVW%Bld2Wings(o%rotor,1)
            call bits(a%m%Vind_i(:,nodes,1),a%m_ad%FVW_y%W(iw)%Vind(:,nodes),'FVW wing gather')
         end if
      else if (o%blades>0) then
         call require(a%m%AllOuts(DBEMTau1)==1.75_ReKi,'BEMT DBEMT slot')
         call require(a%m%AllOuts(RtTSR)==real(4+o%sample,ReKi),'BEMT input sample')
         call require(a%m%AllOuts(BAzimuth(1))>=0.and.a%m%AllOuts(BAzimuth(1))<360,'azimuth wrap')
         if (o%wake==WakeMod_none) call require(all(a%m%Vind_i(:,:,:min(o%blades,3))==0),'no-wake induction')
      else
         call require(a%m%AllOuts(DBEMTau1)==0.and.a%m%AllOuts(RtTSR)==0,'zero blade BEMT outputs')
      end if
   end subroutine

   pure function initial_pitch() result(values)
      real(ReKi)::values(size(BPitch))
      integer::j
      do j=1,size(BPitch)
         values(j)=initial_channel(BPitch(j))
      end do
   end function

   subroutine compare_mesh(a,b,label)
      type(MeshType),intent(in)::a,b
      character(*),intent(in)::label
      call require(a%NNodes==b%NNodes.and.(a%Committed.eqv.b%Committed),label//' mesh structure')
      call require(associated(a%RemapFlag).eqv.associated(b%RemapFlag),label//' remap association')
      if (associated(a%RemapFlag)) call require(a%RemapFlag.eqv.b%RemapFlag,label//' remap')
      call compare_real2(a%Force,b%Force,label//' forces')
      call compare_real2(a%Moment,b%Moment,label//' moments')
      call require(allocated(a%TranslationDisp).eqv.allocated(b%TranslationDisp),label//' displacement allocation')
      if (allocated(a%TranslationDisp)) then
         call require(all(shape(a%TranslationDisp)==shape(b%TranslationDisp)),label//' displacement shape')
         call bits8(reshape(a%TranslationDisp,[size(a%TranslationDisp)]), &
                    reshape(b%TranslationDisp,[size(b%TranslationDisp)]),label//' displacements')
      end if
   end subroutine

   subroutine compare_real2(a,b,label)
      real(ReKi),allocatable,intent(in)::a(:,:),b(:,:)
      character(*),intent(in)::label
      call require(allocated(a).eqv.allocated(b),label//' allocated')
      if (.not.allocated(a)) return
      call require(all(lbound(a)==lbound(b)).and.all(ubound(a)==ubound(b)),label//' bounds')
      call bits(reshape(a,[size(a)]),reshape(b,[size(b)]),label)
   end subroutine

   subroutine compare_map(a,b,label)
      type(MeshMapType),intent(in)::a,b
      character(*),intent(in)::label
      call compare_map_entries(a%MapLoads,b%MapLoads,label//' loads')
      call compare_map_entries(a%MapMotions,b%MapMotions,label//' motions')
      call compare_map_entries(a%MapSrcToAugmt,b%MapSrcToAugmt,label//' augmented mapping',augmented=.true.)
      call compare_mesh(a%Augmented_Ln2_Src,b%Augmented_Ln2_Src,label//' augmented mesh')
      call compare_mesh(a%Lumped_Points_Src,b%Lumped_Points_Src,label//' lumped mesh')
      call require(allocated(a%DisplacedPosition).eqv.allocated(b%DisplacedPosition),label//' displaced allocation')
      if (allocated(a%DisplacedPosition)) then
         call require(all(shape(a%DisplacedPosition)==shape(b%DisplacedPosition)),label//' displaced shape')
         call bits8(reshape(a%DisplacedPosition,[size(a%DisplacedPosition)]), &
                    reshape(b%DisplacedPosition,[size(b%DisplacedPosition)]),label//' displaced')
      end if
   end subroutine

   subroutine compare_map_entries(a,b,label,augmented)
      type(MapType),allocatable,intent(in)::a(:),b(:)
      character(*),intent(in)::label
      logical,intent(in),optional::augmented
      integer::i
      call require(allocated(a).eqv.allocated(b),label//' map allocation')
      if (.not.allocated(a)) return
      call require(lbound(a,1)==lbound(b,1).and.ubound(a,1)==ubound(b,1),label//' map bounds')
      do i=lbound(a,1),ubound(a,1)
         call require(a(i)%OtherMesh_Element==b(i)%OtherMesh_Element,label//' map index')
         if (present(augmented)) then
            if (augmented) call bits8(a(i)%shape_fn,b(i)%shape_fn,label//' shape functions')
         else
            call bits8([a(i)%distance],[b(i)%distance],label//' map distance')
            call bits8(a(i)%couple_arm,b(i)%couple_arm,label//' couple arm')
         end if
         ! Compare the initialized fields for each mapping variant.
      end do
   end subroutine

   subroutine release(f)
      type(fixture),intent(inout)::f
      integer::status
      character(ErrMsgLen)::message
      call AD_DestroyRotMiscVarType(f%m,status,message)
      call checked(status,message)
      call AD_DestroyRotOutputType(f%y,status,message)
      call checked(status,message)
      call AD_DestroyRotInputType(f%u,status,message)
      call checked(status,message)
      ! The remaining fixture fields contain only allocatables and null pointers.
   end subroutine
end program

program replay_cpu
   use NWTC_Library, only: NWTC_Init, ErrMsgLen
   use BEMTUnCoupled, only: b0=>inductionFactors0, b2=>inductionFactors2
   use BEMTUnCoupled_ref, only: r0=>inductionFactors0, r2=>inductionFactors2
   use DBEMT_Types
   use DBEMT, only: step=>DBEMT_UpdateStates
   use DBEMT_ref, only: ref=>DBEMT_UpdateStates
   implicit none
   type(DBEMT_InputType) :: u(2)
   type(DBEMT_ParameterType) :: p
   type(DBEMT_ContinuousStateType) :: x
   type(DBEMT_OtherStateType) :: state
   type(DBEMT_MiscVarType) :: misc
   integer :: count,i,j,k,fd,pair,side,reps
   integer(8) :: start,finish,rate
   real(8), allocatable :: inputs(:,:),outputs(:,:)
   real(8) :: y(25),ns(0:1)
   character(1024) :: file
   character(5) :: tag
   logical :: db

   call NWTC_Init()
   call get_command_argument(1,file)
   if(file=='--helpers') then
      call time_helpers()
      stop
   end if
   count=command_argument_count()-1
   if(count<1) error stop 'No records'
   call get_command_argument(1,tag)
   if(tag/='db_' .and. tag/='bem0_' .and. tag/='bem2_') error stop 'Unknown capture type'
   db=tag=='db_'
   allocate(inputs(40,count),outputs(25,count))
   allocate(u(1)%element(1,1),u(2)%element(1,1),p%spanRatio(1,1),x%element(1,1))
   allocate(state%n(1,1),state%areStatesInitialized(1,1))
   do j=1,4
      allocate(state%xdot(j)%element(1,1))
   end do
   do i=1,count
      call get_command_argument(i+1,file)
      open(newunit=fd,file=file,status='old',access='stream',form='unformatted',action='read')
      call vector('inputs',inputs(:,i))
      call vector('outputs',outputs(:,i))
      close(fd)
      if(inputs(1,i)/=inputs(1,1)) error stop 'Mixed routines or modes'
      if(db .and. (inputs(1,i)<1 .or. inputs(1,i)>3)) error stop 'Invalid mode'
      if(.not.db .and. inputs(1,i)/=merge(0,2,tag=='bem0_')) error stop 'Invalid BEM model'
      do side=0,1
         call invoke(inputs(:,i),side,y)
         if(any(transfer(y,[0_8])/=transfer(outputs(:,i),[0_8]))) then
            print *,trim(file),side
            do j=1,25
               if(transfer(y(j),0_8)/=transfer(outputs(j,i),0_8)) print *,j,y(j),outputs(j,i)
            end do
            error stop 'Captured output mismatch'
         end if
      end do
   end do
   print *, 'PASS ',tag,int(inputs(1,1)),count,trim(file)
   reps=max(1,merge(200000,3000000,db)/count)
   call system_clock(count_rate=rate)
   do pair=0,8
      do j=0,1
         side=mod(j+pair,2)
         call system_clock(start)
         do k=1,reps
            do i=1,count
               call invoke(inputs(:,i),side,y)
            end do
         end do
         call system_clock(finish)
         ns(side)=1d9*(finish-start)/rate/(count*reps)
      end do
      print '(a,1x,i0,3(1x,f12.4))','pair',pair,ns,ns(1)/ns(0)
   end do
contains
   subroutine vector(label,v)
      character(*) :: label
      real(8) :: v(:)
      character(len(label)) :: name
      character(2) :: kind
      integer :: length,rank,n
      read(fd) length,name,kind,rank,n
      if(length/=len(label).or.name/=label.or.kind/='r8'.or.rank/=1.or.n/=size(v)) error stop 'Bad record'
      read(fd) v
   end subroutine

   subroutine invoke(a,variant,z)
      real(8),intent(in) :: a(40)
      real(8),intent(out) :: z(25)
      integer,intent(in) :: variant
      integer :: h,status
      logical :: valid
      character(ErrMsgLen) :: msg
      z=0
      if(db) then
         p%DBEMT_Mod=int(a(1))
         p%dt=a(2)
         p%tau1_const=a(3)
         p%k_0ye=a(4)
         p%spanRatio(1,1)=a(9)
         u(1)%R_disk=a(10)
         u(1)%AxInd_disk=a(11)
         u(1)%Un_disk=a(12)
         u(1)%element(1,1)%vind_s=a(13:14)
         u(1)%element(1,1)%spanRatio=a(15)
         u(2)%element(1,1)%vind_s=a(16:17)
         u(2)%element(1,1)%spanRatio=a(18)
         misc%FirstWarn_tau1=a(19)>0
         state%areStatesInitialized(1,1)=a(20)>0
         x%element(1,1)%vind=a(21:22)
         x%element(1,1)%vind_1=a(23:24)
         if(p%DBEMT_Mod==3) then
            state%n(1,1)=int(a(10))
            do h=1,4
               state%xdot(h)%element(1,1)%vind=a(21+4*h:22+4*h)
               state%xdot(h)%element(1,1)%vind_1=a(23+4*h:24+4*h)
            end do
         end if
         if(variant==0) then
            call ref(1,1,a(5),int(a(6)),u,a(7:8),p,x,state,misc,status,msg)
         else
            call step(1,1,a(5),int(a(6)),u,a(7:8),p,x,state,misc,status,msg)
         end if
         z(1:8)=[x%element(1,1)%vind,x%element(1,1)%vind_1,state%tau1,state%tau2,real(status,8),merge(1d0,0d0,misc%FirstWarn_tau1)]
         if(p%DBEMT_Mod==3) then
            z(9)=state%n(1,1)
            do h=1,4
               z(6+4*h:9+4*h)=[state%xdot(h)%element(1,1)%vind,state%xdot(h)%element(1,1)%vind_1]
            end do
         end if
         return
      end if
      if(a(1)==0) then
         if(variant==0) then
            call r0(int(a(2)),a(3),a(4),a(5),a(6),a(7),a(8),a(9),a(10),a(17)>0,z(1),z(2),z(3),valid,z(4),z(5))
         else
            call b0(int(a(2)),a(3),a(4),a(5),a(6),a(7),a(8),a(9),a(10),a(17)>0,z(1),z(2),z(3),valid,z(4),z(5))
         end if
      else
         if(variant==0) then
            call r2(int(a(11)),int(a(2)),a(3),a(4),a(5),a(6),a(7),a(8),a(9),a(12),a(13),a(10),a(14),a(17)>0, &
                    z(1),z(2),z(3),a(15)>0,a(16),valid,z(4),z(5))
         else
            call b2(int(a(11)),int(a(2)),a(3),a(4),a(5),a(6),a(7),a(8),a(9),a(12),a(13),a(10),a(14),a(17)>0, &
                    z(1),z(2),z(3),a(15)>0,a(16),valid,z(4),z(5))
         end if
      end if
      z(6)=merge(1d0,0d0,valid)
   end subroutine
end program

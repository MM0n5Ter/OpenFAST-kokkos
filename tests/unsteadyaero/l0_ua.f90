! Frozen-module differential oracle for UA. This is a test harness, not a port.
! Data flow follows UnsteadyAero_Driver.f90: output(t), then update(t -> t+dt).
module l0_ua_support
  use iso_fortran_env, only: int64
  use, intrinsic :: ieee_arithmetic, only: ieee_is_finite
  use NWTC_Library
  use AirfoilInfo
  use UnsteadyAero_Types
  use UnsteadyAero_ref, only: ref_init=>UA_Init, ref_output=>UA_CalcOutput, &
    ref_all_nodes=>UA_InitStates_AllNodes, ref_min=>UA_u_min, ref_update=>UA_UpdateStates, ref_reinit=>UA_ReInit, ref_end=>UA_End, ref_derivative=>UA_CalcContStateDeriv
  use UnsteadyAero, only: cur_init=>UA_Init, cur_output=>UA_CalcOutput, &
    cur_all_nodes=>UA_InitStates_AllNodes, cur_min=>UA_u_min, cur_update=>UA_UpdateStates, cur_reinit=>UA_ReInit, cur_end=>UA_End, cur_derivative=>UA_CalcContStateDeriv
  implicit none
  integer, parameter :: steps=240, checkpoint=64, replay_end=96
  integer, parameter :: init_call=1, output_call=2, update_call=3, reinit_call=4, derivative_call=5
  character(10), parameter :: call_names(5)=[character(10) :: 'Init','Output','Update','ReInit','Derivative']
  real(DbKi), parameter :: dt=1.0_DbKi/120.0_DbKi
  type :: error_observations
    integer(IntKi) :: status(size(call_names))=ErrID_None
    character(ErrMsgLen) :: message(size(call_names))=''
  end type
  type :: context
    type(UA_ParameterType) :: p
    type(UA_ElementContinuousStateType) :: derivative
    type(UA_ContinuousStateType) :: x
    type(UA_DiscreteStateType) :: xd
    type(UA_OtherStateType) :: other
    type(UA_MiscVarType) :: m
    type(UA_OutputType) :: y
    type(UA_InputType) :: u(3)
    type(error_observations) :: errors
    logical :: reference=.true.
  end type
contains
  subroutine checked(status,message,where)
    integer(IntKi), intent(in) :: status
    character(*), intent(in) :: message,where
    if (status >= AbortErrLev) then
      write(*,'(A)') 'FAIL '//trim(where)//': '//trim(message)
      error stop 1
    endif
  end subroutine

  subroutine load_airfoil(filename,model,af,table_mode)
    character(*), intent(in) :: filename
    integer, intent(in) :: model
    type(AFI_ParameterType), intent(out) :: af(1)
    integer, optional, intent(in) :: table_mode
    type(AFI_InitInputType) :: init
    integer(IntKi) :: status
    character(ErrMsgLen) :: message
    init%InCol_Alfa=1; init%InCol_Cl=2; init%InCol_Cd=3; init%InCol_Cm=4
    init%InCol_Cpmin=0; init%AFTabMod=AFITable_1; init%UAMod=model
    if(present(table_mode)) init%AFTabMod=table_mode
    init%FileName=filename
    call AFI_Init(init,af(1),status,message,0)
    call checked(status,message,'AFI_Init')
    call AFI_DestroyInitInput(init,status,message)
    call checked(status,message,'AFI_DestroyInitInput')
  end subroutine

  subroutine init_context(c,reference,model,af,shed_effect,method,expect_fatal,lookup,geometry)
    type(context), intent(out) :: c
    logical, intent(in) :: reference
    integer, intent(in) :: model
    type(AFI_ParameterType), intent(in) :: af(1)
    logical, optional, intent(in) :: shed_effect,expect_fatal,lookup
    integer, optional, intent(in) :: method
    integer, optional, intent(in) :: geometry(2)
    type(UA_InitInputType) :: init
    type(UA_InitOutputType) :: initout
    integer(IntKi) :: status,i,j
    integer(IntKi), allocatable :: indices(:,:)
    character(ErrMsgLen) :: message
    c%reference=reference
    c%derivative%x=0
    init%dt=dt; init%nNodesPerBlade=1; init%numBlades=1; init%UAMod=model
    init%a_s=340.29_ReKi; init%Flookup=.true.; init%ShedEffect=.true.
    if(present(shed_effect)) init%ShedEffect=shed_effect
    init%WrSum=.false.; init%UA_OUTS=1; init%OutRootName='l0_ua'
    init%d_34_to_ac=0.5_ReKi; init%integrationMethod=UA_Method_ABM4
    if(present(method)) init%integrationMethod=method
    if(present(lookup)) init%Flookup=lookup
    if(present(geometry)) then
      init%nNodesPerBlade=geometry(1); init%numBlades=geometry(2)
    endif
    allocate(init%c(init%nNodesPerBlade,init%numBlades),indices(init%nNodesPerBlade,init%numBlades))
    allocate(init%UAOff_innerNode(init%numBlades),init%UAOff_outerNode(init%numBlades))
    do j=1,init%numBlades
      do i=1,init%nNodesPerBlade
        init%c(i,j)=3.5_ReKi+0.2_ReKi*(i-1)+0.35_ReKi*(j-1)
      enddo
    enddo
    init%UAOff_innerNode=0; init%UAOff_outerNode=init%nNodesPerBlade+1
    indices=1
    call set_inputs(c,1,0.0_ReKi,2.0_ReKi)
    if(reference) then
      call ref_init(init,c%u(2),c%p,c%x,c%xd,c%other,c%y,c%m,dt,af,indices,initout,status,message)
    else
      call cur_init(init,c%u(2),c%p,c%x,c%xd,c%other,c%y,c%m,dt,af,indices,initout,status,message)
    endif
    c%errors%status(init_call)=status
    c%errors%message(init_call)=message
    if(present(expect_fatal)) then
      if(.not.expect_fatal.or.status<AbortErrLev) error stop 'expected initialization rejection'
    else
      call checked(status,message,'UA_Init')
      if(c%p%UAMod/=model) error stop 'model changed at initialization'
      if(model/=0.and.any(c%p%UA_off_forGood)) error stop 'requested UA model is not active'
    endif
    call UA_DestroyInitInput(init,status,message)
    call checked(status,message,'UA_DestroyInitInput')
    call UA_DestroyInitOutput(initout,status,message)
    call checked(status,message,'UA_DestroyInitOutput')
  end subroutine

  subroutine set_inputs(c,n,phase,amplitude)
    type(context), intent(inout) :: c
    integer, intent(in) :: n
    real(ReKi), intent(in) :: phase,amplitude
    integer :: k
    real(DbKi) :: t
    real(ReKi) :: angle,speed,omega
    do k=1,3
      t=real(n-k+1,DbKi)*dt ! input(1)=t+dt, input(2)=t, input(3)=t-dt
      angle=(7.5_ReKi+amplitude*sin(real(TwoPi_R8*t,ReKi)+phase))*D2R
      speed=40.0_ReKi+3.0_ReKi*sin(real(0.5_DbKi*TwoPi_R8*t,ReKi)+phase)
      omega=amplitude*real(TwoPi_R8,ReKi)*cos(real(TwoPi_R8*t,ReKi)+phase)*D2R
      c%u(k)%U=speed
      c%u(k)%alpha=angle
      c%u(k)%Re=speed*3.5_ReKi/1.464e-5_ReKi
      c%u(k)%UserProp=0.0_ReKi
      c%u(k)%omega=omega
      c%u(k)%v_ac=[sin(angle)*speed,cos(angle)*speed]
    enddo
  end subroutine

  subroutine observe_output(c,i,j,t,af)
    type(context), intent(inout) :: c
    integer, intent(in) :: i,j
    real(DbKi), intent(in) :: t
    type(AFI_ParameterType), intent(in) :: af(1)
    integer(IntKi) :: status
    character(ErrMsgLen) :: message
    if(c%reference) then
      call ref_output(i,j,t,c%u(2),c%p,c%x,c%xd,c%other,af(1),c%y,c%m,status,message)
    else
      call cur_output(i,j,t,c%u(2),c%p,c%x,c%xd,c%other,af(1),c%y,c%m,status,message)
    endif
    c%errors%status(output_call)=status
    c%errors%message(output_call)=message
  end subroutine

  subroutine advance(c,n,af,phase,amplitude,fixed_speed,station,table_coordinates)
    type(context), intent(inout) :: c
    integer, intent(in) :: n
    type(AFI_ParameterType), intent(in) :: af(1)
    real(ReKi), intent(in) :: phase,amplitude
    real(ReKi), optional, intent(in) :: fixed_speed
    integer, optional, intent(in) :: station(2)
    real(ReKi), optional, intent(in) :: table_coordinates(3)
    integer :: k,i,j
    real(DbKi) :: t,times(3)
    integer(IntKi) :: status
    character(ErrMsgLen) :: message
    call set_inputs(c,n,phase,amplitude)
    i=1; j=1
    if(present(station)) then
      i=station(1); j=station(2)
      c%u%Re=c%u%U*c%p%c(i,j)/1.464e-5_ReKi
    endif
    if(present(fixed_speed)) then
      do k=1,size(c%u)
        c%u(k)%U=fixed_speed
        c%u(k)%Re=abs(fixed_speed)*3.5_ReKi/1.464e-5_ReKi
        c%u(k)%v_ac=[sin(c%u(k)%alpha),cos(c%u(k)%alpha)]*fixed_speed
      enddo
    endif
    if(present(table_coordinates)) then
      if(af(1)%AFTabMod==AFITable_2Re) then
        c%u%Re=table_coordinates
      else
        c%u%UserProp=table_coordinates
      endif
    endif
    t=real(n-1,DbKi)*dt
    times=[t+dt,t,t-dt]
    call observe_output(c,i,j,t,af)
    call checked(c%errors%status(output_call),c%errors%message(output_call),'UA_CalcOutput')
    if(c%p%UAMod>=4.and.c%p%UAMod<=6.and.n>1) then
      if(c%reference) then
        call ref_derivative(i,j,t,c%u(2),c%p,c%x%element(i,j),c%other,af(1),c%m,c%derivative,status,message)
      else
        call cur_derivative(i,j,t,c%u(2),c%p,c%x%element(i,j),c%other,af(1),c%m,c%derivative,status,message)
      endif
      c%errors%status(derivative_call)=status
      c%errors%message(derivative_call)=message
      call checked(status,message,'UA_CalcContStateDeriv')
    endif
    if(c%reference) then
      call ref_update(i,j,t,n,c%u,times,c%p,c%x,c%xd,c%other,af(1),c%m,status,message)
    else
      call cur_update(i,j,t,n,c%u,times,c%p,c%x,c%xd,c%other,af(1),c%m,status,message)
    endif
    c%errors%status(update_call)=status
    c%errors%message(update_call)=message
    call checked(status,message,'UA_UpdateStates')
  end subroutine

  logical function equal_errors(a,b)
    type(error_observations), intent(in) :: a,b
    ! Each call has its own slot: an Update success must not erase an Output
    ! warning, nor may later calls hide Init/ReInit status or text changes.
    equal_errors=all(a%status==b%status).and.all(a%message==b%message)
  end function

  subroutine compare_errors(a,b,label,n)
    type(error_observations), intent(in) :: a,b
    character(*), intent(in) :: label
    integer, intent(in) :: n
    integer :: k
    if(equal_errors(a,b)) return
    do k=1,size(call_names)
      if(a%status(k)==b%status(k).and.a%message(k)==b%message(k)) cycle
      write(*,'(A,A,A,I0,A,A)') 'FAIL ',trim(label),' step=',n,' call=',trim(call_names(k))
      write(*,'(A,I0,A,I0)') '  status(ref)=',a%status(k),' status(current)=',b%status(k)
      write(*,'(A)') '  message(ref)='//trim(a%message(k))
      write(*,'(A)') '  message(current)='//trim(b%message(k))
      exit
    enddo
    error stop 1
  end subroutine

  logical function equal_values(a,b)
    real(DbKi), intent(in) :: a(:),b(:)
    equal_values=.false.
    if(size(a)/=size(b)) return
    if(.not.all(ieee_is_finite(a)).or..not.all(ieee_is_finite(b))) return
    equal_values=all(transfer(a,[0_int64],size(a))==transfer(b,[0_int64],size(b)))
  end function

  subroutine compare(a,b,label,n)
    real(DbKi), intent(in) :: a(:),b(:)
    character(*), intent(in) :: label
    integer, intent(in) :: n
    integer :: k
    if(equal_values(a,b)) return
    write(*,'(A,A,A,I0,A,I0,A,I0)') 'FAIL ',trim(label),' step=',n,' size(ref)=',size(a),' size(current)=',size(b)
    if(size(a)==size(b)) then
      do k=1,size(a)
        if(.not.equal_values(a(k:k),b(k:k))) then
          write(*,'(A,I0,A,ES24.16,A,ES24.16)') '  observable index=',k,' ref=',a(k),' current=',b(k)
          exit
        endif
      enddo
    endif
    error stop 1
  end subroutine

  subroutine copy_context(src,dst)
    type(context), intent(in) :: src
    type(context), intent(inout) :: dst
    integer(IntKi) :: status
    character(ErrMsgLen) :: message
    dst%reference=src%reference; dst%u=src%u; dst%errors=src%errors; dst%derivative=src%derivative
    call UA_CopyParam(src%p,dst%p,MESH_NEWCOPY,status,message); call checked(status,message,'copy p')
    call UA_CopyContState(src%x,dst%x,MESH_NEWCOPY,status,message); call checked(status,message,'copy x')
    call UA_CopyDiscState(src%xd,dst%xd,MESH_NEWCOPY,status,message); call checked(status,message,'copy xd')
    call UA_CopyOtherState(src%other,dst%other,MESH_NEWCOPY,status,message); call checked(status,message,'copy other')
    call UA_CopyMisc(src%m,dst%m,MESH_NEWCOPY,status,message); call checked(status,message,'copy misc')
    call UA_CopyOutput(src%y,dst%y,MESH_NEWCOPY,status,message); call checked(status,message,'copy output')
  end subroutine

  subroutine reinit(c)
    type(context), intent(inout) :: c
    integer(IntKi) :: status
    character(ErrMsgLen) :: message
    if(c%reference) then
      call ref_reinit(c%p,c%x,c%xd,c%other,c%m,status,message)
    else
      call cur_reinit(c%p,c%x,c%xd,c%other,c%m,status,message)
    endif
    c%derivative%x=0
    c%errors%status(derivative_call)=ErrID_None
    c%errors%message(derivative_call)=''
    c%errors%status(reinit_call)=status
    c%errors%message(reinit_call)=message
    call checked(status,message,'UA_ReInit')
  end subroutine

  subroutine destroy(c)
    type(context), intent(inout) :: c
    integer(IntKi) :: status
    character(ErrMsgLen) :: message
    if(c%reference) then
      call ref_end(c%p)
    else
      call cur_end(c%p)
    endif
    call UA_DestroyParam(c%p,status,message); call checked(status,message,'destroy p')
    call UA_DestroyContState(c%x,status,message); call checked(status,message,'destroy x')
    call UA_DestroyDiscState(c%xd,status,message); call checked(status,message,'destroy xd')
    call UA_DestroyOtherState(c%other,status,message); call checked(status,message,'destroy other')
    call UA_DestroyMisc(c%m,status,message); call checked(status,message,'destroy misc')
    call UA_DestroyOutput(c%y,status,message); call checked(status,message,'destroy output')
  end subroutine

  subroutine history(af,model,second_ref,amplitude,shed_effect,method)
    type(AFI_ParameterType), intent(in) :: af(1)
    integer, intent(in) :: model
    integer, optional, intent(in) :: method
    logical, intent(in) :: second_ref
    logical, optional, intent(in) :: shed_effect
    real(ReKi), intent(in) :: amplitude
    type(context) :: a,b,saved_a,saved_b
    type(error_observations), allocatable :: expected_errors(:)
    real(DbKi), allocatable :: av(:),bv(:),expected(:,:)
    integer :: n
    call init_context(a,.true.,model,af,shed_effect,method)
    call init_context(b,second_ref,model,af,shed_effect,method)
    call compare_errors(a%errors,b%errors,'init',0)
    allocate(expected_errors(steps))
    do n=1,steps
      call advance(a,n,af,0.0_ReKi,amplitude)
      call advance(b,n,af,0.0_ReKi,amplitude)
      av=snapshot(a); bv=snapshot(b)
      call compare(av,bv,'history',n)
      call compare_errors(a%errors,b%errors,'history',n)
      if(.not.allocated(expected)) allocate(expected(size(av),steps))
      expected(:,n)=av
      expected_errors(n)=a%errors
      if(n==checkpoint) then
        call copy_context(a,saved_a); call copy_context(b,saved_b)
      endif
    enddo
    ! Restore both independently with generated Copy* APIs and replay a suffix.
    call copy_context(saved_a,a); call copy_context(saved_b,b)
    do n=checkpoint+1,replay_end
      call advance(a,n,af,0.0_ReKi,amplitude); call advance(b,n,af,0.0_ReKi,amplitude)
      av=snapshot(a); bv=snapshot(b)
      call compare(expected(:,n),av,'state_restore/ref',n)
      call compare(expected(:,n),bv,'state_restore/current',n)
      call compare_errors(expected_errors(n),a%errors,'state_restore/ref',n)
      call compare_errors(expected_errors(n),b%errors,'state_restore/current',n)
    enddo
    call reinit(a); call reinit(b)
    call compare_errors(a%errors,b%errors,'reinit',0)
    do n=1,steps
      call advance(a,n,af,0.0_ReKi,amplitude); call advance(b,n,af,0.0_ReKi,amplitude)
      av=snapshot(a); bv=snapshot(b)
      call compare(expected(:,n),av,'reinit/ref',n)
      call compare(expected(:,n),bv,'reinit/current',n)
      call compare_errors(expected_errors(n),a%errors,'reinit/ref',n)
      call compare_errors(expected_errors(n),b%errors,'reinit/current',n)
    enddo
    write(*,'(A,I0,A,F5.1,A,I0,A,L1,A,L1,A,I0)') 'PASS history model=',model,' amplitude=',amplitude, &
      ' method=',a%p%integrationMethod,' shed=',a%p%ShedEffect,' second_ref=',second_ref,' steps=',steps
    call destroy(a); call destroy(b); call destroy(saved_a); call destroy(saved_b)
  end subroutine

  subroutine input_history(af,model)
    type(AFI_ParameterType), intent(in) :: af(1)
    integer, intent(in) :: model
    real(DbKi), parameter :: times(4)=[3*dt,2*dt,dt,0.0_DbKi]
    integer :: k
    do k=1,3
      call probe(k,times(:k),'')
    enddo
    call probe(2,times(:1),'size(t) must equal size(u)')
    call probe(0,times(:0),'size(u) must be less than 4')
    call probe(4,times,'size(u) must be less than 4')
    call probe(2,[dt,dt],'t(1) must not equal t(2)')
    call probe(3,[dt,dt,0.0_DbKi],'t(1) must not equal t(2)')
    call probe(3,[dt,0.0_DbKi,0.0_DbKi],'t(2) must not equal t(3)')
    call probe(3,[dt,0.0_DbKi,dt],'t(1) must not equal t(3)')
  contains
    subroutine probe(count,stamps,reason)
      integer, intent(in) :: count
      real(DbKi), intent(in) :: stamps(:)
      character(*), intent(in) :: reason
      type(context) :: a,b
      type(UA_InputType) :: inputs(4)
      real(DbKi), allocatable :: before(:)
      call init_context(a,.true.,model,af,method=UA_Method_RK4)
      call init_context(b,.false.,model,af,method=UA_Method_RK4)
      call advance(a,1,af,0.0_ReKi,2.0_ReKi)
      call advance(b,1,af,0.0_ReKi,2.0_ReKi)
      before=snapshot(a)
      call set_inputs(a,3,0.0_ReKi,2.0_ReKi)
      inputs(:3)=a%u
      inputs(4)=a%u(3)
      call ref_update(1,1,dt,2,inputs(:count),stamps,a%p,a%x,a%xd,a%other,af(1),a%m, &
                      a%errors%status(update_call),a%errors%message(update_call))
      call cur_update(1,1,dt,2,inputs(:count),stamps,b%p,b%x,b%xd,b%other,af(1),b%m, &
                      b%errors%status(update_call),b%errors%message(update_call))
      call compare_errors(a%errors,b%errors,'input history',count)
      if(len(reason)==0) then
        if(a%errors%status(update_call)/=ErrID_None) error stop 'valid input history rejected'
      else
        if(a%errors%status(update_call)/=ErrID_Fatal.or.index(a%errors%message(update_call),reason)==0) &
          error stop 'unexpected input history rejection'
        call compare(before,snapshot(a),'state after rejected input history',count)
      endif
      call compare(snapshot(a),snapshot(b),'input history state',count)
      call destroy(a); call destroy(b)
    end subroutine
  end subroutine

  subroutine airfoil_tables(af,model)
    type(AFI_ParameterType), intent(inout) :: af(1)
    integer, intent(in) :: model
    type(context) :: a,b
    real(ReKi) :: axis(af(1)%NumTabs),probes(2*af(1)%NumTabs+1),coordinates(3)
    integer :: n,k
    if(size(axis)<2) error stop 'expected a multi-table airfoil'
    if(af(1)%AFTabMod==AFITable_2Re) then
      axis=af(1)%Table%Re
    else
      axis=af(1)%Table%UserProp
    endif
    ! Visit both clamps, every table, and the interior of every interpolation interval.
    probes(1)=axis(1)-(axis(2)-axis(1))/2
    probes(2:size(probes)-1:2)=axis
    probes(3:size(probes)-2:2)=(axis(2:)+axis(:size(axis)-1))/2
    probes(size(probes))=axis(size(axis))+(axis(2)-axis(1))
    call init_context(a,.true.,model,af)
    call init_context(b,.false.,model,af)
    call compare_errors(a%errors,b%errors,'table init',0)
    do n=1,2*size(probes)
      do k=1,3
        coordinates(k)=probes(1+modulo(n-k+1,size(probes)))
      enddo
      call advance(a,n,af,0.0_ReKi,2.0_ReKi,table_coordinates=coordinates)
      call advance(b,n,af,0.0_ReKi,2.0_ReKi,table_coordinates=coordinates)
      call compare(snapshot(a),snapshot(b),'table interpolation',n)
      call compare_errors(a%errors,b%errors,'table interpolation',n)
    enddo
    if(af(1)%AFTabMod==AFITable_2User.and.model==2) then
      ! First high-Mach warning, repeated warning suppression, then a fatal Mach error.
      a%u(2)%U=0.4_ReKi*a%p%a_s
      b%u(2)%U=a%u(2)%U
      do n=1,3
        if(n==3) then
          a%u(2)%U=a%p%a_s
          b%u(2)%U=a%u(2)%U
        endif
        call observe_output(a,1,1,dt,af)
        call observe_output(b,1,1,dt,af)
        call compare_errors(a%errors,b%errors,'Mach diagnostic',n)
        select case(n)
        case(1)
          if(a%errors%status(output_call)/=ErrID_Warn) error stop 'expected Mach warning'
        case(2)
          if(a%errors%status(output_call)/=ErrID_None) error stop 'expected warning suppression'
        case(3)
          if(a%errors%status(output_call)/=ErrID_Fatal) error stop 'expected fatal Mach error'
        end select
      enddo
      ! Inject nearly coincident interpolation coordinates after normal initialization.
      ! Check exact AFI error text through both the steady polar and UA parameter calls.
      af(1)%secondVals(1:2)=[0.0_ReKi,4*epsilon(1.0_ReKi)]
      call set_inputs(a,1,0.0_ReKi,2.0_ReKi)
      call set_inputs(b,1,0.0_ReKi,2.0_ReKi)
      a%u%UserProp=af(1)%secondVals(2)/2
      b%u%UserProp=a%u%UserProp
      a%other%FirstPass=.true.; b%other%FirstPass=.true.
      call observe_output(a,1,1,0.0_DbKi,af)
      call observe_output(b,1,1,0.0_DbKi,af)
      call compare_errors(a%errors,b%errors,'AFI polar error',0)
      if(a%errors%status(output_call)/=ErrID_Fatal.or. &
         index(a%errors%message(output_call),'AFI_Output_ExtrapInterp1')==0) error stop 'expected AFI polar failure'
      call ref_update(1,1,0.0_DbKi,1,a%u,[dt,0.0_DbKi,-dt],a%p,a%x,a%xd,a%other,af(1),a%m, &
                      a%errors%status(update_call),a%errors%message(update_call))
      call cur_update(1,1,0.0_DbKi,1,b%u,[dt,0.0_DbKi,-dt],b%p,b%x,b%xd,b%other,af(1),b%m, &
                      b%errors%status(update_call),b%errors%message(update_call))
      call compare_errors(a%errors,b%errors,'AFI parameter error',0)
      if(a%errors%status(update_call)/=ErrID_Fatal.or. &
         index(a%errors%message(update_call),'AFI_UA_BL_Type_ExtrapInterp1')==0) error stop 'expected AFI parameter failure'
    endif
    call destroy(a); call destroy(b)
  end subroutine

  subroutine multi_node(af,model)
    type(AFI_ParameterType), intent(in) :: af(1)
    integer, intent(in) :: model
    integer, parameter :: dims(2)=[3,2]
    type(context) :: a,b
    type(UA_InputType) :: grid(3,2)
    integer(IntKi) :: indices(3,2),i,j,n
    real(ReKi) :: phase
    call init_context(a,.true.,model,af,geometry=dims)
    call init_context(b,.false.,model,af,geometry=dims)
    indices=1
    do j=1,dims(2)
      do i=1,dims(1)
        call set_inputs(a,1,i*0.3_ReKi+j*0.1_ReKi,8.0_ReKi)
        grid(i,j)=a%u(2)
        grid(i,j)%Re=grid(i,j)%U*a%p%c(i,j)/1.464e-5_ReKi
      enddo
    enddo
    call ref_all_nodes(grid,a%p,a%x,a%other,af,indices)
    call cur_all_nodes(grid,b%p,b%x,b%other,af,indices)
    call compare(snapshot(a),snapshot(b),'all-node initialization',0)
    do n=1,40
      do j=1,dims(2)
        do i=1,dims(1)
          phase=i*0.3_ReKi+j*0.1_ReKi
          call advance(a,n,af,phase,8.0_ReKi,station=[i,j])
          call advance(b,n,af,phase,8.0_ReKi,station=[i,j])
          ! Compare the complete grid after *each* node, including other nodes not yet advanced.
          call compare(snapshot(a),snapshot(b),'multi-node',n)
          call compare_errors(a%errors,b%errors,'multi-node',n)
        enddo
      enddo
    enddo
    call destroy(a); call destroy(b)
    write(*,'(A,I0,A)') 'PASS multi_node model=',model,' 3 nodes x 2 blades, 40 steps'
  end subroutine

  subroutine low_speed(af,model)
    type(AFI_ParameterType), intent(in) :: af(1)
    integer, intent(in) :: model
    type(context) :: a,b
    ! One ULP either side of the pin's public speed threshold; include exact equality.
    real(ReKi) :: speeds(4)
    integer :: i,n
    if(ref_min/=cur_min) error stop 'UA_u_min changed'
    speeds=[0.0_ReKi,nearest(ref_min,-1.0_ReKi),ref_min,nearest(ref_min,1.0_ReKi)]
    do i=1,size(speeds)
      call init_context(a,.true.,model,af)
      call init_context(b,.false.,model,af)
      do n=1,3
        call advance(a,n,af,0.0_ReKi,0.0_ReKi,speeds(i))
        call advance(b,n,af,0.0_ReKi,0.0_ReKi,speeds(i))
        call compare(snapshot(a),snapshot(b),'low speed',n)
        call compare_errors(a%errors,b%errors,'low speed',n)
      enddo
      call destroy(a); call destroy(b)
    enddo
    write(*,'(A,I0,A)') 'PASS low_speed model=', model,' zero,below,equal,above UA_u_min'
  end subroutine

  subroutine rejected(af,model,lookup,expected_message)
    type(AFI_ParameterType), intent(in) :: af(1)
    integer, intent(in) :: model
    logical, intent(in) :: lookup
    character(*), intent(in) :: expected_message
    type(context) :: a,b
    call init_context(a,.true.,model,af,expect_fatal=.true.,lookup=lookup)
    call init_context(b,.false.,model,af,expect_fatal=.true.,lookup=lookup)
    call compare_errors(a%errors,b%errors,'rejected input',0)
    if(index(a%errors%message(init_call),expected_message)==0) error stop 'unexpected rejection reason'
    write(*,'(A,I0,A,L1,A)') 'PASS rejected model=',model,' lookup=',lookup,' '//trim(expected_message)
  end subroutine

  subroutine multiple_instances(af,model)
    type(AFI_ParameterType), intent(in) :: af(1)
    integer, intent(in) :: model
    type(context) :: a,b,c,d
    real(DbKi), allocatable :: av(:),bv(:)
    integer :: n
    call init_context(a,.true.,model,af); call init_context(b,.false.,model,af)
    call init_context(c,.true.,model,af); call init_context(d,.false.,model,af)
    call compare_errors(a%errors,b%errors,'multi_instance/init_first',0)
    call compare_errors(c%errors,d%errors,'multi_instance/init_second',0)
    do n=1,steps
      call advance(a,n,af,0.0_ReKi,2.0_ReKi); call advance(b,n,af,0.0_ReKi,2.0_ReKi)
      call advance(c,n,af,0.7_ReKi,10.0_ReKi); call advance(d,n,af,0.7_ReKi,10.0_ReKi)
      av=snapshot(a); bv=snapshot(b); call compare(av,bv,'multi_instance/first',n)
      av=snapshot(c); bv=snapshot(d); call compare(av,bv,'multi_instance/second',n)
      call compare_errors(a%errors,b%errors,'multi_instance/first',n)
      call compare_errors(c%errors,d%errors,'multi_instance/second',n)
    enddo
    write(*,'(A,I0)') 'PASS multi_instance model=',model
    call destroy(a); call destroy(b); call destroy(c); call destroy(d)
  end subroutine

  subroutine mutation_check(af,model)
    type(AFI_ParameterType), intent(in) :: af(1)
    integer, intent(in) :: model
    type(context) :: a,b
    type(error_observations) :: changed_errors
    real(DbKi), allocatable :: av(:),bv(:),changed(:)
    real(ReKi) :: original_alpha
    integer :: k
    call init_context(a,.true.,model,af); call init_context(b,.false.,model,af)
    call advance(a,1,af,0.0_ReKi,2.0_ReKi); call advance(b,1,af,0.0_ReKi,2.0_ReKi)
    av=snapshot(a); bv=snapshot(b)
    call compare(av,bv,'mutation/precondition',1)
    call compare_errors(a%errors,b%errors,'mutation/precondition',1)
    ! The very same predicate used by real differential comparisons must reject
    ! a perturbation of each of the five coefficients and a discrete state.
    do k=1,5
      changed=bv; changed(k)=changed(k)+0.125_DbKi
      if(equal_values(av,changed)) error stop 'FAIL comparator accepted a mutation'
    enddo
    original_alpha=b%xd%alpha_minus1(1,1)
    b%xd%alpha_minus1(1,1)=original_alpha+0.125_ReKi
    changed=snapshot(b)
    if(equal_values(av,changed)) error stop 'FAIL comparator accepted a discrete-state mutation'
    b%xd%alpha_minus1(1,1)=original_alpha
    changed=snapshot(b)
    call compare(av,changed,'metadata_mutation/numeric_precondition',1)
    changed_errors=b%errors
    changed_errors%status(output_call)=changed_errors%status(output_call)+1
    if(equal_errors(a%errors,changed_errors)) error stop 'FAIL comparator accepted a status-only mutation'
    changed_errors=b%errors
    changed_errors%message(update_call)='injected warning with unchanged status and numeric outputs'
    if(equal_errors(a%errors,changed_errors)) error stop 'FAIL comparator accepted a message-only mutation'
    write(*,'(A,I0,A)') 'PASS mutation model=',model,' rejected=8'
    call destroy(a); call destroy(b)
  end subroutine

  ! snapshot() follows below: coefficients first, then every allocated state,
  ! optimization flag and weight relevant to future calls. No pointer identity.
  function snapshot(c) result(v)
    type(context), intent(in) :: c
    real(DbKi), allocatable :: v(:)
    integer :: i,j,h
    v=real([c%y%Cl,c%y%Cd,c%y%Cm,c%y%Cn,c%y%Cc],DbKi)
    if(.not.allocated(c%y%WriteOutput)) error stop 'model diagnostics missing'
    v=[v,real(c%y%WriteOutput,DbKi)]
    if(c%p%UAMod>=4.and.c%p%UAMod<=6) v=[v,real(c%derivative%x,DbKi)]
    v=[v,real(merge(1,0,allocated(c%x%element)),DbKi)]
    if(allocated(c%x%element)) then
      v=[v,real(shape(c%x%element),DbKi)]
      do j=1,size(c%x%element,2)
        do i=1,size(c%x%element,1)
          v=[v,real(c%x%element(i,j)%x,DbKi)]
        enddo
      enddo
    endif
    v=[v,real(merge(1,0,allocated(c%xd%alpha_minus1)),DbKi)]
    if(allocated(c%xd%alpha_minus1)) then
      v=[v,real(shape(c%xd%alpha_minus1),DbKi)]
      v=[v,reshape(real(c%xd%alpha_minus1,DbKi),[size(c%xd%alpha_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%alpha_filt_minus1)),DbKi)]
    if(allocated(c%xd%alpha_filt_minus1)) then
      v=[v,real(shape(c%xd%alpha_filt_minus1),DbKi)]
      v=[v,reshape(real(c%xd%alpha_filt_minus1,DbKi),[size(c%xd%alpha_filt_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%alpha_dot)),DbKi)]
    if(allocated(c%xd%alpha_dot)) then
      v=[v,real(shape(c%xd%alpha_dot),DbKi)]
      v=[v,reshape(real(c%xd%alpha_dot,DbKi),[size(c%xd%alpha_dot)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%alpha_dot_minus1)),DbKi)]
    if(allocated(c%xd%alpha_dot_minus1)) then
      v=[v,real(shape(c%xd%alpha_dot_minus1),DbKi)]
      v=[v,reshape(real(c%xd%alpha_dot_minus1,DbKi),[size(c%xd%alpha_dot_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%q_minus1)),DbKi)]
    if(allocated(c%xd%q_minus1)) then
      v=[v,real(shape(c%xd%q_minus1),DbKi)]
      v=[v,reshape(real(c%xd%q_minus1,DbKi),[size(c%xd%q_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Kalpha_f_minus1)),DbKi)]
    if(allocated(c%xd%Kalpha_f_minus1)) then
      v=[v,real(shape(c%xd%Kalpha_f_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Kalpha_f_minus1,DbKi),[size(c%xd%Kalpha_f_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Kq_f_minus1)),DbKi)]
    if(allocated(c%xd%Kq_f_minus1)) then
      v=[v,real(shape(c%xd%Kq_f_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Kq_f_minus1,DbKi),[size(c%xd%Kq_f_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%q_f_minus1)),DbKi)]
    if(allocated(c%xd%q_f_minus1)) then
      v=[v,real(shape(c%xd%q_f_minus1),DbKi)]
      v=[v,reshape(real(c%xd%q_f_minus1,DbKi),[size(c%xd%q_f_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%X1_minus1)),DbKi)]
    if(allocated(c%xd%X1_minus1)) then
      v=[v,real(shape(c%xd%X1_minus1),DbKi)]
      v=[v,reshape(real(c%xd%X1_minus1,DbKi),[size(c%xd%X1_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%X2_minus1)),DbKi)]
    if(allocated(c%xd%X2_minus1)) then
      v=[v,real(shape(c%xd%X2_minus1),DbKi)]
      v=[v,reshape(real(c%xd%X2_minus1,DbKi),[size(c%xd%X2_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%X3_minus1)),DbKi)]
    if(allocated(c%xd%X3_minus1)) then
      v=[v,real(shape(c%xd%X3_minus1),DbKi)]
      v=[v,reshape(real(c%xd%X3_minus1,DbKi),[size(c%xd%X3_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%X4_minus1)),DbKi)]
    if(allocated(c%xd%X4_minus1)) then
      v=[v,real(shape(c%xd%X4_minus1),DbKi)]
      v=[v,reshape(real(c%xd%X4_minus1,DbKi),[size(c%xd%X4_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Kprime_alpha_minus1)),DbKi)]
    if(allocated(c%xd%Kprime_alpha_minus1)) then
      v=[v,real(shape(c%xd%Kprime_alpha_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Kprime_alpha_minus1,DbKi),[size(c%xd%Kprime_alpha_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Kprime_q_minus1)),DbKi)]
    if(allocated(c%xd%Kprime_q_minus1)) then
      v=[v,real(shape(c%xd%Kprime_q_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Kprime_q_minus1,DbKi),[size(c%xd%Kprime_q_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Kprimeprime_q_minus1)),DbKi)]
    if(allocated(c%xd%Kprimeprime_q_minus1)) then
      v=[v,real(shape(c%xd%Kprimeprime_q_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Kprimeprime_q_minus1,DbKi),[size(c%xd%Kprimeprime_q_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%K3prime_q_minus1)),DbKi)]
    if(allocated(c%xd%K3prime_q_minus1)) then
      v=[v,real(shape(c%xd%K3prime_q_minus1),DbKi)]
      v=[v,reshape(real(c%xd%K3prime_q_minus1,DbKi),[size(c%xd%K3prime_q_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Dp_minus1)),DbKi)]
    if(allocated(c%xd%Dp_minus1)) then
      v=[v,real(shape(c%xd%Dp_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Dp_minus1,DbKi),[size(c%xd%Dp_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Cn_pot_minus1)),DbKi)]
    if(allocated(c%xd%Cn_pot_minus1)) then
      v=[v,real(shape(c%xd%Cn_pot_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Cn_pot_minus1,DbKi),[size(c%xd%Cn_pot_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%fprimeprime_minus1)),DbKi)]
    if(allocated(c%xd%fprimeprime_minus1)) then
      v=[v,real(shape(c%xd%fprimeprime_minus1),DbKi)]
      v=[v,reshape(real(c%xd%fprimeprime_minus1,DbKi),[size(c%xd%fprimeprime_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%fprimeprime_c_minus1)),DbKi)]
    if(allocated(c%xd%fprimeprime_c_minus1)) then
      v=[v,real(shape(c%xd%fprimeprime_c_minus1),DbKi)]
      v=[v,reshape(real(c%xd%fprimeprime_c_minus1,DbKi),[size(c%xd%fprimeprime_c_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%fprimeprime_m_minus1)),DbKi)]
    if(allocated(c%xd%fprimeprime_m_minus1)) then
      v=[v,real(shape(c%xd%fprimeprime_m_minus1),DbKi)]
      v=[v,reshape(real(c%xd%fprimeprime_m_minus1,DbKi),[size(c%xd%fprimeprime_m_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Df_minus1)),DbKi)]
    if(allocated(c%xd%Df_minus1)) then
      v=[v,real(shape(c%xd%Df_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Df_minus1,DbKi),[size(c%xd%Df_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Df_c_minus1)),DbKi)]
    if(allocated(c%xd%Df_c_minus1)) then
      v=[v,real(shape(c%xd%Df_c_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Df_c_minus1,DbKi),[size(c%xd%Df_c_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Df_m_minus1)),DbKi)]
    if(allocated(c%xd%Df_m_minus1)) then
      v=[v,real(shape(c%xd%Df_m_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Df_m_minus1,DbKi),[size(c%xd%Df_m_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Dalphaf_minus1)),DbKi)]
    if(allocated(c%xd%Dalphaf_minus1)) then
      v=[v,real(shape(c%xd%Dalphaf_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Dalphaf_minus1,DbKi),[size(c%xd%Dalphaf_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%alphaf_minus1)),DbKi)]
    if(allocated(c%xd%alphaf_minus1)) then
      v=[v,real(shape(c%xd%alphaf_minus1),DbKi)]
      v=[v,reshape(real(c%xd%alphaf_minus1,DbKi),[size(c%xd%alphaf_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%fprime_minus1)),DbKi)]
    if(allocated(c%xd%fprime_minus1)) then
      v=[v,real(shape(c%xd%fprime_minus1),DbKi)]
      v=[v,reshape(real(c%xd%fprime_minus1,DbKi),[size(c%xd%fprime_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%fprime_c_minus1)),DbKi)]
    if(allocated(c%xd%fprime_c_minus1)) then
      v=[v,real(shape(c%xd%fprime_c_minus1),DbKi)]
      v=[v,reshape(real(c%xd%fprime_c_minus1,DbKi),[size(c%xd%fprime_c_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%fprime_m_minus1)),DbKi)]
    if(allocated(c%xd%fprime_m_minus1)) then
      v=[v,real(shape(c%xd%fprime_m_minus1),DbKi)]
      v=[v,reshape(real(c%xd%fprime_m_minus1,DbKi),[size(c%xd%fprime_m_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%tau_V)),DbKi)]
    if(allocated(c%xd%tau_V)) then
      v=[v,real(shape(c%xd%tau_V),DbKi)]
      v=[v,reshape(real(c%xd%tau_V,DbKi),[size(c%xd%tau_V)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%tau_V_minus1)),DbKi)]
    if(allocated(c%xd%tau_V_minus1)) then
      v=[v,real(shape(c%xd%tau_V_minus1),DbKi)]
      v=[v,reshape(real(c%xd%tau_V_minus1,DbKi),[size(c%xd%tau_V_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Cn_v_minus1)),DbKi)]
    if(allocated(c%xd%Cn_v_minus1)) then
      v=[v,real(shape(c%xd%Cn_v_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Cn_v_minus1,DbKi),[size(c%xd%Cn_v_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%C_V_minus1)),DbKi)]
    if(allocated(c%xd%C_V_minus1)) then
      v=[v,real(shape(c%xd%C_V_minus1),DbKi)]
      v=[v,reshape(real(c%xd%C_V_minus1,DbKi),[size(c%xd%C_V_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%xd%Cn_prime_minus1)),DbKi)]
    if(allocated(c%xd%Cn_prime_minus1)) then
      v=[v,real(shape(c%xd%Cn_prime_minus1),DbKi)]
      v=[v,reshape(real(c%xd%Cn_prime_minus1,DbKi),[size(c%xd%Cn_prime_minus1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%FirstPass)),DbKi)]
    if(allocated(c%other%FirstPass)) then
      v=[v,real(shape(c%other%FirstPass),DbKi)]
      v=[v,reshape(real(merge(1,0,c%other%FirstPass),DbKi),[size(c%other%FirstPass)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%sigma1)),DbKi)]
    if(allocated(c%other%sigma1)) then
      v=[v,real(shape(c%other%sigma1),DbKi)]
      v=[v,reshape(real(c%other%sigma1,DbKi),[size(c%other%sigma1)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%sigma1c)),DbKi)]
    if(allocated(c%other%sigma1c)) then
      v=[v,real(shape(c%other%sigma1c),DbKi)]
      v=[v,reshape(real(c%other%sigma1c,DbKi),[size(c%other%sigma1c)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%sigma1m)),DbKi)]
    if(allocated(c%other%sigma1m)) then
      v=[v,real(shape(c%other%sigma1m),DbKi)]
      v=[v,reshape(real(c%other%sigma1m,DbKi),[size(c%other%sigma1m)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%sigma3)),DbKi)]
    if(allocated(c%other%sigma3)) then
      v=[v,real(shape(c%other%sigma3),DbKi)]
      v=[v,reshape(real(c%other%sigma3,DbKi),[size(c%other%sigma3)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%n)),DbKi)]
    if(allocated(c%other%n)) then
      v=[v,real(shape(c%other%n),DbKi)]
      v=[v,reshape(real(c%other%n,DbKi),[size(c%other%n)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%t_vortexBegin)),DbKi)]
    if(allocated(c%other%t_vortexBegin)) then
      v=[v,real(shape(c%other%t_vortexBegin),DbKi)]
      v=[v,reshape(real(c%other%t_vortexBegin,DbKi),[size(c%other%t_vortexBegin)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%SignOfOmega)),DbKi)]
    if(allocated(c%other%SignOfOmega)) then
      v=[v,real(shape(c%other%SignOfOmega),DbKi)]
      v=[v,reshape(real(c%other%SignOfOmega,DbKi),[size(c%other%SignOfOmega)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%PositivePressure)),DbKi)]
    if(allocated(c%other%PositivePressure)) then
      v=[v,real(shape(c%other%PositivePressure),DbKi)]
      v=[v,reshape(real(merge(1,0,c%other%PositivePressure),DbKi),[size(c%other%PositivePressure)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%vortexOn)),DbKi)]
    if(allocated(c%other%vortexOn)) then
      v=[v,real(shape(c%other%vortexOn),DbKi)]
      v=[v,reshape(real(merge(1,0,c%other%vortexOn),DbKi),[size(c%other%vortexOn)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%BelowThreshold)),DbKi)]
    if(allocated(c%other%BelowThreshold)) then
      v=[v,real(shape(c%other%BelowThreshold),DbKi)]
      v=[v,reshape(real(merge(1,0,c%other%BelowThreshold),DbKi),[size(c%other%BelowThreshold)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%activeL)),DbKi)]
    if(allocated(c%other%activeL)) then
      v=[v,real(shape(c%other%activeL),DbKi)]
      v=[v,reshape(real(merge(1,0,c%other%activeL),DbKi),[size(c%other%activeL)])]
    endif
    v=[v,real(merge(1,0,allocated(c%other%activeD)),DbKi)]
    if(allocated(c%other%activeD)) then
      v=[v,real(shape(c%other%activeD),DbKi)]
      v=[v,reshape(real(merge(1,0,c%other%activeD),DbKi),[size(c%other%activeD)])]
    endif
    v=[v,real(merge(1,0,c%m%FirstWarn_M),DbKi)]
    v=[v,real(merge(1,0,c%m%FirstWarn_UA),DbKi)]
    v=[v,real(merge(1,0,c%m%FirstWarn_UA_off),DbKi)]
    v=[v,real(merge(1,0,allocated(c%m%TESF)),DbKi)]
    if(allocated(c%m%TESF)) then
      v=[v,real(shape(c%m%TESF),DbKi)]
      v=[v,reshape(real(merge(1,0,c%m%TESF),DbKi),[size(c%m%TESF)])]
    endif
    v=[v,real(merge(1,0,allocated(c%m%LESF)),DbKi)]
    if(allocated(c%m%LESF)) then
      v=[v,real(shape(c%m%LESF),DbKi)]
      v=[v,reshape(real(merge(1,0,c%m%LESF),DbKi),[size(c%m%LESF)])]
    endif
    v=[v,real(merge(1,0,allocated(c%m%VRTX)),DbKi)]
    if(allocated(c%m%VRTX)) then
      v=[v,real(shape(c%m%VRTX),DbKi)]
      v=[v,reshape(real(merge(1,0,c%m%VRTX),DbKi),[size(c%m%VRTX)])]
    endif
    v=[v,real(merge(1,0,allocated(c%m%T_Sh)),DbKi)]
    if(allocated(c%m%T_Sh)) then
      v=[v,real(shape(c%m%T_Sh),DbKi)]
      v=[v,reshape(real(c%m%T_Sh,DbKi),[size(c%m%T_Sh)])]
    endif
    v=[v,real(merge(1,0,allocated(c%m%BEDSEP)),DbKi)]
    if(allocated(c%m%BEDSEP)) then
      v=[v,real(shape(c%m%BEDSEP),DbKi)]
      v=[v,reshape(real(merge(1,0,c%m%BEDSEP),DbKi),[size(c%m%BEDSEP)])]
    endif
    v=[v,real(merge(1,0,allocated(c%m%weight)),DbKi)]
    if(allocated(c%m%weight)) then
      v=[v,real(shape(c%m%weight),DbKi)]
      v=[v,reshape(real(c%m%weight,DbKi),[size(c%m%weight)])]
    endif
    do h=1,size(c%other%xdot)
      v=[v,real(merge(1,0,allocated(c%other%xdot(h)%element)),DbKi)]
      if(allocated(c%other%xdot(h)%element)) then
        v=[v,real(shape(c%other%xdot(h)%element),DbKi)]
        do j=1,size(c%other%xdot(h)%element,2)
          do i=1,size(c%other%xdot(h)%element,1)
            v=[v,real(c%other%xdot(h)%element(i,j)%x,DbKi)]
          enddo
        enddo
      endif
    enddo
    do h=1,size(c%other%xHistory)
      v=[v,real(merge(1,0,allocated(c%other%xHistory(h)%element)),DbKi)]
      if(allocated(c%other%xHistory(h)%element)) then
        v=[v,real(shape(c%other%xHistory(h)%element),DbKi)]
        do j=1,size(c%other%xHistory(h)%element,2)
          do i=1,size(c%other%xHistory(h)%element,1)
            v=[v,real(c%other%xHistory(h)%element(i,j)%x,DbKi)]
          enddo
        enddo
      endif
    enddo
    if(allocated(c%p%UA_off_forGood)) v=[v,reshape(real(merge(1,0,c%p%UA_off_forGood),DbKi),[size(c%p%UA_off_forGood)])]
  end function snapshot
end module l0_ua_support

program l0_ua
  use l0_ua_support
  implicit none
  character(2048) :: airfoil
  character(64) :: mode
  type(AFI_ParameterType) :: af(1)
  integer :: model,first_model,last_model,method
  integer(IntKi) :: status
  character(ErrMsgLen) :: message
  call get_command_argument(1,airfoil)
  call get_command_argument(2,mode)
  if(len_trim(airfoil)==0) error stop 'usage: l0_ua AIRFOIL {ref_repeat|current|multi_instance|mutation}'
  call NWTC_Init(EchoLibVer=.false.)
  first_model=2; last_model=3
  if(trim(mode)=='other_models') then
    first_model=4; last_model=7
  endif
  if(trim(mode)=='low_speed'.or.trim(mode)=='multi_node') then
    first_model=2; last_model=7
  else if(trim(mode)=='multi_user') then
    first_model=2; last_model=6
  else if(trim(mode)=='derivative_methods') then
    first_model=4; last_model=6
  else if(trim(mode)=='input_history') then
    first_model=4; last_model=4
  else if(trim(mode)=='disabled') then
    first_model=0; last_model=0
  else if(trim(mode)=='invalid') then
    first_model=2; last_model=2
  endif
  do model=first_model,last_model
    if(model==7.or.trim(mode)=='multi_re') call get_command_argument(3,airfoil)
    if(trim(mode)=='multi_re') then
      call load_airfoil(trim(airfoil),model,af,AFITable_2Re)
    else if(trim(mode)=='multi_user') then
      call get_command_argument(4,airfoil)
      call load_airfoil(trim(airfoil),model,af,AFITable_2User)
    else
      call load_airfoil(trim(airfoil),model,af)
    endif
    select case(trim(mode))
    case('ref_repeat')
      call history(af,model,.true.,2.0_ReKi)
      call history(af,model,.true.,12.0_ReKi)
    case('current')
      call history(af,model,.false.,2.0_ReKi)
      call history(af,model,.false.,12.0_ReKi)
    case('derivative_methods')
      do method=UA_Method_RK4,UA_Method_BDF2
        call history(af,model,.false.,12.0_ReKi,.false.,method)
      enddo
    case('other_models','disabled')
      call history(af,model,.false.,2.0_ReKi)
      call history(af,model,.false.,12.0_ReKi)
    case('multi_node')
      call multi_node(af,model)
    case('multi_re','multi_user')
      call airfoil_tables(af,model)
    case('input_history')
      call input_history(af,model)
    case('low_speed')
      call low_speed(af,model)
    case('invalid')
      call rejected(af,8,.true.,'HGMV360 model not implemented')
      call rejected(af,2,.false.,'FLookUp must be TRUE')
    case('shed_off')
      call history(af,model,.false.,12.0_ReKi,.false.)
    case('multi_instance')
      call multiple_instances(af,model)
    case('mutation')
      call mutation_check(af,model)
    case default
      error stop 'unknown L0 mode'
    end select
    call AFI_DestroyParam(af(1),status,message)
    call checked(status,message,'AFI_DestroyParam')
  enddo
  write(*,'(A)') 'PASS l0_ua '//trim(mode)
end program l0_ua

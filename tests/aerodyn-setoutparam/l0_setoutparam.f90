program l0_setoutparam
   use NWTC_Library, only: ChanLen, ErrMsgLen, ErrID_None, ErrID_Fatal, MHK_None, MHK_FixedBottom
   use AeroDyn_Types, only: RotParameterType, AD_ParameterType, TwrPotent_none, TwrShadow_none, &
                           TwrPotent_baseline, TwrShadow_Powles
   use AeroDyn_IO_Params, only: ValidParamAry, ParamIndxAry, ParamUnitsAry, Time
   use AeroDyn_IO, only: candidate => SetOutParam
   use AeroDyn_IO_ref, only: reference => SetOutParam
   implicit none
   integer, parameter :: enabled=1, disabled=0, unknown=-1, compare_only=2
   character(*), parameter :: error_prefix='SetOutParam:'
   character(*), parameter :: error_suffix=' is not an available output channel.'
   type(RotParameterType) :: config, snapshot
   character(ChanLen) :: full_table(size(ValidParamAry)), mixed(12)
   character(48) :: case_name
   integer :: i, j, a, b, prefix, seed, nseed, fixture, length, unknowns
   integer, parameter :: counts(*)=[0,1,8,9]
   integer, allocatable :: seed_vector(:)
   real :: draw(9)

   call configure()
   case_name='empty_time_slot'
   call exercise([character(ChanLen)::], [character(ChanLen)::], [integer::], [integer::])
   call passed()

   case_name='ordered_aliases_duplicates'
   call check_same([character(ChanLen)::'B1AeroFx','B1FldFx','B1AeroFx','B2Azimuth'], &
                   [enabled,enabled,enabled,enabled])
   call require(table_index('B1AeroFx')==table_index('B1FldFx'),'table alias index')
   call passed()

   case_name='case_sign_and_width'
   call exercise([character(ChanLen)::'b1aZiMuTh','-B1Azimuth','_B1Azimuth','mB1Azimuth','MB1Azimuth', &
                'B1Azimuth  ',' B1Azimuth','','-','--B1Azimuth','B1Azimuth1234567890', &
                'B1Azimuth12345678901','Time','MBogus'], &
                [character(ChanLen)::('B1AZIMUTH',i=1,6),('',i=1,8)], &
                [(enabled,i=1,6),(unknown,i=1,8)], &
                [1,-1,-1,-1,-1,1,(0,i=1,8)])
   call passed()

   case_name='tower_influence_mask'
   do a=0,1
      do b=0,1
         config%TwrPotent=merge(TwrPotent_baseline,TwrPotent_none,a==1)
         config%TwrShadow=merge(TwrShadow_Powles,TwrShadow_none,b==1)
         call check_same(['B1N1Clrnc'],[merge(enabled,disabled,a+b>0)])
      end do
   end do
   call passed()

   case_name='dbemt_mask'
   do a=0,3
      config%DBEMT_Mod=a
      call check_same(['DBEMTau1'],[merge(enabled,disabled,a/=0)])
   end do
   call passed()

   case_name='mhk_drag_matrix'
   do a=0,1
      do b=0,1
         config%MHK=merge(MHK_FixedBottom,MHK_None,a==1)
         config%NacelleDrag=b==1
         call check_same([character(ChanLen)::'HbFbx','B1N1Fbn','TwN1Fbx','NcFbx','NcFdx','NcFxi'], &
                         [a,a,a,a,b,merge(enabled,disabled,a+b>0)])
      end do
   end do
   call passed()

   case_name='tower_node_bounds'
   do a=1,size(counts)
      config%NTwOuts=counts(a)
      call check_same([character(ChanLen)::'TwN1VRel','TwN2VRel','TwN9VRel','TwN1Fdx'], &
                      [merge(1,0,counts(a)>=1),merge(1,0,counts(a)>=2), &
                       merge(1,0,counts(a)>=9),merge(1,0,counts(a)>=1)])
   end do
   call passed()

   case_name='blade_and_node_bounds'
   do a=1,4
      do b=1,size(counts)
         config%NumBlades=a
         config%NBlOuts=counts(b)
         call check_same([character(ChanLen)::'B1Azimuth','B3Azimuth','B1N1Alpha','B1N9Alpha','B3N1Alpha'], &
                         [1,merge(1,0,a>=3),merge(1,0,counts(b)>=1),merge(1,0,counts(b)==9), &
                          merge(1,0,a>=3.and.counts(b)>=1)])
      end do
   end do
   call passed()

   call configure()
   case_name='disabled_vs_unknown'
   config%DBEMT_Mod=0
   do a=1,2
      length=merge(ErrMsgLen,36,a==1)
      call exercise([character(ChanLen)::'B1Azimuth','-DBEMTau1','FirstMiss','B2Azimuth','secondMiss'], &
                    [character(ChanLen)::'B1AZIMUTH','','','B2AZIMUTH',''], &
                    [enabled,disabled,unknown,enabled,unknown],[1,0,0,1,0],message_length=length)
   end do
   call passed()

   case_name='prefix_only_count'
   call exercise([character(ChanLen)::'B1Azimuth','IgnoredUnknown'],[character(ChanLen)::'B1AZIMUTH'],[enabled],[1])
   call exercise([character(ChanLen)::'_B1Azimuth','B2Azimuth','IgnoredUnknown'], &
                 [character(ChanLen)::'B1AZIMUTH','B2AZIMUTH'],[enabled,enabled],[-1,1],strided=.true.)
   call passed()

   case_name='allocation_and_isolation'
   allocate(config%OutParam(-1:0))
   config%OutParam%Indx=71
   config%OutParam%SignM=-9
   config%OutParam%Name='Untouched'
   config%OutParam%Units='Sentinel'
   call check_same(['B1Azimuth'],[enabled])
   deallocate(config%OutParam)
   call exercise([character(ChanLen)::'B1Azimuth','DBEMTau1'],[character(ChanLen)::'B1AZIMUTH','DBEMTAU1'], &
                 [enabled,disabled],[1,0],save_first=.true.)
   config%DBEMT_Mod=2
   call check_same([character(ChanLen)::'B1Azimuth','DBEMTau1'],[enabled,enabled])
   call require(snapshot%OutParam(2)%Indx==0.and.snapshot%OutParam(2)%Units=='INVALID','interleaved rotor')
   call passed()

   case_name='generated_table_sweep'
   full_table=ValidParamAry
   do a=0,5
      call configure()
      select case(a)
      case(1)
         config%TwrPotent=TwrPotent_none
         config%TwrShadow=TwrShadow_none
      case(2)
         config%DBEMT_Mod=0
      case(3)
         config%MHK=MHK_None
         config%NacelleDrag=.false.
      case(4)
         config%NumBlades=1
      case(5)
         config%NBlOuts=0
         config%NTwOuts=0
      end select
      call check_same(full_table, spread(merge(enabled,compare_only,a==0),1,size(full_table)))
   end do
   call passed()

   case_name='seeded_mixed_lists'
   call random_seed(size=nseed)
   allocate(seed_vector(nseed))
   do seed=1,7,6
      seed_vector=seed
      call random_seed(put=seed_vector)
      do fixture=1,200
         call random_number(draw)
         config%NumBlades=1+int(3*draw(1))
         config%NBlOuts=int(10*draw(2))
         config%NTwOuts=int(10*draw(3))
         config%TwrPotent=merge(TwrPotent_baseline,TwrPotent_none,draw(4)>.5)
         config%TwrShadow=merge(TwrShadow_Powles,TwrShadow_none,draw(5)>.5)
         config%DBEMT_Mod=int(4*draw(6))
         config%MHK=merge(MHK_FixedBottom,MHK_None,draw(7)>.5)
         config%NacelleDrag=draw(8)>.5
         length=int(13*draw(9))
         unknowns=0
         do i=1,length
            call random_number(draw(1:3))
            if (draw(1)<.15) then
               write(mixed(i),'(a,i0)') 'UnknownChannel',i
               unknowns=unknowns+1
            else if (draw(1)<.30.and.i>1.and.unknowns==0) then
               mixed(i)=mixed(i-1)
            else
               j=1+int(size(full_table)*draw(2))
               prefix=int(5*draw(3))
               block
                  character(4),parameter :: prefixes='-_mM'
                  mixed(i)=full_table(j)
                  if (prefix>0) mixed(i)=prefixes(prefix:prefix)//trim(full_table(j))
               end block
            end if
         end do
         call check_same(mixed(:length),spread(compare_only,1,length), expect_fatal=unknowns>0)
      end do
      print '(a,i0,a)', 'PASS seeded_mixed_lists seed ',seed,' (200 fixtures)'
   end do
contains
   subroutine configure()
      config%NumBlades=3
      config%NBlOuts=9
      config%NTwOuts=9
      config%TwrPotent=TwrPotent_baseline
      config%TwrShadow=TwrShadow_Powles
      config%DBEMT_Mod=1
      config%MHK=MHK_FixedBottom
      config%NacelleDrag=.true.
   end subroutine

   subroutine passed()
      print '(a)', 'PASS '//trim(case_name)
   end subroutine

   subroutine require(condition,field,slot)
      logical,intent(in):: condition
      character(*),intent(in):: field
      integer,intent(in),optional:: slot
      if (condition) return
      if (present(slot)) print '(a,i0)', 'Slot ',slot
      print '(a)', trim(case_name)//': '//field
      error stop 1
   end subroutine

   integer function table_position(name) result(position)
      character(*),intent(in):: name
      character(ChanLen):: upper
      integer:: k, code
      upper=name
      do k=1,len_trim(upper)
         code=iachar(upper(k:k))
         if (code>=iachar('a').and.code<=iachar('z')) upper(k:k)=achar(code-32)
      end do
      position=findloc(ValidParamAry,upper,dim=1)
      call require(position>0,'unknown test canonical name '//trim(name))
   end function

   integer function table_index(name)
      character(*),intent(in):: name
      table_index=ParamIndxAry(table_position(name))
   end function

   subroutine check_same(names, states, expect_fatal)
      character(*),intent(in):: names(:)
      integer,intent(in):: states(:)
      logical,intent(in),optional:: expect_fatal
      call exercise(names,names,states,spread(1,1,size(states)),expect_fatal=expect_fatal)
   end subroutine

   subroutine check_inputs(p, before, ad)
      type(RotParameterType),intent(in):: p,before
      type(AD_ParameterType),intent(in):: ad
      call require(all([p%NumOuts,p%NumBlades,p%NBlOuts,p%NTwOuts,p%TwrPotent,p%TwrShadow,p%DBEMT_Mod,p%MHK] == &
                  [before%NumOuts,before%NumBlades,before%NBlOuts,before%NTwOuts,before%TwrPotent,before%TwrShadow, &
                   before%DBEMT_Mod,before%MHK]),'rotor settings changed')
      call require(p%NacelleDrag.eqv.before%NacelleDrag,'nacelle drag changed')
      call require(ad%RootName=='parent sentinel'.and.ad%Wake_Mod==3.and.ad%Skew_Mod==-1.and.ad%DT==0.125, &
                   'parent parameter sentinel changed')
      call require(allocated(ad%rotors).and..not.allocated(ad%AFI),'parent allocation changed')
      call require(size(ad%rotors)==2,'parent rotor count changed')
      call require(all(ad%rotors%NumBlades==[3,2]),'parent rotor sentinel changed')
      call require(.not.associated(ad%FlowField).and..not.associated(ad%WaveField),'parent pointer changed')
   end subroutine

   subroutine exercise(list, canonical, states, signs, message_length, save_first, expect_fatal, strided)
      character(*),intent(in):: list(:),canonical(:)
      integer,intent(in):: states(:),signs(:)
      integer,intent(in),optional:: message_length
      logical,intent(in),optional:: save_first,expect_fatal,strided
      type(RotParameterType):: p,q,before
      type(AD_ParameterType):: ad,ad_ref
      character(ChanLen):: input(2*size(list)), ref_input(2*size(list))
      character(:),allocatable:: message,ref_message,expected_message
      integer:: status,ref_status,expected_status,k,entry,capacity,stride,stop_at

      capacity=ErrMsgLen
      if (present(message_length)) capacity=message_length
      allocate(character(capacity)::message,ref_message,expected_message)
      message(:)='candidate stale'
      ref_message(:)='reference stale'
      expected_message(:)=''
      status=-5
      ref_status=-6
      p=config
      p%NumOuts=size(states)
      q=p
      before=p
      ad%RootName='parent sentinel'
      ad%Wake_Mod=3
      ad%Skew_Mod=-1
      ad%DT=0.125
      allocate(ad%rotors(2))
      ad%rotors%NumBlades=[3,2]
      ad_ref=ad
      stride=1
      if (present(strided)) then
         if (strided) stride=2
      end if
      stop_at=stride*size(list)
      input='Untouched'
      input(1:stop_at:stride)=list
      ref_input=input
      call reference(ref_input(1:stop_at:stride),q,ad_ref,ref_status,ref_message)
      call candidate(input(1:stop_at:stride),p,ad,status,message)
      call require(status==ref_status,'ErrStat mismatch')
      call require(message==ref_message,'ErrMsg mismatch')
      call require(all(input(1:stop_at:stride)==list).and.all(ref_input(1:stop_at:stride)==list),'requested names changed')
      if (stride==2) call require(all(input(2:stop_at:2)=='Untouched').and.all(ref_input(2:stop_at:2)=='Untouched'), &
                                  'interleaved input sentinel changed')
      call check_inputs(p,before,ad)
      call check_inputs(q,before,ad_ref)
      call require(allocated(p%OutParam).and.allocated(q%OutParam),'OutParam allocation')
      call require(lbound(p%OutParam,1)==lbound(q%OutParam,1).and. &
                   ubound(p%OutParam,1)==ubound(q%OutParam,1),'OutParam bounds mismatch')
      do k=lbound(p%OutParam,1),ubound(p%OutParam,1)
         call require(p%OutParam(k)%Indx==q%OutParam(k)%Indx,'Indx mismatch',k)
         call require(p%OutParam(k)%Name==q%OutParam(k)%Name,'Name mismatch',k)
         call require(p%OutParam(k)%Units==q%OutParam(k)%Units,'Units mismatch',k)
         call require(p%OutParam(k)%SignM==q%OutParam(k)%SignM,'SignM mismatch',k)
      end do
      if (allocated(config%OutParam)) then
         call require(status==ErrID_Fatal.and.message== &
                      error_prefix//'Error allocating memory for the AeroDyn OutParam array.','preallocated status')
         call require(lbound(p%OutParam,1)==-1.and.ubound(p%OutParam,1)==0,'preallocated bounds changed')
         call require(all(p%OutParam%Indx==71).and.all(p%OutParam%SignM==-9).and. &
                      all(p%OutParam%Name=='Untouched').and.all(p%OutParam%Units=='Sentinel'),'preallocated data changed')
         return
      end if
      call require(lbound(p%OutParam,1)==0.and.ubound(p%OutParam,1)==size(states),'expected bounds')
      call require(p%OutParam(0)%Indx==Time.and.p%OutParam(0)%Name=='Time'.and. &
                   p%OutParam(0)%Units=='(s)'.and.p%OutParam(0)%SignM==1,'time slot')
      expected_status=ErrID_None
      do k=1,size(states)
         call require(p%OutParam(k)%Name==list(k),'original spelling',k)
         select case(states(k))
         case(enabled)
            entry=table_position(canonical(k))
            call require(p%OutParam(k)%Indx==ParamIndxAry(entry),'expected index',k)
            call require(p%OutParam(k)%Units==ParamUnitsAry(entry),'expected units',k)
            call require(p%OutParam(k)%SignM==signs(k),'expected sign',k)
         case(disabled,unknown)
            call require(p%OutParam(k)%Indx==0.and.p%OutParam(k)%SignM==0.and. &
                         p%OutParam(k)%Units=='INVALID','expected disabled slot',k)
            if (states(k)==unknown) then
               ! Build each complete diagnostic in one assignment to preserve truncation.
               if (expected_status==ErrID_None) then
                  expected_message(:)=error_prefix//trim(list(k))//error_suffix
               else
                  expected_message(:)=trim(expected_message)//new_line('a')//error_prefix//trim(list(k))//error_suffix
               end if
               expected_status=ErrID_Fatal
            end if
         end select
      end do
      if (present(expect_fatal)) expected_status=merge(ErrID_Fatal,ErrID_None,expect_fatal)
      call require(status==expected_status,'expected severity')
      if (.not.present(expect_fatal)) call require(message==expected_message,'expected full diagnostic')
      if (present(save_first)) then
         if (save_first) snapshot=p
      end if
   end subroutine
end program

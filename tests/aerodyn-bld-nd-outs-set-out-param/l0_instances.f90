! Keep two rotor records live while reinitializing the first with new metadata.
program l0_instances
   use NWTC_Library
   use AeroDyn_Types
   use AeroDyn_AllBldNdOuts_IO, only: setup=>AllBldNdOuts_SetParameters
   use AeroDyn_AllBldNdOuts_IO_ref, only: reference=>AllBldNdOuts_SetParameters
   implicit none
   type(RotParameterType) :: a,b
   integer :: mode
   do mode=1,2
      call initialize(a,MHK_None,'FbN','ROOT')
      call initialize(b,MHK_FixedBottom,'FBXA','TIP')
      call check(a,1,'FbN',0,'INVALID')
      call check(b,5,'FBXA',151,'(N/m)')
      call initialize(a,MHK_None,'CmA','TIP')
      call check(a,5,'CmA',77,'(-)')
      call check(b,5,'FBXA',151,'(N/m)')
   enddo
   print '(a)','PASS N08 independent A/B/A on both modules'
contains
   subroutine initialize(p,mhk,name,node)
      type(RotParameterType), intent(out) :: p
      integer, intent(in) :: mhk
      character(*), intent(in) :: name,node
      type(AD_InputFile) :: data
      type(AD_ParameterType) :: ad
      integer(IntKi) :: stat
      character(ErrMsgLen) :: msg
      p%NumBlades=2
      p%NumBlNds=5
      p%MHK=mhk
      ad%Wake_Mod=WakeMod_BEMT
      ad%UA_Flag=.false.
      data%BldNd_NumOuts=1
      data%BldNd_BladesOut=1
      data%BldNd_BlOutNd_Str=node
      allocate(data%BldNd_OutList(1))
      data%BldNd_OutList(1)=name
      if (mode==1) then
         call reference(data,p,ad,stat,msg)
      else
         call setup(data,p,ad,stat,msg)
      endif
      if (stat/=ErrID_None.or.msg/='') error stop 'unexpected setup diagnostic'
   end subroutine
   subroutine check(p,node,name,idx,units)
      type(RotParameterType), intent(in) :: p
      integer, intent(in) :: node,idx
      character(*), intent(in) :: name,units
      if (p%BldNd_TotNumOuts/=1.or.p%BldNd_BlOutNd(1)/=node) error stop 'changed nodes'
      associate(v=>p%BldNd_OutParam(1))
         if (v%Name/=name.or.v%Indx/=idx.or.v%Units/=units.or.v%SignM/=min(1,idx)) error stop 'changed metadata'
      end associate
   end subroutine
end program

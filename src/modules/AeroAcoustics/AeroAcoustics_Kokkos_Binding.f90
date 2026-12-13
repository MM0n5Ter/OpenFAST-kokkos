! SPDX-License-Identifier: Apache-2.0
! Public API compatibility only; computation, lifecycle and I/O execute in C++.
module AeroAcoustics
 use, intrinsic :: iso_c_binding
 use NWTC_Library
 use AeroAcoustics_Types
 use AA_NativeABI
 implicit none
 private
 public :: AA_Init,AA_UpdateStates,AA_CalcOutput,AA_End
contains
 subroutine AA_Init(InitInp,u,p,xd,OtherState,y,m,Interval,AFInfo,InitOut,ErrStat,ErrMsg)
  type(AA_InitInputType),target,intent(inout) :: InitInp
  type(AA_InputType),target,intent(out) :: u
  type(AA_ParameterType),target,intent(out) :: p
  type(AA_DiscreteStateType),target,intent(out) :: xd
  type(AA_OtherStateType),target,intent(out) :: OtherState
  type(AA_OutputType),target,intent(out) :: y
  type(AA_MiscVarType),target,intent(out) :: m
  real(DbKi),intent(in) :: Interval
  type(AFI_ParameterType),target,intent(in) :: AFInfo(:)
  type(AA_InitOutputType),target,intent(out) :: InitOut
  integer(IntKi),intent(out) :: ErrStat
  character(*),intent(out) :: ErrMsg
  type(c_ptr) :: context,x,ycoord
  integer :: i,count
  real(c_double) :: stall
  character(c_char) :: message(4096)
  ErrStat=0;ErrMsg='';context=native_create()
  if(.not.c_associated(context))then
   ErrStat=4;ErrMsg='Native context allocation failed';return
  endif
  call aa_native_load_AA_InitInputType(context,InitInp,ErrStat,ErrMsg)
  if(ErrStat/=0)goto 900
  do i=1,size(AFInfo)
   x=c_null_ptr;ycoord=c_null_ptr;count=0;stall=0.0_c_double
   if(allocated(AFInfo(i)%X_Coord))then
    count=size(AFInfo(i)%X_Coord)
    if(count>0)then
     x=c_loc(AFInfo(i)%X_Coord);ycoord=c_loc(AFInfo(i)%Y_Coord)
    endif
   endif
   if(allocated(AFInfo(i)%Table))then
    if(size(AFInfo(i)%Table)>0)stall=AFInfo(i)%Table(1)%UA_BL%alpha1
   endif
   ErrStat=native_airfoil(context,int(i,c_int32_t),int(AFInfo(i)%NumTabs,c_int32_t), &
       int(AFInfo(i)%NumCoords,c_int32_t),int(count,c_int32_t),x,ycoord,stall, &
       trim(AFInfo(i)%BL_file)//c_null_char,message,size(message,kind=c_size_t))
   if(ErrStat/=0)then
    call native_message(message,ErrMsg);goto 900
   endif
  enddo
  ErrStat=native_run(context,1_c_int32_t,0.0_c_double,0_c_int32_t,real(Interval,c_double),message,size(message,kind=c_size_t))
  if(ErrStat/=0)then
   call native_message(message,ErrMsg);goto 900
  endif
  call aa_native_store_AA_InitInputType(context,InitInp,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_InputType(context,u,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_ParameterType(context,p,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_DiscreteStateType(context,xd,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_OtherStateType(context,OtherState,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_OutputType(context,y,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_MiscVarType(context,m,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_InitOutputType(context,InitOut,ErrStat,ErrMsg)
900 call native_release(context)
 end subroutine
 subroutine AA_CalcOutput(t,u,p,xd,OtherState,y,m,ErrStat,ErrMsg)
  real(DbKi),intent(in) :: t
  type(AA_InputType),target,intent(in) :: u
  type(AA_ParameterType),target,intent(in) :: p
  type(AA_DiscreteStateType),target,intent(in) :: xd
  type(AA_OtherStateType),target,intent(in) :: OtherState
  type(AA_OutputType),target,intent(inout) :: y
  type(AA_MiscVarType),target,intent(inout) :: m
  integer(IntKi),intent(out) :: ErrStat
  character(*),intent(out) :: ErrMsg
  type(c_ptr) :: context
  character(c_char) :: message(4096)
  context=native_create();ErrStat=0;ErrMsg=''
  if(.not.c_associated(context))then
   ErrStat=4;ErrMsg='Native context allocation failed';return
  endif
  call aa_native_load_AA_InputType(context,u,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_ParameterType(context,p,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_DiscreteStateType(context,xd,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_OtherStateType(context,OtherState,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_OutputType(context,y,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_MiscVarType(context,m,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  ErrStat=native_run(context,2_c_int32_t,real(t,c_double),0_c_int32_t,0.0_c_double,message,size(message,kind=c_size_t))
  if(ErrStat/=0)then
   call native_message(message,ErrMsg);goto 900
  endif
  call aa_native_store_AA_OutputType(context,y,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_MiscVarType(context,m,ErrStat,ErrMsg)
900 call native_release(context)
 end subroutine
 subroutine AA_UpdateStates(t,n,m,u,p,xd,OtherState,ErrStat,ErrMsg)
  real(DbKi),intent(in) :: t
  integer(IntKi),intent(in) :: n
  type(AA_InputType),target,intent(in) :: u
  type(AA_ParameterType),target,intent(in) :: p
  type(AA_DiscreteStateType),target,intent(inout) :: xd
  type(AA_OtherStateType),target,intent(inout) :: OtherState
  type(AA_MiscVarType),target,intent(inout) :: m
  integer(IntKi),intent(out) :: ErrStat
  character(*),intent(out) :: ErrMsg
  type(c_ptr) :: context
  character(c_char) :: message(4096)
  context=native_create();ErrStat=0;ErrMsg=''
  if(.not.c_associated(context))then
   ErrStat=4;ErrMsg='Native context allocation failed';return
  endif
  call aa_native_load_AA_InputType(context,u,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_ParameterType(context,p,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_DiscreteStateType(context,xd,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_OtherStateType(context,OtherState,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_load_AA_MiscVarType(context,m,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  ErrStat=native_run(context,3_c_int32_t,real(t,c_double),int(n,c_int32_t),0.0_c_double,message,size(message,kind=c_size_t))
  if(ErrStat/=0)then
   call native_message(message,ErrMsg);goto 900
  endif
  call aa_native_store_AA_DiscreteStateType(context,xd,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_OtherStateType(context,OtherState,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  call aa_native_store_AA_MiscVarType(context,m,ErrStat,ErrMsg)
900 call native_release(context)
 end subroutine
 subroutine AA_End(u,p,xd,OtherState,y,m,ErrStat,ErrMsg)
  type(AA_InputType),target,intent(inout) :: u
  type(AA_ParameterType),target,intent(inout) :: p
  type(AA_DiscreteStateType),target,intent(inout) :: xd
  type(AA_OtherStateType),target,intent(inout) :: OtherState
  type(AA_OutputType),target,intent(inout) :: y
  type(AA_MiscVarType),target,intent(inout) :: m
  integer(IntKi),intent(out) :: ErrStat
  character(*),intent(out) :: ErrMsg
  type(c_ptr) :: context
  character(c_char) :: message(4096)
  context=native_create();ErrStat=0;ErrMsg=''
  if(.not.c_associated(context))then
   ErrStat=4;ErrMsg='Native context allocation failed';return
  endif
  call aa_native_load_AA_ParameterType(context,p,ErrStat,ErrMsg);if(ErrStat/=0)goto 900
  ErrStat=native_run(context,4_c_int32_t,0.0_c_double,0_c_int32_t,0.0_c_double,message,size(message,kind=c_size_t))
  if(ErrStat/=0)then
   call native_message(message,ErrMsg);goto 900
  endif
  call aa_native_store_AA_ParameterType(context,p,ErrStat,ErrMsg)
900 call native_release(context)
 end subroutine
end module

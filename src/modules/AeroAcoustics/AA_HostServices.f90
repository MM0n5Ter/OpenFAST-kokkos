! SPDX-License-Identifier: Apache-2.0
! Generic host services outside the AeroAcoustics module: AFI and NWTC codecs.

module AA_HostServices
 use, intrinsic :: iso_c_binding
 use NWTC_Library
 use AirfoilInfo
 use AirfoilInfo_Types
 use AA_NativeABI
 implicit none
contains
 function host_string(value) result(text)
  character(c_char),intent(in) :: value(*)
  character(1024) :: text
  integer :: i
  text=''
  do i=1,len(text)
   if(value(i)==c_null_char)exit
   text(i:i)=value(i)
  enddo
 end function
 subroutine host_message(text,output,capacity)
  character(*),intent(in) :: text
  character(c_char),intent(out) :: output(*)
  integer(c_size_t),intent(in) :: capacity
  integer :: i,n
  n=min(len_trim(text),int(capacity)-1)
  if(capacity<1)return
  do i=1,n
   output(i)=text(i:i)
  enddo
  output(n+1)=c_null_char
 end subroutine
 function host_airfoil(context,filename,message,capacity) bind(C,name="aa_host_airfoil") result(status)
  type(c_ptr),value :: context
  character(c_char),intent(in) :: filename(*)
  character(c_char),intent(out) :: message(*)
  integer(c_size_t),value :: capacity
  integer(c_int) :: status
  type(AFI_InitInputType) :: init
  type(AFI_ParameterType),target :: info
  integer(IntKi) :: echo,cleanup_status
  character(ErrMsgLen) :: text,cleanup_message
  integer(c_int32_t) :: count
  type(c_ptr) :: x,y
  real(c_double) :: stall
  call NWTC_Init(EchoLibVer=.false.)
  init%InCol_Alfa=1;init%InCol_Cl=2;init%InCol_Cd=3;init%InCol_Cm=0;init%InCol_Cpmin=0
  init%AFTabMod=AFITable_1;init%UAMod=3;init%FileName=host_string(filename);echo=0
  call AFI_Init(init,info,status,text,echo)
  if(status>=AbortErrLev)then
   call host_message(text,message,capacity);return
  endif
  count=0;x=c_null_ptr;y=c_null_ptr;stall=0.0_c_double
  if(allocated(info%X_Coord))then
   count=size(info%X_Coord)
   if(count>0)then
    x=c_loc(info%X_Coord);y=c_loc(info%Y_Coord)
   endif
  endif
  if(allocated(info%Table))then
   if(size(info%Table)>0)stall=info%Table(1)%UA_BL%alpha1
  endif
  status=native_airfoil(context,1_c_int32_t,int(info%NumTabs,c_int32_t),int(info%NumCoords,c_int32_t),count, &
     x,y,stall,trim(info%BL_file)//c_null_char,message,capacity)
  call AFI_DestroyParam(info,cleanup_status,cleanup_message)
 end function
 function host_binary(filename,channels,steps,dt,names,units,values,message,capacity) &
   bind(C,name="aa_host_binary") result(status)
  character(c_char),intent(in) :: filename(*),names(*),units(*)
  integer(c_int32_t),value :: channels,steps
  real(c_double),value :: dt
  real(c_double),intent(in) :: values(channels,steps)
  character(c_char),intent(out) :: message(*)
  integer(c_size_t),value :: capacity
  integer(c_int) :: status
  character(ChanLen),allocatable :: headers(:),dimensions(:)
  character(ErrMsgLen) :: text
  integer :: i,j,index
  allocate(headers(channels+1),dimensions(channels+1));index=0
  do i=1,channels+1
   do j=1,ChanLen
    index=index+1;headers(i)(j:j)=names(index);dimensions(i)(j:j)=units(index)
   enddo
  enddo
  call WrBinFAST(trim(host_string(filename)),FileFmtID_ChanLen_In,'AeroAcoustics_driver',headers,dimensions, &
       [0.0_DbKi,real(dt,DbKi)],values,status,text)
  call host_message(text,message,capacity)
 end function
 function host_check_format(format,width,message,capacity) bind(C,name="aa_host_check_format") result(status)
  character(c_char),intent(in) :: format(*)
  integer(c_int32_t),intent(out) :: width
  character(c_char),intent(out) :: message(*)
  integer(c_size_t),value :: capacity
  integer(c_int) :: status
  character(ErrMsgLen) :: text
  call ChkRealFmtStr(trim(host_string(format)),'OutFmt',width,status,text)
  call host_message(text,message,capacity)
 end function
 function host_format(format,value,output,capacity) bind(C,name="aa_host_format") result(status)
  character(c_char),intent(in) :: format(*)
  real(c_double),value :: value
  character(c_char),intent(out) :: output(*)
  integer(c_size_t),value :: capacity
  integer(c_int) :: status
  character(65536) :: text
  integer :: io,n,i
  write(text,'('//trim(host_string(format))//',A)',iostat=io)value,achar(1)
  n=index(text,achar(1))-1;status=4
  if(io/=0.or.n<0.or.n>=capacity)return
  do i=1,n
   output(i)=text(i:i)
  enddo
  output(n+1)=c_null_char;status=0
 end function
 function host_format_row(format,count,values,output,capacity,written) bind(C,name="aa_host_format_row") result(status)
  ! The caller selects a single fixed-width real descriptor. Preserve the
  ! Fortran formatter (including G trailing blanks), but cross the ABI once.
  character(c_char),intent(in) :: format(*)
  integer(c_int32_t),value :: count
  real(c_double),intent(in) :: values(*)
  character(c_char),intent(out) :: output(*)
  integer(c_size_t),value :: capacity
  integer(c_size_t),intent(out) :: written
  integer(c_int) :: status
  character(:),allocatable :: text
  integer :: io,n,i
  status=4;written=0
  if(count<0.or.capacity<1.or.capacity>huge(0))return
  allocate(character(int(capacity)) :: text)
  write(text,'(*(A,'//trim(host_string(format))//'))',iostat=io) (achar(9),values(i),i=1,count),achar(1)
  if(io/=0)return
  n=index(text,achar(1))-1
  if(n<0.or.n>=capacity)return
  do i=1,n
   output(i)=text(i:i)
  enddo
  output(n+1)=c_null_char;written=n;status=0
 end function
end module

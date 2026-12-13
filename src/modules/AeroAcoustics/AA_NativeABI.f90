! SPDX-License-Identifier: Apache-2.0
module AA_NativeABI
 use, intrinsic :: iso_c_binding
 implicit none
 type,bind(C) :: AA_NativeField
  type(c_ptr) :: data=c_null_ptr
  integer(c_int64_t) :: shape(4)=0,lower(4)=1,bytes=0,element_bytes=0
  integer(c_int32_t) :: rank=0,allocated=0
  character(c_char) :: name(64)=c_null_char
 end type
 type,bind(C) :: AA_NativeVariable
  integer(c_int32_t) :: number,first,last,lower,upper,j,k,m
 end type
 interface
  function native_variable(context,output,unpacking,variable,values,count,message,capacity) bind(C,name="aa_native_variable") result(status)
   import :: c_ptr,c_int,c_int32_t,c_int64_t,c_char,c_size_t,c_double,AA_NativeVariable
   type(c_ptr),value :: context
   integer(c_int32_t),value :: output,unpacking
   type(AA_NativeVariable),intent(in) :: variable
   real(c_double),intent(inout) :: values(*)
   integer(c_int64_t),value :: count
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_field_name(output,number,name,capacity) bind(C,name="aa_native_field_name") result(status)
   import :: c_int,c_int32_t,c_char,c_size_t
   integer(c_int32_t),value :: output,number
   character(c_char),intent(out) :: name(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_create() bind(C,name="aa_native_create") result(context)
   import :: c_ptr
   type(c_ptr) :: context
  end function
  subroutine native_release(context) bind(C,name="aa_native_release")
   import :: c_ptr
   type(c_ptr),value :: context
  end subroutine
  function native_import(context,type_id,field,message,capacity) bind(C,name="aa_native_import") result(status)
   import :: c_ptr,c_int,c_int32_t,c_char,c_size_t,AA_NativeField
   type(c_ptr),value :: context
   integer(c_int32_t),value :: type_id
   type(AA_NativeField),intent(in) :: field
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_field(context,type_id,name,field,message,capacity) bind(C,name="aa_native_field") result(status)
   import :: c_ptr,c_int,c_int32_t,c_char,c_size_t,AA_NativeField
   type(c_ptr),value :: context
   integer(c_int32_t),value :: type_id
   character(c_char),intent(in) :: name(*)
   type(AA_NativeField),intent(out) :: field
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_copy(source,destination,type_id,message,capacity) bind(C,name="aa_native_copy") result(status)
   import :: c_ptr,c_int,c_int32_t,c_char,c_size_t
   type(c_ptr),value :: source,destination
   integer(c_int32_t),value :: type_id
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_destroy(context,type_id,message,capacity) bind(C,name="aa_native_destroy") result(status)
   import :: c_ptr,c_int,c_int32_t,c_char,c_size_t
   type(c_ptr),value :: context
   integer(c_int32_t),value :: type_id
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_pack(context,type_id,bytes,length,message,capacity) bind(C,name="aa_native_pack") result(status)
   import :: c_ptr,c_int,c_int32_t,c_int64_t,c_char,c_size_t
   type(c_ptr),value :: context
   integer(c_int32_t),value :: type_id
   type(c_ptr),intent(out) :: bytes
   integer(c_int64_t),intent(out) :: length
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_unpack(context,type_id,bytes,length,message,capacity) bind(C,name="aa_native_unpack") result(status)
   import :: c_ptr,c_int,c_int32_t,c_int64_t,c_char,c_size_t
   type(c_ptr),value :: context,bytes
   integer(c_int32_t),value :: type_id
   integer(c_int64_t),value :: length
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_airfoil(context,index,tables,coordinate_count,array_count,x,y,stall,bl_file,message,capacity) &
    bind(C,name="aa_native_airfoil") result(status)
   import :: c_ptr,c_int,c_int32_t,c_double,c_char,c_size_t
   type(c_ptr),value :: context,x,y
   integer(c_int32_t),value :: index,tables,coordinate_count,array_count
   real(c_double),value :: stall
   character(c_char),intent(in) :: bl_file(*)
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_run(context,operation,time,step,interval,message,capacity) bind(C,name="aa_native_run") result(status)
   import :: c_ptr,c_int,c_int32_t,c_double,c_char,c_size_t
   type(c_ptr),value :: context
   integer(c_int32_t),value :: operation,step
   real(c_double),value :: time,interval
   character(c_char),intent(out) :: message(*)
   integer(c_size_t),value :: capacity
   integer(c_int) :: status
  end function
  function native_memcpy(destination,source,bytes) bind(C,name="memcpy") result(pointer)
   import :: c_ptr,c_size_t
   type(c_ptr),value :: destination,source
   integer(c_size_t),value :: bytes
   type(c_ptr) :: pointer
  end function
 end interface
contains
 subroutine native_message(message,text)
  character(c_char),intent(in) :: message(:)
  character(*),intent(out) :: text
  integer :: i
  text=''
  do i=1,min(len(text),size(message))
   if(message(i)==c_null_char) exit
   text(i:i)=message(i)
  enddo
 end subroutine
 subroutine native_name(field,name)
  type(AA_NativeField),intent(inout) :: field
  character(*),intent(in) :: name
  integer :: i
  field%name=c_null_char
  do i=1,min(len_trim(name),63)
   field%name(i)=name(i:i)
  enddo
 end subroutine
end module

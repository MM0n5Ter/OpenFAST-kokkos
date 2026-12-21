! SPDX-License-Identifier: Apache-2.0
module Job2_HostBridge
use, intrinsic :: iso_c_binding
implicit none
interface
integer(c_int) function j2_execute(id, callback) bind(C, name="ofk_j2_execute")
import c_int, c_funptr
integer(c_int), value :: id
type(c_funptr), value :: callback
end function
subroutine j2_capture(sink, data) bind(C, name="ofk_j2_capture")
import c_ptr
type(c_ptr), value :: sink
type(*), dimension(..), intent(in) :: data
end subroutine
subroutine j2_publish(sink, data) bind(C, name="ofk_j2_publish")
import c_ptr
type(c_ptr), value :: sink
type(*), dimension(..), intent(inout) :: data
end subroutine
subroutine j2_value_info(sink, rank, dims, length) bind(C, name="ofk_j2_value_info")
import c_ptr,c_int,c_int64_t
type(c_ptr),value::sink
integer(c_int)::rank
integer(c_int64_t)::dims(*),length
end subroutine
end interface
interface j2_load
module procedure j2_load_r8_0
module procedure j2_load_r8_1
module procedure j2_load_r8_2
module procedure j2_load_r8_3
module procedure j2_load_r8_4
module procedure j2_load_r4_0
module procedure j2_load_r4_1
module procedure j2_load_r4_2
module procedure j2_load_r4_3
module procedure j2_load_r4_4
module procedure j2_load_i4_0
module procedure j2_load_i4_1
module procedure j2_load_i4_2
module procedure j2_load_i4_3
module procedure j2_load_i4_4
module procedure j2_load_i8_0
module procedure j2_load_i8_1
module procedure j2_load_i8_2
module procedure j2_load_i8_3
module procedure j2_load_i8_4
module procedure j2_load_l_0
module procedure j2_load_l_1
module procedure j2_load_l_2
module procedure j2_load_l_3
module procedure j2_load_l_4
module procedure j2_load_ch_0
module procedure j2_load_ch_1
module procedure j2_load_ch_2
module procedure j2_load_ch_3
module procedure j2_load_ch_4
end interface j2_load
interface j2_store
module procedure j2_store_r8_0
module procedure j2_store_r8_1
module procedure j2_store_r8_2
module procedure j2_store_r8_3
module procedure j2_store_r8_4
module procedure j2_store_r4_0
module procedure j2_store_r4_1
module procedure j2_store_r4_2
module procedure j2_store_r4_3
module procedure j2_store_r4_4
module procedure j2_store_i4_0
module procedure j2_store_i4_1
module procedure j2_store_i4_2
module procedure j2_store_i4_3
module procedure j2_store_i4_4
module procedure j2_store_i8_0
module procedure j2_store_i8_1
module procedure j2_store_i8_2
module procedure j2_store_i8_3
module procedure j2_store_i8_4
module procedure j2_store_l_0
module procedure j2_store_l_1
module procedure j2_store_l_2
module procedure j2_store_l_3
module procedure j2_store_l_4
module procedure j2_store_ch_0
module procedure j2_store_ch_1
module procedure j2_store_ch_2
module procedure j2_store_ch_3
module procedure j2_store_ch_4
end interface j2_store
interface j2_store_alloc
module procedure j2_store_alloc_r8_1
module procedure j2_store_alloc_r8_2
module procedure j2_store_alloc_r8_3
module procedure j2_store_alloc_r8_4
module procedure j2_store_alloc_r4_1
module procedure j2_store_alloc_r4_2
module procedure j2_store_alloc_r4_3
module procedure j2_store_alloc_r4_4
module procedure j2_store_alloc_i4_1
module procedure j2_store_alloc_i4_2
module procedure j2_store_alloc_i4_3
module procedure j2_store_alloc_i4_4
module procedure j2_store_alloc_i8_1
module procedure j2_store_alloc_i8_2
module procedure j2_store_alloc_i8_3
module procedure j2_store_alloc_i8_4
module procedure j2_store_alloc_l_1
module procedure j2_store_alloc_l_2
module procedure j2_store_alloc_l_3
module procedure j2_store_alloc_l_4
module procedure j2_store_alloc_ch_1
module procedure j2_store_alloc_ch_2
module procedure j2_store_alloc_ch_3
module procedure j2_store_alloc_ch_4
end interface j2_store_alloc
contains
subroutine j2_load_r8_0(sink,data)
type(c_ptr),value::sink
real(c_double),intent(in)::data
call j2_capture(sink,data)
end subroutine j2_load_r8_0
subroutine j2_load_r8_1(sink,data)
type(c_ptr),value::sink
real(c_double),intent(in)::data(:)
call j2_capture(sink,data)
end subroutine j2_load_r8_1
subroutine j2_load_r8_2(sink,data)
type(c_ptr),value::sink
real(c_double),intent(in)::data(:,:)
call j2_capture(sink,data)
end subroutine j2_load_r8_2
subroutine j2_load_r8_3(sink,data)
type(c_ptr),value::sink
real(c_double),intent(in)::data(:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_r8_3
subroutine j2_load_r8_4(sink,data)
type(c_ptr),value::sink
real(c_double),intent(in)::data(:,:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_r8_4
subroutine j2_load_r4_0(sink,data)
type(c_ptr),value::sink
real(c_float),intent(in)::data
call j2_capture(sink,data)
end subroutine j2_load_r4_0
subroutine j2_load_r4_1(sink,data)
type(c_ptr),value::sink
real(c_float),intent(in)::data(:)
call j2_capture(sink,data)
end subroutine j2_load_r4_1
subroutine j2_load_r4_2(sink,data)
type(c_ptr),value::sink
real(c_float),intent(in)::data(:,:)
call j2_capture(sink,data)
end subroutine j2_load_r4_2
subroutine j2_load_r4_3(sink,data)
type(c_ptr),value::sink
real(c_float),intent(in)::data(:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_r4_3
subroutine j2_load_r4_4(sink,data)
type(c_ptr),value::sink
real(c_float),intent(in)::data(:,:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_r4_4
subroutine j2_load_i4_0(sink,data)
type(c_ptr),value::sink
integer(c_int),intent(in)::data
call j2_capture(sink,data)
end subroutine j2_load_i4_0
subroutine j2_load_i4_1(sink,data)
type(c_ptr),value::sink
integer(c_int),intent(in)::data(:)
call j2_capture(sink,data)
end subroutine j2_load_i4_1
subroutine j2_load_i4_2(sink,data)
type(c_ptr),value::sink
integer(c_int),intent(in)::data(:,:)
call j2_capture(sink,data)
end subroutine j2_load_i4_2
subroutine j2_load_i4_3(sink,data)
type(c_ptr),value::sink
integer(c_int),intent(in)::data(:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_i4_3
subroutine j2_load_i4_4(sink,data)
type(c_ptr),value::sink
integer(c_int),intent(in)::data(:,:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_i4_4
subroutine j2_load_i8_0(sink,data)
type(c_ptr),value::sink
integer(c_int64_t),intent(in)::data
call j2_capture(sink,data)
end subroutine j2_load_i8_0
subroutine j2_load_i8_1(sink,data)
type(c_ptr),value::sink
integer(c_int64_t),intent(in)::data(:)
call j2_capture(sink,data)
end subroutine j2_load_i8_1
subroutine j2_load_i8_2(sink,data)
type(c_ptr),value::sink
integer(c_int64_t),intent(in)::data(:,:)
call j2_capture(sink,data)
end subroutine j2_load_i8_2
subroutine j2_load_i8_3(sink,data)
type(c_ptr),value::sink
integer(c_int64_t),intent(in)::data(:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_i8_3
subroutine j2_load_i8_4(sink,data)
type(c_ptr),value::sink
integer(c_int64_t),intent(in)::data(:,:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_i8_4
subroutine j2_load_l_0(sink,data)
type(c_ptr),value::sink
logical,intent(in)::data
call j2_capture(sink,data)
end subroutine j2_load_l_0
subroutine j2_load_l_1(sink,data)
type(c_ptr),value::sink
logical,intent(in)::data(:)
call j2_capture(sink,data)
end subroutine j2_load_l_1
subroutine j2_load_l_2(sink,data)
type(c_ptr),value::sink
logical,intent(in)::data(:,:)
call j2_capture(sink,data)
end subroutine j2_load_l_2
subroutine j2_load_l_3(sink,data)
type(c_ptr),value::sink
logical,intent(in)::data(:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_l_3
subroutine j2_load_l_4(sink,data)
type(c_ptr),value::sink
logical,intent(in)::data(:,:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_l_4
subroutine j2_load_ch_0(sink,data)
type(c_ptr),value::sink
character(*),intent(in)::data
call j2_capture(sink,data)
end subroutine j2_load_ch_0
subroutine j2_load_ch_1(sink,data)
type(c_ptr),value::sink
character(*),intent(in)::data(:)
call j2_capture(sink,data)
end subroutine j2_load_ch_1
subroutine j2_load_ch_2(sink,data)
type(c_ptr),value::sink
character(*),intent(in)::data(:,:)
call j2_capture(sink,data)
end subroutine j2_load_ch_2
subroutine j2_load_ch_3(sink,data)
type(c_ptr),value::sink
character(*),intent(in)::data(:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_ch_3
subroutine j2_load_ch_4(sink,data)
type(c_ptr),value::sink
character(*),intent(in)::data(:,:,:,:)
call j2_capture(sink,data)
end subroutine j2_load_ch_4
subroutine j2_store_r8_0(data,sink)
real(c_double), intent(inout) :: data
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r8_0
subroutine j2_store_r8_1(data,sink)
real(c_double), intent(inout) :: data(:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r8_1
subroutine j2_store_r8_2(data,sink)
real(c_double), intent(inout) :: data(:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r8_2
subroutine j2_store_r8_3(data,sink)
real(c_double), intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r8_3
subroutine j2_store_r8_4(data,sink)
real(c_double), intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r8_4
subroutine j2_store_r4_0(data,sink)
real(c_float), intent(inout) :: data
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r4_0
subroutine j2_store_r4_1(data,sink)
real(c_float), intent(inout) :: data(:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r4_1
subroutine j2_store_r4_2(data,sink)
real(c_float), intent(inout) :: data(:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r4_2
subroutine j2_store_r4_3(data,sink)
real(c_float), intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r4_3
subroutine j2_store_r4_4(data,sink)
real(c_float), intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_r4_4
subroutine j2_store_i4_0(data,sink)
integer(c_int), intent(inout) :: data
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i4_0
subroutine j2_store_i4_1(data,sink)
integer(c_int), intent(inout) :: data(:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i4_1
subroutine j2_store_i4_2(data,sink)
integer(c_int), intent(inout) :: data(:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i4_2
subroutine j2_store_i4_3(data,sink)
integer(c_int), intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i4_3
subroutine j2_store_i4_4(data,sink)
integer(c_int), intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i4_4
subroutine j2_store_i8_0(data,sink)
integer(c_int64_t), intent(inout) :: data
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i8_0
subroutine j2_store_i8_1(data,sink)
integer(c_int64_t), intent(inout) :: data(:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i8_1
subroutine j2_store_i8_2(data,sink)
integer(c_int64_t), intent(inout) :: data(:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i8_2
subroutine j2_store_i8_3(data,sink)
integer(c_int64_t), intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i8_3
subroutine j2_store_i8_4(data,sink)
integer(c_int64_t), intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_i8_4
subroutine j2_store_l_0(data,sink)
logical, intent(inout) :: data
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_l_0
subroutine j2_store_l_1(data,sink)
logical, intent(inout) :: data(:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_l_1
subroutine j2_store_l_2(data,sink)
logical, intent(inout) :: data(:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_l_2
subroutine j2_store_l_3(data,sink)
logical, intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_l_3
subroutine j2_store_l_4(data,sink)
logical, intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_l_4
subroutine j2_store_ch_0(data,sink)
character(*), intent(inout) :: data
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_ch_0
subroutine j2_store_ch_1(data,sink)
character(*), intent(inout) :: data(:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_ch_1
subroutine j2_store_ch_2(data,sink)
character(*), intent(inout) :: data(:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_ch_2
subroutine j2_store_ch_3(data,sink)
character(*), intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_ch_3
subroutine j2_store_ch_4(data,sink)
character(*), intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
call j2_publish(sink,data)
end subroutine j2_store_ch_4
subroutine j2_store_alloc_r8_1(data,sink)
real(c_double), allocatable, intent(inout) :: data(:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=1)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:1)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_r8_1
subroutine j2_store_alloc_r8_2(data,sink)
real(c_double), allocatable, intent(inout) :: data(:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=2)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:2)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_r8_2
subroutine j2_store_alloc_r8_3(data,sink)
real(c_double), allocatable, intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=3)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:3)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_r8_3
subroutine j2_store_alloc_r8_4(data,sink)
real(c_double), allocatable, intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=4)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:4)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3),d(4)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_r8_4
subroutine j2_store_alloc_r4_1(data,sink)
real(c_float), allocatable, intent(inout) :: data(:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=1)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:1)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_r4_1
subroutine j2_store_alloc_r4_2(data,sink)
real(c_float), allocatable, intent(inout) :: data(:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=2)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:2)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_r4_2
subroutine j2_store_alloc_r4_3(data,sink)
real(c_float), allocatable, intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=3)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:3)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_r4_3
subroutine j2_store_alloc_r4_4(data,sink)
real(c_float), allocatable, intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=4)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:4)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3),d(4)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_r4_4
subroutine j2_store_alloc_i4_1(data,sink)
integer(c_int), allocatable, intent(inout) :: data(:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=1)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:1)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_i4_1
subroutine j2_store_alloc_i4_2(data,sink)
integer(c_int), allocatable, intent(inout) :: data(:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=2)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:2)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_i4_2
subroutine j2_store_alloc_i4_3(data,sink)
integer(c_int), allocatable, intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=3)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:3)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_i4_3
subroutine j2_store_alloc_i4_4(data,sink)
integer(c_int), allocatable, intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=4)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:4)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3),d(4)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_i4_4
subroutine j2_store_alloc_i8_1(data,sink)
integer(c_int64_t), allocatable, intent(inout) :: data(:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=1)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:1)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_i8_1
subroutine j2_store_alloc_i8_2(data,sink)
integer(c_int64_t), allocatable, intent(inout) :: data(:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=2)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:2)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_i8_2
subroutine j2_store_alloc_i8_3(data,sink)
integer(c_int64_t), allocatable, intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=3)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:3)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_i8_3
subroutine j2_store_alloc_i8_4(data,sink)
integer(c_int64_t), allocatable, intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=4)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:4)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3),d(4)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_i8_4
subroutine j2_store_alloc_l_1(data,sink)
logical, allocatable, intent(inout) :: data(:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=1)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:1)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_l_1
subroutine j2_store_alloc_l_2(data,sink)
logical, allocatable, intent(inout) :: data(:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=2)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:2)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_l_2
subroutine j2_store_alloc_l_3(data,sink)
logical, allocatable, intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=3)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:3)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_l_3
subroutine j2_store_alloc_l_4(data,sink)
logical, allocatable, intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=4)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:4)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3),d(4)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_l_4
subroutine j2_store_alloc_ch_1(data,sink)
character(*), allocatable, intent(inout) :: data(:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=1)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:1)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_ch_1
subroutine j2_store_alloc_ch_2(data,sink)
character(*), allocatable, intent(inout) :: data(:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=2)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:2)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_ch_2
subroutine j2_store_alloc_ch_3(data,sink)
character(*), allocatable, intent(inout) :: data(:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=3)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:3)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_ch_3
subroutine j2_store_alloc_ch_4(data,sink)
character(*), allocatable, intent(inout) :: data(:,:,:,:)
type(c_ptr),value :: sink
integer(c_int)::r
integer(c_int64_t)::d(7),length
call j2_value_info(sink,r,d,length)
if(r/=0)then
if(r/=4)error stop "Job 2 assignment rank mismatch"
if(allocated(data))then
if(any(shape(data)/=d(1:4)))deallocate(data)
endif
if(.not.allocated(data))allocate(data(d(1),d(2),d(3),d(4)))
endif
call j2_publish(sink,data)
end subroutine j2_store_alloc_ch_4
end module Job2_HostBridge

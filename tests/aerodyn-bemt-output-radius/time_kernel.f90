program time_kernel
   use iso_c_binding, only: c_double, c_int, c_size_t
   use iso_fortran_env, only: int64
   implicit none
   interface
      function original(n,b,ld,r) result(value)
         import c_double, c_size_t
         integer, intent(in) :: n,b
         integer(c_size_t),intent(in) :: ld
         real(c_double),intent(in) :: r(ld,b)
         real(c_double) :: value
      end function
      function candidate(n,b,ld,r) bind(C,name='ofk_output_bemt_radius_r8') result(value)
         import c_int,c_size_t,c_double
         integer(c_int),value :: n,b
         integer(c_size_t),value :: ld
         real(c_double),intent(in) :: r(*)
         real(c_double) :: value
      end function
   end interface
   integer, parameter :: sizes(6)=[3,17,32,51,101,1001]
   integer :: i
   integer(int64) :: rate
   call system_clock(count_rate=rate)
   print '(a)','nodes,blades,pair,calls,pin_ns,on_ns'
   do i=1,size(sizes)
      call measure(sizes(i),merge(2,3,sizes(i)==32))
   end do
contains
   subroutine measure(n,b)
      integer,intent(in) :: n,b
      integer(c_size_t) :: ld
      integer :: pair,turn,side,k,j,reps
      real(c_double) :: r(n,b),sums(0:1),ns(0:1)
      integer(int64) :: first,last
      ld=n
      reps=max(2000,6000000/(n*b))
      do j=1,n
         r(j,:)=real(j,c_double)
      end do
      do pair=0,12
         sums=0
         do turn=0,1
            side=mod(pair+turn,2)
            call system_clock(first)
            do k=1,reps
               r(n,b)=n+mod(k,17)
               if (side==0) then
                  sums(0)=sums(0)+original(n,b,ld,r)
               else
                  sums(1)=sums(1)+candidate(n,b,ld,r)
               end if
            end do
            call system_clock(last)
            if (last<=first) error stop 'timer'
            ns(side)=1.e9_c_double*(last-first)/rate/reps
         end do
         if (sums(0)<=0.or.sums(0)/=sums(1)) error stop 'maximum'
         if (pair>0) print '(i0,3(",",i0),2(",",f0.4))',n,b,pair,reps,ns
      end do
   end subroutine
end program

program time_cant
   use iso_fortran_env, only: int8, int64
   use NWTC_Library, only: ReKi
   use AeroDyn_Types, only: AD_BladePropsType
   use AeroDyn_IO, only: candidate => setCantAngle
   use AeroDyn_IO_ref, only: oracle => setCantAngle
   implicit none
   integer, parameter :: sizes(5) = [3, 17, 51, 101, 1001]
   integer :: k
   integer(int64) :: rate
   call system_clock(count_rate=rate)
   if (rate<=0) error stop 'timer'
   print '(a)', 'nodes,batch,calls,pin_ns,on_ns'
   do k=1,size(sizes)
      call measure(sizes(k))
   end do
contains
   subroutine measure(n)
      integer, intent(in) :: n
      type(AD_BladePropsType) :: b
      integer :: i, f, count, batch, pass, side, reps
      integer(int64) :: start, finish
      real(ReKi) :: expected(n)
      real(8) :: ns(0:1)
      b%NumBlNds=n
      allocate(b%BlSpn(n),b%BlChord(n),b%BlTwist(n),b%BlCrvAC(n),b%BlCrvAng(n))
      if (n==51) then
         open(newunit=f,file='cant.bin',access='stream',form='unformatted',status='old')
         read(f) count
         if (count/=n) error stop 'wrong capture'
         read(f) b%BlSpn,b%BlChord,b%BlTwist,b%BlCrvAC,b%BlCrvAng,expected
         close(f)
      else
         do i=1,n
            b%BlSpn(i)=100._ReKi*(i-1)/(n-1)
         end do
         b%BlChord=4._ReKi-0.03_ReKi*b%BlSpn
         b%BlTwist=0.2_ReKi-0.003_ReKi*b%BlSpn
         b%BlCrvAC=0.0004_ReKi*b%BlSpn**2
         call oracle(b)
         expected=b%BlCrvAng
      end if
      reps=max(1000,1000000/n)
      do batch=0,10
         do pass=0,1
            side=mod(batch+pass,2)
            b%BlCrvAng=91
            call system_clock(start)
            if (side==0) then
               do i=1,reps
                  call oracle(b)
               end do
            else
               do i=1,reps
                  call candidate(b)
               end do
            end if
            call system_clock(finish)
            if (finish<=start) error stop 'timer resolution'
            if (any(transfer(b%BlCrvAng,[0_int8])/=transfer(expected,[0_int8]))) error stop 'angle mismatch'
            ns(side)=1.d9*(finish-start)/rate/reps
         end do
         if (batch>0) print '(i0,2(",",i0),2(",",f0.3))',n,batch,reps,ns
      end do
   end subroutine
end program

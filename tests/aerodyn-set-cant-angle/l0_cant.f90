program l0_cant
   use iso_fortran_env, only: int8, int64
   use NWTC_Library, only: ReKi
   use AeroDyn_Types, only: AD_BladePropsType
   use AeroDyn_IO, only: candidate => setCantAngle
   use AeroDyn_IO_ref, only: oracle => setCantAngle
   implicit none
   integer(int64) :: state
   integer :: k, seed, unit, total
   total = 0
   open(newunit=unit,file='angles.bin',access='stream',form='unformatted',status='new')
   state = 1
   call check(3,1)
   call check(4,2)
   call check(1001,3)
   do seed=1,7,6
      state = seed
      do k=1,200
         call check(3+int(120*draw()),4)
      end do
   end do
   close(unit)
   print *, 'PASS pairs=403 angles=',total
contains
   real(ReKi) function draw()
      state = mod(48271_int64*state,2147483647_int64)
      draw = real(state,ReKi)/2147483647.0_ReKi
   end function

   subroutine check(n,group)
      integer, intent(in) :: n,group
      type(AD_BladePropsType) :: original,ref,got
      integer :: i
      real(ReKi) :: span
      original%NumBlNds=n
      allocate(original%BlSpn(n),original%BlChord(n),original%BlTwist(n),original%BlCrvAC(n),original%BlCrvAng(n))
      span=0
      do i=1,n
         if (i>1) span=span+0.03125_ReKi+draw()
         original%BlSpn(i)=span
         original%BlChord(i)=0.25_ReKi+6*draw()
         original%BlTwist(i)=draw()-0.5_ReKi
         original%BlCrvAC(i)=8*draw()-4
         if (group==3) original%BlTwist(i)=(-1)**i*0.125_ReKi
      end do
      if (group==1) then
         original%BlSpn=[0,1,3]
         original%BlCrvAC=[0,1,9]
         original%BlTwist=0
      else if (group==2) then
         original%BlCrvAC=0
         original%BlTwist=0
      end if
      original%BlCrvAng=91
      ref=original
      got=original
      got%BlCrvAng=-91
      call oracle(ref)
      call candidate(got)
      if (group==1) then
         if (any(abs(ref%BlCrvAng-atan(2*ref%BlSpn))>4*epsilon(span))) error stop 'quadratic'
      end if
      if (group==2 .and. any(ref%BlCrvAng/=0)) error stop 'flat blade'
      if (got%NumBlNds/=n .or. size(got%BlCrvAng)/=n) error stop 'shape'
      if (.not.same(got%BlSpn,original%BlSpn) .or. .not.same(got%BlTwist,original%BlTwist) .or. &
          .not.same(got%BlChord,original%BlChord) .or. .not.same(got%BlCrvAC,original%BlCrvAC)) error stop 'inputs'
      do i=1,n
         if (.not.same(ref%BlCrvAng(i:i),got%BlCrvAng(i:i))) then
            print *, 'FAIL group,n,i',group,n,i,ref%BlCrvAng(i),got%BlCrvAng(i)
            error stop 'angle bits'
         end if
      end do
      write(unit) got%BlCrvAng
      total=total+n
   end subroutine

   logical function same(a,b)
      real(ReKi), intent(in) :: a(:),b(:)
      same=all(transfer(a,[0_int8])==transfer(b,[0_int8]))
   end function
end program

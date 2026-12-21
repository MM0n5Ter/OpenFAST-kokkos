program array_cant
   use iso_fortran_env, only: int8
   use NWTC_Library, only: ReKi
   use AeroDyn_Types, only: AD_BladePropsType
   use AeroDyn_IO, only: candidate => setCantAngle
   use AeroDyn_IO_ref, only: oracle => setCantAngle
   implicit none
   integer :: which
   do which=1,5
      call compare_arrays(which)
   end do
   print *, 'PASS array cases=5'
contains
   subroutine compare_arrays(which)
      integer, intent(in) :: which
      type(AD_BladePropsType) :: ref, got
      integer, parameter :: n=5
      integer :: first
      ref%NumBlNds=n
      ref%BlSpn=[0,1,3,5,8]
      ref%BlTwist=[0,0,0,0,0]
      ref%BlChord=[4,3,3,2,1]
      ref%BlCrvAC=ref%BlSpn**2
      got=ref
      first=1
      select case(which)
      case(1)
         ! Leave both outputs unallocated.
      case(2)
         allocate(ref%BlCrvAng(0),got%BlCrvAng(0))
      case(3)
         allocate(ref%BlCrvAng(2),got%BlCrvAng(2))
      case(4)
         allocate(ref%BlCrvAng(9),got%BlCrvAng(9))
      case(5)
         first=-2
         allocate(ref%BlCrvAng(first:first+n-1),got%BlCrvAng(first:first+n-1))
      end select
      call oracle(ref)
      call candidate(got)
      if (.not.allocated(ref%BlCrvAng) .or. .not.allocated(got%BlCrvAng)) error stop 'allocation'
      if (size(ref%BlCrvAng)/=n .or. size(got%BlCrvAng)/=n) error stop 'extent'
      if (lbound(ref%BlCrvAng,1)/=first .or. lbound(got%BlCrvAng,1)/=first) error stop 'lower bound'
      if (any(abs(ref%BlCrvAng-atan(2*ref%BlSpn))>4*epsilon(1._ReKi))) error stop 'quadratic'
      if (any(transfer(ref%BlCrvAng,[0_int8])/=transfer(got%BlCrvAng,[0_int8]))) error stop 'bits'
      print *, which, lbound(got%BlCrvAng), ubound(got%BlCrvAng)
   end subroutine
end program

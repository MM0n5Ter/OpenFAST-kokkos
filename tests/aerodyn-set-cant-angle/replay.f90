program replay
   use iso_fortran_env, only: int8, iostat_end
   use NWTC_Library, only: ReKi
   use AeroDyn_Types, only: AD_BladePropsType
   use AeroDyn_IO, only: setCantAngle
   implicit none
   integer :: f, stat, k, n
   open(newunit=f,file='cant.bin',access='stream',form='unformatted',status='old')
   do k=1,3
      block
         type(AD_BladePropsType) :: b
         real(ReKi), allocatable :: expected(:)
         read(f) n
         if (n/=51) error stop 'blade size'
         b%NumBlNds=n
         allocate(b%BlSpn(n),b%BlChord(n),b%BlTwist(n),b%BlCrvAC(n),b%BlCrvAng(n),expected(n))
         read(f) b%BlSpn,b%BlChord,b%BlTwist,b%BlCrvAC,b%BlCrvAng,expected
         if (all(expected==0)) error stop 'trivial angles'
         call setCantAngle(b)
         if (any(transfer(expected,[0_int8])/=transfer(b%BlCrvAng,[0_int8]))) error stop 'cant bits'
      end block
   end do
   read(f,iostat=stat) n
   if (stat/=iostat_end) error stop 'extra call'
   close(f)
   print *, 'PASS Helix 3 blades, 153 angles'
end program

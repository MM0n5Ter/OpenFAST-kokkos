program edges
   use iso_fortran_env, only: int8
   use NWTC_Library, only: NWTC_Init, ErrMsgLen, ErrID_None, ErrID_Warn, ErrID_Fatal
   use AeroDyn_Types, only: AD_BladePropsType
   use AeroDyn_IO, only: candidate=>ReadBladeInputs
   use AeroDyn_IO_ref, only: oracle=>ReadBladeInputs
   implicit none
   integer :: j
   call NWTC_Init(EchoLibVer=.false.)
   do j=1,8
      call probe(j)
   end do
   print *, 'PASS edge cases=8'
contains
   subroutine probe(k)
      integer, intent(in) :: k
      type(AD_BladePropsType) :: a,b
      character(ErrMsgLen) :: ma,mb
      character(32) :: file
      integer :: f,sa,sb,width
      logical :: fa,fb,opened
      write(file,'("edge-",i0,".dat")') k
      if (k/=1) then
         open(newunit=f,file=file,status='new',action='write')
         write(f,'(a)') 'Header','Description','Blade properties'
         if (k==2) then
            write(f,'(a)') 'bad NumBlNds'
         else
            write(f,'(i0,a)') merge(0,3,k==7),' NumBlNds'
            if (k/=3) then
               if (k==5) then
                  write(f,'(a)') 'BlSpn BlCrvAC BlSwpAC BlCrvAng BlTwist BlAFID'
               else
                  write(f,'(a)') 'BlSpn BlCrvAC BlSwpAC BlCrvAng BlTwist BlChord BlAFID'
               end if
               write(f,'(a)') 'units'
               if (k/=7) write(f,'(a)') '0 0 0 1 30 2 1'
               if (k==8) write(f,'(a)') '1 0 0 2 20 2 1','2 0 0 3 10 1 1'
            end if
         end if
         close(f)
      end if
      if (k==4) then
         allocate(a%BlCam(1),b%BlCam(1))
         a%BlCam=-91
         b%BlCam=-91
      end if
      fa=.false.
      fb=.false.
      width=merge(17,ErrMsgLen,k==8)
      call oracle(trim(file),a,merge(2,1,k==8),-1,fa,sa,ma(:width))
      call candidate(trim(file),b,merge(2,1,k==8),-1,fb,sb,mb(:width))
      inquire(file=file,opened=opened)
      print *,k,sa,sb,fa,fb,opened,trim(ma(:min(width,96)))
      if (sa/=sb.or.ma(:width)/=mb(:width).or.(fa.neqv.fb).or.opened) error stop 'API mismatch'
      if (allocated(a%BlTwist).neqv.allocated(b%BlTwist)) error stop 'allocation'
      select case(k)
      case(1:6)
         if (sa/=ErrID_Fatal.or.fa) error stop 'early return'
         if (k==4) then
            if (any(a%BlCam/=-91).or.any(b%BlCam/=-91)) error stop 'preallocated array'
         else if (k==6) then
            if (a%BlTwist(1)/=30.or.b%BlTwist(1)/=30) error stop 'partial read'
         end if
      case(7)
         if (sa/=ErrID_None.or.fa.or.size(a%BlCrvAng)/=0.or.size(b%BlCrvAng)/=0) error stop 'empty'
      case(8)
         if (sa/=ErrID_Warn.or..not.fa.or.any(b%BlCrvAng/=0)) error stop 'truncated warning'
         if (any(transfer(a%BlTwist,[0_int8])/=transfer(b%BlTwist,[0_int8]))) error stop 'twist'
      end select
   end subroutine
end program

program l0_blade
   use iso_fortran_env, only: int8, int64
   use NWTC_Library, only: ReKi, D2R, NWTC_Init, ErrID_None, ErrID_Warn, ErrID_Fatal, ErrMsgLen
   use AeroDyn_Types, only: AD_BladePropsType, APM_BEM_Polar
   use AeroDyn_IO, only: candidate=>ReadBladeInputs
   use AeroDyn_IO_ref, only: oracle=>ReadBladeInputs
   implicit none
   integer :: stream, j, seed, total, pairs, n, model, layout, curved
   integer(int64) :: state
   real(ReKi) :: factor
   call NWTC_Init(EchoLibVer=.false.)
   factor=D2R
   if (factor<=0) error stop 'library constants'
   open(newunit=stream,file='blade.bin',status='new',access='stream',form='unformatted')
   state=1
   total=0
   pairs=0
   call check(3,1,1,3,1)
   call check(5,1,1,0,2)
   call check(5,2,1,2,3)
   call check(7,3,0,3,4)
   call check(4,3,2,1,5)
   D2R=0.125_ReKi
   call check(17,1,1,7,6)
   D2R=factor
   call check(4,2,1,1,7)
   call check(1001,3,2,1000,8)
   do seed=1,7,6
      state=seed
      do j=1,200
         n=3+mod(next(),38)
         model=1+mod(next(),3)
         layout=mod(next(),3)
         curved=mod(next(),n+1)
         call check(n,model,layout,curved,9)
      end do
   end do
   close(stream)
   print *, 'PASS pairs=',pairs,' rows=',total
contains
   integer function next()
      state=mod(state*48271_int64,2147483647_int64)
      next=int(state)
   end function

   logical function same(a,b)
      real(ReKi), intent(in) :: a(:),b(:)
      same=all(transfer(a,[0_int8])==transfer(b,[0_int8]))
   end function

   subroutine check(count,proj,order,bend,group)
      integer, intent(in) :: count,proj,order,bend,group
      type(AD_BladePropsType) :: a,b
      real(ReKi) :: twist(count),angle(count),offset(count)
      character(ErrMsgLen) :: ma,mb
      logical :: fa,fb,expected
      integer :: sa,sb,w,k
      pairs=pairs+1
      open(newunit=w,file='fixture.dat',status='replace',action='write')
      write(w,'(a)') 'Blade definition','Generated fixture','Blade properties'
      write(w,'(i0,a)') count,' NumBlNds - number of stations'
      select case(order)
      case(0)
         write(w,'(a)') 'BlSpn BlCrvAC BlSwpAC BlTwist BlChord BlAFID'
      case(1)
         write(w,'(a)') 'BlSpn BlCrvAC BlSwpAC BlCrvAng BlTwist BlChord BlAFID'
      case(2)
         write(w,'(a)') 'BlTwist BlAFID BlCrvAng BlChord BlSpn BlSwpAC BlCrvAC BlCb'
      end select
      write(w,'(a)') 'units'
      offset=0
      offset(2)=-0._ReKi
      if (bend>0) offset(bend)=-0.125_ReKi
      if (group==5) offset(1)=1.e-25_ReKi
      do k=1,count
         twist(k)=(mod(next(),11521)-5760)/16._ReKi
         angle(k)=(mod(next(),5761)-2880)/16._ReKi
         if (k==1) twist(k)=-0._ReKi
         if (order==0) angle(k)=0
         if (group==7.and.k==count) then
            write(w,'(a)') '3 0 0 1 invalid 2 1'
         else
            select case(order)
            case(0)
               write(w,'(*(g0,1x))') k-1,offset(k),0,twist(k),2,1
            case(1)
               write(w,'(*(g0,1x))') k-1,offset(k),0,angle(k),twist(k),2,1
            case(2)
               write(w,'(*(g0,1x))') twist(k),1,angle(k),2,k-1,0,offset(k),0.5_ReKi
            end select
         end if
      end do
      close(w)
      expected=proj==APM_BEM_Polar.or.order==0
      fa=.not.expected
      fb=fa
      call oracle('fixture.dat',a,proj,-1,fa,sa,ma)
      call candidate('fixture.dat',b,proj,-1,fb,sb,mb)
      if (sa/=sb.or.ma/=mb.or.(fa.neqv.fb)) error stop 'API mismatch'
      if (a%NumBlNds/=count.or.b%NumBlNds/=count) error stop 'count'
      write(stream) count,sb,fb,mb
      if (group==7) then
         if (sa/=ErrID_Fatal.or.index(ma,'row 4')==0.or.fa) error stop 'bad row'
         if (.not.same(b%BlTwist(:3),twist(:3)).or..not.same(a%BlTwist(:3),twist(:3))) error stop 'partial'
         return
      end if
      if (sa/=merge(ErrID_Warn,ErrID_None,proj==2.and.order/=0).or.(fa.neqv.expected)) then
         print *, group,sa,trim(ma)
         error stop 'unexpected status'
      end if
      if (sa==ErrID_Warn.and.index(ma,'overwrite')==0) error stop 'warning'
      if (.not.same(a%BlTwist,twist*D2R)) error stop 'expected twist'
      angle=angle*D2R
      if (bend==0) angle=0
      if (.not.same(a%BlCrvAng,angle).or..not.same(a%BlCrvAC,offset)) error stop 'expected curvature'
      if (.not.same(a%BlTwist,b%BlTwist).or..not.same(a%BlCrvAng,b%BlCrvAng).or. &
          .not.same(a%BlCrvAC,b%BlCrvAC)) then
         print *, 'FAIL pair',pairs
         error stop 'angle bits'
      end if
      if (any(a%BlAFID/=b%BlAFID).or..not.same(a%BlCb,b%BlCb).or..not.same(a%BlChord,b%BlChord)) error stop 'other'
      write(stream) b%BlTwist,b%BlCrvAng,b%BlCrvAC
      total=total+count
   end subroutine
end program

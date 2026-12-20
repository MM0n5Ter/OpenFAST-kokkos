program l0_vtk
   use iso_fortran_env, only: int8, int32
   use ieee_arithmetic
   use NWTC_Library
   use AeroDyn_Types, only: AD_VTK_BLSurfaceType, AD_InitOutputType, AD_InputType, AD_VTK_RotSurfaceType
   use AeroDyn_IO, only: parent => AD_SetVTKSurface, candidate => AD_SetVTKDefaultBladeParams
   use AeroDyn_IO_ref, only: parent_ref => AD_SetVTKSurface, oracle => AD_SetVTKDefaultBladeParams
   implicit none

   type(AD_VTK_BLSurfaceType) :: ref, got
   real(ReKi) :: xyz(3,5), chords(5)
   character(32) :: mode
   integer :: k, mlen, pairs, words, dump, batch_seed=0, batch_case=0
   integer, parameter :: levels(4)=[0,1,4,5]
   pairs=0
   words=0
   open(newunit=dump,file='pairs.bin',form='unformatted',access='stream',status='replace')
   call get_command_argument(1,mode)
   xyz=0
   xyz(1,:)=[0,10,20,50,100]
   chords=[4.5_ReKi,3.25_ReKi,2.75_ReKi,1.25_ReKi,0.625_ReKi]
   call pair('V01',xyz,5,1,3,1,chords,ref,got,0,ErrMsgLen)
   call release(ref,got)
   do k=1,size(levels)
      do mlen=1,ErrMsgLen,ErrMsgLen-1
         call pair('E01',xyz,5,1,3,1,chords,ref,got,levels(k),mlen)
         call release(ref,got)
      end do
   end do
   do k=1,2
      if (k==1) then
         allocate(ref%AirfoilCoords(2,66,5))
      else
         allocate(ref%AirfoilCoords(0:2,3:6,-1:1))
      end if
      ref%AirfoilCoords=-812.25_SiKi
      allocate(got%AirfoilCoords,source=ref%AirfoilCoords)
      call pair('E02',xyz,5,1,3,1,chords,ref,got,0,ErrMsgLen)
      call release(ref,got)
   end do
   call pair('E02-first',xyz,5,1,3,1,chords,ref,got,0,ErrMsgLen)
   call pair('E02',xyz,5,1,3,1,chords,ref,got,1,ErrMsgLen)
   call release(ref,got)
   if (mode=='all') then
      call extended()
      call caller()
   end if
   close(dump)
   print '(a,i0,a,i0)', 'PASS pairs=',pairs,' compared_R4_words=',words

contains
   subroutine release(a,b)
      type(AD_VTK_BLSurfaceType) :: a,b
      deallocate(a%AirfoilCoords,b%AirfoilCoords)
   end subroutine

   subroutine pair(id,coords,tip,root,cyl,how,v,a,b,seed,lenmsg)
      character(*), intent(in) :: id
      real(ReKi), intent(in) :: coords(:,:),v(:)
      integer, intent(in) :: tip,root,cyl,how,seed,lenmsg
      type(AD_VTK_BLSurfaceType) :: a,b
      type(MeshType) :: ma,mb
      real(ReKi), allocatable, target :: pa(:,:),pb(:,:),saved(:,:)
      real(ReKi), allocatable :: ca(:),cb(:),orig(:),missing(:)
      real(SiKi), allocatable :: old(:,:,:)
      integer(int32), allocatable :: ia(:),ib(:)
      character(lenmsg) :: ta,tb
      integer :: sa,sb,n,step,q,i,lo(3),hi(3)
      character(12) :: state
      logical :: pre
      n=size(coords,2)
      step=merge(2,1,how==3)
      allocate(pa(3,step*n+2),ca(-1:step*n+3))
      pa=-991.25_ReKi
      pa(:,2:step*n+1:step)=coords
      pb=pa
      saved=pa
      ca=-773.75_ReKi
      ca(-1:step*n-2:step)=v
      cb=ca
      orig=ca
      ma%NNodes=n
      mb%NNodes=n
      ma%Position=>pa(:,2:step*n+1:step)
      mb%Position=>pb(:,2:step*n+1:step)
      if (id=='V05-motion') then
         allocate(ma%TranslationDisp(3,n),mb%TranslationDisp(3,n),ma%Orientation(3,3,n),mb%Orientation(3,3,n))
         ma%TranslationDisp=91
         mb%TranslationDisp=-33
         ma%Orientation=0
         mb%Orientation=0
         do i=1,3
            ma%Orientation(i,i,:)=1
            mb%Orientation(i,i,:)=merge(1,-1,i==3)
         end do
      end if
      pre=allocated(a%AirfoilCoords)
      if (pre) then
         old=a%AirfoilCoords
         lo=lbound(a%AirfoilCoords)
         hi=ubound(a%AirfoilCoords)
      else
         lo=1
         hi=[2,66,n]
      end if
      ! These are backing-store probes. INTENT(OUT) does not preserve a seed by contract.
      sa=seed
      sb=seed
      ta=' '
      if (id=='E01'.or.seed/=0) ta=repeat(achar(65+seed),min(6,lenmsg))
      tb=ta
      select case(how)
      case(0)
         call oracle(ma,a,tip,root,cyl,sa,ta)
         call candidate(mb,b,tip,root,cyl,sb,tb)
      case(1)
         call oracle(ma,a,tip,root,cyl,sa,ta,ca)
         call candidate(mb,b,tip,root,cyl,sb,tb,cb)
      case(2)
         call oracle(ma,a,tip,root,cyl,sa,ta,missing)
         call candidate(mb,b,tip,root,cyl,sb,tb,missing)
      case(3)
         call oracle(ma,a,tip,root,cyl,sa,ta,ca(-1:step*n-2:step))
         call candidate(mb,b,tip,root,cyl,sb,tb,cb(-1:step*n-2:step))
      end select
      if (.not.allocated(a%AirfoilCoords).or..not.allocated(b%AirfoilCoords)) error stop 'allocation'
      if (any(lbound(a%AirfoilCoords)/=lo).or.any(lbound(b%AirfoilCoords)/=lo).or. &
          any(ubound(a%AirfoilCoords)/=hi).or.any(ubound(b%AirfoilCoords)/=hi)) error stop 'bounds'
      if (sa/=sb.or.ta/=tb) error stop 'raw status/message mismatch'
      if (ma%NNodes/=n.or.mb%NNodes/=n.or..not.associated(ma%Position,pa(:,2:step*n+1:step)).or. &
          .not.associated(mb%Position,pb(:,2:step*n+1:step))) error stop 'mesh state'
      if (id=='V05-motion') then
         if (any(ma%TranslationDisp/=91).or.any(mb%TranslationDisp/=-33)) error stop 'motion input'
         deallocate(ma%TranslationDisp,mb%TranslationDisp,ma%Orientation,mb%Orientation)
      end if
      if (any(transfer(pa,[0_int8])/=transfer(saved,[0_int8])).or. &
          any(transfer(pb,[0_int8])/=transfer(saved,[0_int8])).or. &
          any(transfer(ca,[0_int8])/=transfer(orig,[0_int8])).or. &
          any(transfer(cb,[0_int8])/=transfer(orig,[0_int8]))) error stop 'input guard'
      ia=transfer(a%AirfoilCoords,[0_int32])
      ib=transfer(b%AirfoilCoords,[0_int32])
      if (any(ia/=ib)) then
         print *, 'seed/case',batch_seed,batch_case
         q=findloc(ia/=ib,.true.,dim=1)-1
         print '(a,4i7,2z10.8)',id,pairs+1,mod(q,2)+1,mod(q/2,66)+1,q/132+1,ia(q+1),ib(q+1)
         error stop 'coordinate bits'
      end if
      state='filled'
      if (pre) then
         if (any(ia/=transfer(old,[0_int32]))) error stop 'preallocated output modified'
         state='retained'
      else if (all(ia==0)) then
         state='zero-only'
         if (id/='E01') error stop 'unexpected zero fill'
      else
         if (.not.all(ieee_is_finite(a%AirfoilCoords))) error stop 'nonfinite'
         if (id=='V01'.or.id=='E01') then
            if (a%AirfoilCoords(2,1,1)/=2.25_SiKi.or.a%AirfoilCoords(2,1,5)/=0.390625_SiKi) error stop 'witness'
         end if
      end if
      pairs=pairs+1
      words=words+size(ia)
      write(dump) pairs,sa,ta,lo,hi,ia
      if (id/='V11') print '(a,4i6,1x,a,1x,a)',id,n,seed,lenmsg,sa,trim(state),trim(ta)
   end subroutine
   subroutine check(id,p,tip,root,cyl,how,c)
      character(*), intent(in) :: id
      real(ReKi), intent(in) :: p(:,:),c(:)
      integer, intent(in) :: tip,root,cyl,how
      type(AD_VTK_BLSurfaceType) :: a,b
      call pair(id,p,tip,root,cyl,how,c,a,b,0,ErrMsgLen)
      call release(a,b)
   end subroutine

   subroutine extended()
      real(ReKi) :: p(3,7),c(7),base
      type(AD_VTK_BLSurfaceType) :: a,b,other,other_ref
      integer(int32), allocatable :: held(:),held_b(:)
      integer :: j
      p=0
      c=[4,3,2,5,1,2,3]
      call pair('V02',xyz,5,1,3,0,chords,a,b,0,ErrMsgLen)
      held=transfer(b%AirfoilCoords,[0_int32])
      call release(a,b)
      call pair('V02',xyz,5,1,3,2,chords,a,b,0,ErrMsgLen)
      if (any(held/=transfer(b%AirfoilCoords,[0_int32]))) error stop 'optional presence'
      call release(a,b)
      p(1,1:5)=[0._SiKi,nearest(22._SiKi,-1._SiKi),22._SiKi,nearest(22._SiKi,1._SiKi),100._SiKi]
      do j=0,1
         call check('V03',p(:,:5),5,1,1,j,chords)
      end do
      p(1,:)=[0._SiKi,nearest(30._SiKi,1._SiKi),30._SiKi,-30._SiKi,nearest(30._SiKi,-1._SiKi),4._SiKi,100._SiKi]
      call pair('V04',p,7,1,3,1,c,a,b,0,ErrMsgLen)
      if (any(b%AirfoilCoords(2,1,[3,4,5])/=[1._SiKi,2.5_SiKi,0.5_SiKi])) error stop 'tie'
      if (b%AirfoilCoords(2,1,2)/=1.875_SiKi) error stop 'outside cylinder'
      call release(a,b)
      p=reshape([12,3,4, 3,4,0, 0,0,0, 1,1,1, 0,0,0, 14,4,7, 2,2,2],[3,7])
      p=p+spread([17._ReKi,-5._ReKi,11._ReKi],2,7)
      call pair('V05',p,1,3,4,0,c,a,b,0,ErrMsgLen)
      held=transfer(b%AirfoilCoords,[0_int32])
      call release(a,b)
      call pair('V05-motion',p,1,3,4,0,c,a,b,0,ErrMsgLen)
      if (any(held/=transfer(b%AirfoilCoords,[0_int32]))) error stop 'motion'
      call release(a,b)
      do j=2,4
         call check('V06',xyz(:,:j),j,1,min(3,j),1,chords(:j))
      end do
      call check('V06',xyz,5,1,5,0,chords)
      c=[0._ReKi,-0._ReKi,-1.25_ReKi,1._ReKi+2._ReKi**(-25),-2.5_ReKi,0._ReKi,-0._ReKi]
      call check('V07',p,1,3,4,1,c)
      call pair('V08',p,1,3,4,1,c,a,b,0,ErrMsgLen)
      held=transfer(b%AirfoilCoords,[0_int32])
      call release(a,b)
      call pair('V08',p,1,3,4,3,c,a,b,0,ErrMsgLen)
      if (any(held/=transfer(b%AirfoilCoords,[0_int32]))) error stop 'stride'
      call release(a,b)
      base=merge(2._ReKi**28,2._ReKi**10,ReKi==R8Ki)
      p=base+p/8._ReKi
      call check('V09',p,1,3,4,0,c)
      call pair('V10',xyz,5,1,3,1,chords,a,b,0,ErrMsgLen)
      held=transfer(b%AirfoilCoords,[0_int32])
      call pair('V10',p,1,3,4,1,c,other_ref,other,0,ErrMsgLen)
      if (any(held/=transfer(b%AirfoilCoords,[0_int32]))) error stop 'instance A'
      held_b=transfer(other%AirfoilCoords,[0_int32])
      call release(a,b)
      call pair('V10',xyz,5,1,3,1,chords,a,b,0,ErrMsgLen)
      if (any(held/=transfer(b%AirfoilCoords,[0_int32])).or. &
          any(held_b/=transfer(other%AirfoilCoords,[0_int32]))) error stop 'instance B'
      call release(a,b)
      call release(other_ref,other)
      call random_batch(1)
      call random_batch(7)
   end subroutine

   subroutine random_batch(seed)
      integer, intent(in) :: seed
      integer, allocatable :: seeds(:)
      real(ReKi) :: p(3,145),c(145),u(4)
      integer :: j,n,root,tip,cyl,count,initial
      call random_seed(size=count)
      allocate(seeds(count))
      seeds=seed
      call random_seed(put=seeds)
      initial=words
      batch_seed=seed
      do j=1,200
         batch_case=j
         call random_number(u)
         n=2+int(u(1)*144)
         if (j==1) n=145
         root=1+int(u(2)*n)
         tip=1+mod(root+int(u(3)*(n-1)),n)
         cyl=1+int(u(4)*n)
         call random_number(p)
         p=100._ReKi*p
         if (n>2.and.mod(j,3)==0) then
            cyl=1+mod(root,n)
            if (cyl==tip) cyl=1+mod(cyl,n)
            p(:,cyl)=p(:,root)
         end if
         call random_number(c)
         c=0.1_ReKi+5._ReKi*c
         call check('V11',p(:,:n),tip,root,cyl,mod(j,2),c(:n))
      end do
      print '(a,3i10)','V11 seed/cases/words ',seed,200,words-initial
   end subroutine

   subroutine caller()
      type(AD_InitOutputType) :: ia,ib
      type(AD_InputType) :: ua,ub
      type(AD_VTK_RotSurfaceType), allocatable :: a(:),b(:)
      real(ReKi), target :: pa(3,5),pb(3,5)
      character(ErrMsgLen) :: ta,tb
      integer :: j,k,sa,sb
      allocate(ia%rotors(2),ua%rotors(2),ub%rotors(2))
      allocate(ia%rotors(1)%BladeShape(1),ia%rotors(2)%BladeProps(2))
      allocate(ia%rotors(1)%BladeShape(1)%AirfoilCoords(2,4,5))
      ia%rotors(1)%BladeShape(1)%AirfoilCoords=-31.5_SiKi
      pa=xyz
      pb=xyz
      do j=1,2
         allocate(ua%rotors(j)%BladeMotion(j),ub%rotors(j)%BladeMotion(j))
         do k=1,j
            ua%rotors(j)%BladeMotion(k)%NNodes=5
            ub%rotors(j)%BladeMotion(k)%NNodes=5
            ua%rotors(j)%BladeMotion(k)%Position=>pa
            ub%rotors(j)%BladeMotion(k)%Position=>pb
         end do
         ia%rotors(2)%BladeProps(j)%BlChord=chords*j
      end do
      ib=ia
      call parent_ref(ia,ua,a,sa,ta)
      call parent(ib,ub,b,sb,tb)
      if (sa/=0.or.sb/=0.or.ta/=tb) error stop 'parent status'
      if (allocated(ia%rotors(1)%BladeShape(1)%AirfoilCoords).or. &
          allocated(ib%rotors(1)%BladeShape(1)%AirfoilCoords)) error stop 'move'
      if (any(shape(a(1)%BladeShape(1)%AirfoilCoords)/=[2,4,5]).or. &
          any(shape(b(1)%BladeShape(1)%AirfoilCoords)/=[2,4,5])) error stop 'profile bounds'
      if (any(a(1)%BladeShape(1)%AirfoilCoords/=-31.5_SiKi).or. &
          any(b(1)%BladeShape(1)%AirfoilCoords/=-31.5_SiKi)) error stop 'profile'
      do j=1,2
         call pair('I03',xyz,5,1,3,1,chords*j,ref,got,0,ErrMsgLen)
         if (any(transfer(a(2)%BladeShape(j)%AirfoilCoords,[0_int32])/=transfer(ref%AirfoilCoords,[0_int32])).or. &
             any(transfer(b(2)%BladeShape(j)%AirfoilCoords,[0_int32])/=transfer(ref%AirfoilCoords,[0_int32]))) error stop 'fallback'
         call release(ref,got)
      end do
      a(2)%BladeShape(1)%AirfoilCoords=-7._SiKi
      b(2)%BladeShape(1)%AirfoilCoords=-7._SiKi
      call parent_ref(ia,ua,a,sa,ta)
      call parent(ib,ub,b,sb,tb)
      if (sa/=0.or.ta/=tb.or.any(a(2)%BladeShape(1)%AirfoilCoords/=-7._SiKi)) error stop 'cached pin'
      if (sb/=0.or.any(b(2)%BladeShape(1)%AirfoilCoords/=-7._SiKi)) error stop 'cached'
      print '(a)','I01 cached, I02 move, I03 two fallback blades PASS'
   end subroutine
end program

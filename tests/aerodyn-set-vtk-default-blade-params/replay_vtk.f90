! Replay a single caller-side stream record from AD_SetVTKSurface.
program replay_vtk
   use iso_fortran_env, only: int8, int32, int64
   use ieee_arithmetic
   use NWTC_Library
   use AeroDyn_Types, only: AD_VTK_BLSurfaceType
   use AeroDyn_IO, only: AD_SetVTKDefaultBladeParams
   implicit none
   type(MeshType) :: mesh
   type(AD_VTK_BLSurfaceType) :: blade
   real(ReKi), allocatable, target :: xyz(:,:)
   real(ReKi), allocatable :: chord(:)
   character(ErrMsgLen) :: msg, expected_msg
   character(2048) :: path
   integer :: unit, rotor, k, n, tip, root, cyl, stat, expected_stat, lo(3), hi(3), prec, nc, j, i
   integer(int64) :: pos, length
   integer(int8), allocatable :: saved_xyz(:), saved_chord(:)
   integer(int32), allocatable :: expected(:), actual(:)
   logical :: before, after

   call get_command_argument(1,path)
   open(newunit=unit,file=trim(path),status='old',action='read',access='stream',form='unformatted')
   read(unit) prec,rotor,k,n,tip,root,cyl,nc,stat,msg,before
   if (prec/=storage_size(1._ReKi).or.n<4.or.nc/=n.or.before) error stop 'unexpected capture'
   if (root/=1.or.tip/=n.or.cyl/=3.or.rotor/=1) error stop 'caller indices'
   allocate(xyz(3,n),chord(n),expected(132*n))
   read(unit) xyz,chord
   read(unit) expected_stat,expected_msg,after
   if (.not.after.or.expected_stat/=ErrID_None) error stop 'unsuccessful live call'
   read(unit) lo,hi,expected
   allocate(saved_xyz(3*n*prec/8),saved_chord(n*prec/8))
   read(unit) saved_xyz,saved_chord
   if (any(transfer(xyz,[0_int8])/=saved_xyz).or.any(transfer(chord,[0_int8])/=saved_chord)) error stop 'live input write'
   inquire(unit=unit,pos=pos,size=length)
   close(unit)
   if (pos/=length+1.or.any(lo/=1).or.any(hi/=[2,66,n])) error stop 'bad output record'
   if (all(expected==0)) error stop 'zero-only live result'

   mesh%NNodes=n
   mesh%Position=>xyz
   call AD_SetVTKDefaultBladeParams(mesh,blade,tip,root,cyl,stat,msg,BlChord=chord)
   if (stat/=expected_stat.or.msg/=expected_msg) error stop 'observed status or message'
   if (.not.allocated(blade%AirfoilCoords)) error stop 'missing output'
   if (any(lbound(blade%AirfoilCoords)/=lo).or.any(ubound(blade%AirfoilCoords)/=hi)) error stop 'bounds'
   if (mesh%NNodes/=n.or..not.associated(mesh%Position,xyz)) error stop 'mesh association'
   if (any(transfer(xyz,[0_int8])/=saved_xyz).or.any(transfer(chord,[0_int8])/=saved_chord)) error stop 'input changed'
   actual=transfer(blade%AirfoilCoords,[0_int32])
   if (any(actual/=expected)) then
      i=findloc(actual/=expected,.true.,dim=1)-1
      print '(a,3i6,2z10.8)','component/point/node ',mod(i,2)+1,mod(i/2,66)+1,i/132+1,expected(i+1),actual(i+1)
      error stop 'coordinate mismatch'
   end if
   if (.not.all(ieee_is_finite(blade%AirfoilCoords))) error stop 'nonfinite'
   do j=1,n
      if (chord(j)>0.and.all(blade%AirfoilCoords(:,:,j)==0)) error stop 'empty section'
   end do
   print '(a,4(1x,i0))','PASS',rotor,k,n,size(actual)
end program

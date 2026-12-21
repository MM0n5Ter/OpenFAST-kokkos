! Measure a complete allocation/fill/release cycle on a saved R8 caller record.
program time_setup
   use iso_fortran_env, only: int32, int64
   use NWTC_Library
   use AeroDyn_Types, only: AD_VTK_BLSurfaceType
   use AeroDyn_IO, only: AD_SetVTKDefaultBladeParams
   implicit none
   type(MeshType) :: mesh
   type(AD_VTK_BLSurfaceType) :: blade
   real(ReKi), allocatable, target :: xyz(:,:)
   real(ReKi), allocatable :: chord(:)
   character(ErrMsgLen) :: msg, seed_msg
   character(2048) :: path
   integer :: unit, prec, rotor, k, n, tip, root, cyl, nc, stat, seed, i, batch
   integer :: lo(3), hi(3)
   integer(int32), allocatable :: expected(:)
   integer(int64) :: start, finish, rate
   integer, parameter :: reps=10000
   logical :: allocated_before, allocated_after

   call get_command_argument(1,path)
   open(newunit=unit,file=trim(path),status='old',action='read',access='stream',form='unformatted')
   read(unit) prec,rotor,k,n,tip,root,cyl,nc,seed,seed_msg,allocated_before
   if (prec/=64.or.prec/=storage_size(1._ReKi).or.n<4.or.nc/=n.or.allocated_before) error stop 'bad input'
   allocate(xyz(3,n),chord(n),expected(132*n))
   read(unit) xyz,chord
   read(unit) stat,msg,allocated_after
   if (.not.allocated_after.or.stat/=0.or.seed/=0) error stop 'bad status'
   read(unit) lo,hi,expected
   close(unit)
   if (any(lo/=1).or.any(hi/=[2,66,n]).or.all(expected==0)) error stop 'invalid geometry'
   mesh%NNodes=n
   mesh%Position=>xyz
   ! Preserve the observed caller storage. The pin's OUT fields remain undefined.
   msg=seed_msg
   call system_clock(count_rate=rate)
   if (rate<=0) error stop 'clock unavailable'
   do batch=0,9
      call system_clock(start)
      do i=1,reps
         stat=seed
         call AD_SetVTKDefaultBladeParams(mesh,blade,tip,root,cyl,stat,msg,BlChord=chord)
         if (stat/=0.or..not.allocated(blade%AirfoilCoords)) error stop 'setup failed'
         if (i<reps) deallocate(blade%AirfoilCoords)
      end do
      call system_clock(finish)
      if (any(transfer(blade%AirfoilCoords,[0_int32])/=expected)) error stop 'geometry mismatch'
      deallocate(blade%AirfoilCoords)
      if (batch>0) print '(i0,a,i0,a,f12.6)', n,',',batch,',',1.d6*(finish-start)/rate/reps
   end do
end program

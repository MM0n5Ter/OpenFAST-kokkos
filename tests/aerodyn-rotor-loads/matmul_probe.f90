! One fixed-size row projection from AeroDyn_IO.f90:387, with the real R8 load binding.
program matmul_probe
  use iso_c_binding, only: c_double
  implicit none
  interface
    subroutine loads(dcm,force,moment,f,m) bind(C,name='ofk_output_loads_r8')
      import c_double
      real(c_double), intent(in) :: dcm(3,3),force(3),moment(3)
      real(c_double), intent(out) :: f(3),m(3)
    end subroutine
  end interface
  integer :: status
  real(c_double) :: a(3,3),v(3),ref(3),f(3),m(3)
  open(10,file='../vectors.bin',access='stream',form='unformatted',status='old',action='read')
  open(11,file='results.bin',access='stream',form='unformatted',status='new')
  do
    read(10,iostat=status) a,v
    if (is_iostat_end(status)) exit
    if (status/=0) error stop 'bad probe data'
    ref = matmul(a,v)
    call loads(a,v,v,f,m)
    if (any(f/=m)) error stop 'inconsistent projections'
    write(11) ref,f
  end do
  close(11)
  close(10)
end program

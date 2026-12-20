program probe
  implicit none
  interface
    subroutine pin_r8(n,turn,h,f,t) bind(C)
      integer,value :: n
      real(8),value :: turn
      real(8),intent(in) :: h(3,3)
      real(8),intent(out) :: f(3,3,n),t(3)
    end subroutine
  end interface
  integer :: b,k
  real(8) :: h(3,3),turn,f(3,3,3),t(3)
  open(10,file='active-r8/pin_trace/helix/trace.bin',access='stream',form='unformatted')
  read(10) b,k,h,turn
  close(10)
  call pin_r8(b,turn,h,f,t)
  open(11,file='win-trig.bin',access='stream',form='unformatted',status='new')
  write(11) t
  close(11)
end program

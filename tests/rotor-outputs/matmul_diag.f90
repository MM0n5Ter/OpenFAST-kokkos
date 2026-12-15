! Unit rotor-outputs: CPU diagnostic (build: gfortran -O3 -ffree-line-length-none -fno-trapping-math matmul_diag.f90; run on each CPU kind).
! Which summation does this CPU's libgfortran use for MATMUL(TRANSPOSE(O), v) and MATMUL(v, O) (3x3, R8)?
! Candidates per output i (p_k = O(k,i)*v(k)): P plain ((0+p1)+p2)+p3; F fma chain from +0 in k order;
! H fma(O(3,i), v3, p1 + p2) (2-wide vector reduction + scalar fused tail); R fma chain in reverse k order.
program matmul_diag
   implicit none
   integer, parameter :: N = 200000
   real(8), allocatable :: A(:,:,:)
   real(8) :: v(3), r(3), w(3), c(3,4)
   integer :: t, i, k, cnt(4,2), m
   integer(8) :: s
   allocate(A(3,3,1))
   cnt = 0; s = 12345
   do t = 1, N
      do k = 1, 3
         do i = 1, 3
            A(i,k,1) = rnd() * 2 - 1
         end do
         v(k) = (rnd() * 2 - 1) * 1000
      end do
      r = matmul(transpose(A(:,:,1)), v)
      w = matmul(v, A(:,:,1))
      do m = 1, 2
         do i = 1, 3
            c(i,1) = ((0.0d0 + A(1,i,1)*v(1)) + A(2,i,1)*v(2)) + A(3,i,1)*v(3)
            c(i,2) = ieee_fma3(A(3,i,1), v(3), ieee_fma3(A(2,i,1), v(2), ieee_fma3(A(1,i,1), v(1), 0.0d0)))
            c(i,3) = ieee_fma3(A(3,i,1), v(3), A(1,i,1)*v(1) + A(2,i,1)*v(2))
            c(i,4) = ieee_fma3(A(1,i,1), v(1), ieee_fma3(A(2,i,1), v(2), ieee_fma3(A(3,i,1), v(3), 0.0d0)))
         end do
         do k = 1, 4
            if (m == 1 .and. all(c(:,k) == r)) cnt(k,1) = cnt(k,1) + 1
            if (m == 2 .and. all(c(:,k) == w)) cnt(k,2) = cnt(k,2) + 1
         end do
      end do
   end do
   write(*,'(a,i0,a)') 'matmul_diag: ', N, ' random 3x3 products; matches of P F H R'
   write(*,'(a,4(1x,i0))') '  matmul(transpose(O), v):', cnt(:,1)
   write(*,'(a,4(1x,i0))') '  matmul(v, O):           ', cnt(:,2)
contains
   real(8) function rnd()
      s = mod(48271_8 * mod(s, 2147483647_8) + 1_8, 2147483647_8)
      rnd = real(s, 8) / 2147483647.0d0
   end function
   real(8) function ieee_fma3(a, b, c)
      use, intrinsic :: iso_c_binding
      real(8), intent(in) :: a, b, c
      interface
         real(c_double) function cfma(x, y, z) bind(C, name='fma')
            import :: c_double
            real(c_double), value :: x, y, z
         end function
      end interface
      ieee_fma3 = cfma(a, b, c)
   end function
end program

program l0_brent
   use NWTC_Library, only: ReKi
   use iso_c_binding, only: c_int
   use iso_fortran_env, only: int8
   implicit none
   interface
      subroutine trial(a,b,c,fa,fb,fc,m,tol,e,d,next_b,kind) &
#ifdef OPENFAST_DOUBLE_PRECISION
         bind(C, name='ofk_brent_step_r8')
#else
         bind(C, name='ofk_brent_step_r4')
#endif
         import :: ReKi, c_int
         real(ReKi), value :: a,b,c,fa,fb,fc,m,tol
         real(ReKi), intent(inout) :: e,d
         real(ReKi), intent(out) :: next_b
         integer(c_int), intent(out) :: kind
      end subroutine
   end interface

   real(ReKi), parameter :: values(*) = [-2.0_ReKi, -0.35_ReKi, 0.0_ReKi, 0.1_ReKi, 0.75_ReKi, 2.0_ReKi]
   real(ReKi), parameter :: tol = 0.01_ReKi
   real(ReKi) :: a,b,c,fa,fb,fc,m,e,d,eref,dref,next_b,next_ref
   integer :: ia, ic, i, j, k, h
   integer(c_int) :: kind, kindref
   integer :: counts(0:3) = 0
   integer :: minimum_step_counts(2) = 0

   integer, parameter :: samples = 200
   integer :: dump
   real(ReKi) :: draws(7)

   call start_sampling(dump)
   b = 0.1_ReKi
   do ia=1,size(values)
      do ic=1,size(values)
         a=values(ia)
         c=values(ic)
         m=0.5_ReKi*(c-b)
         do i=1,size(values)
            do j=1,size(values)
               do k=1,size(values)
                  fa=values(i)
                  fb=values(j)
                  fc=values(k)
                  ! Brent calls the step only with a live bracket and a nonzero residual at b.
                  if (abs(m)<=tol .or. fb==0 .or. fc==0 .or. sign(1.0_ReKi,fb)==sign(1.0_ReKi,fc)) cycle
                  do h=1,size(values)
                     e=values(h)
                     d=0.25_ReKi*e
                     eref=e
                     dref=d
                     call reference(a,b,c,fa,fb,fc,m,tol,eref,dref,next_ref,kindref)
                     call trial(a,b,c,fa,fb,fc,m,tol,e,d,next_b,kind)
                     if (kind/=kindref .or. any(transfer([e,d,next_b],[0_int8])/=transfer([eref,dref,next_ref],[0_int8]))) &
                        error stop 'Brent step differs from Fortran'
                     counts(kind)=counts(kind)+1
                     if (abs(dref)<=tol) then
                        if (m>0.0_ReKi) then
                           minimum_step_counts(1)=minimum_step_counts(1)+1
                        else
                           minimum_step_counts(2)=minimum_step_counts(2)+1
                        end if
                     end if
                  end do
               end do
            end do
         end do
      end do
   end do
   if (any(counts==0)) error stop 'Missing Brent branch coverage'
   if (any(minimum_step_counts==0)) error stop 'Missing Brent minimum step in one bracket direction'
   print *, 'Brent branch counts:',counts
   call check_trajectories()
   do i=1,samples
      call random_number(draws)
      a=draws(1)
      b=draws(2)
      c=b+merge(1,-1,mod(i,2)==0)*(draws(3)+3*tol)
      m=(c-b)/2
      fa=draws(4)
      fb=-draws(5)-tol
      fc=draws(6)+tol
      if (mod(i,3)==0) then
         a=c
         fa=fc
      end if
      e=draws(7)
      d=e/4
      eref=e
      dref=d
      call reference(a,b,c,fa,fb,fc,m,tol,eref,dref,next_ref,kindref)
      call trial(a,b,c,fa,fb,fc,m,tol,e,d,next_b,kind)
      if (kind/=kindref .or. any(transfer([e,d,next_b],[0_int8])/=transfer([eref,dref,next_ref],[0_int8]))) &
         error stop 'Random Brent step differs from Fortran'
      if (dump /= 0) write(dump) kind,e,d,next_b
   end do
   if (dump /= 0) close(dump)
contains
   include 'sampling.inc'
   subroutine check_trajectories()
      real(ReKi) :: pin_trace(64), port_trace(64), pin_root, port_root
      integer :: problem, pin_count, port_count

      do problem = 1, 5
         call solve(reference, problem, pin_trace, pin_count, pin_root)
         call solve(port_step, problem, port_trace, port_count, port_root)
         if (pin_count /= port_count) error stop 'Brent iteration counts differ'
         if (any(transfer(pin_trace(:pin_count), [0_int8]) /= &
                 transfer(port_trace(:port_count), [0_int8]))) error stop 'Brent residual evaluation points differ'
         if (any(transfer(pin_root, [0_int8]) /= transfer(port_root, [0_int8]))) &
            error stop 'Brent final roots differ'
      end do
      print *, 'Five complete Brent trial-step trajectories match'
   end subroutine check_trajectories

   subroutine solve(next_step, problem, trace, count, root)
      procedure(reference) :: next_step
      integer, intent(in) :: problem
      real(ReKi), intent(out) :: trace(64), root
      integer, intent(out) :: count
      real(ReKi) :: a,b,c,fa,fb,fc,d,e,m,tolerance,next_b
      integer(c_int) :: kind
      integer :: iteration

      a = -1.0_ReKi
      b = 2.0_ReKi
      fa = residual(a,problem)
      fb = residual(b,problem)
      if (sign(1.0_ReKi,fa) == sign(1.0_ReKi,fb)) error stop 'Invalid trajectory bracket'
      c = a
      fc = fa
      count = 0
      do iteration = 1, size(trace)
         if (iteration==1 .or. (fb>0 .and. fc>0) .or. (fb<=0 .and. fc<=0)) then
            c = a
            fc = fa
            e = b-a
            d = e
         end if
         if (abs(fc)<abs(fb)) then
            a = b
            b = c
            c = a
            fa = fb
            fb = fc
            fc = fa
         end if
         tolerance = 2.0_ReKi*epsilon(b)*abs(b) + 1.0e-6_ReKi
         m = 0.5_ReKi*(c-b)
         if (abs(m)<=tolerance .or. fb==0.0_ReKi) then
            root = b
            return
         end if
         call next_step(a,b,c,fa,fb,fc,m,tolerance,e,d,next_b,kind)
         a = b
         fa = fb
         b = next_b
         count = count+1
         trace(count) = b
         fb = residual(b,problem)
         if (abs(fb)<1.0e-7_ReKi) then
            root = b
            return
         end if
      end do
      error stop 'Synthetic Brent problem did not converge'
   end subroutine solve

   real(ReKi) function residual(x,problem)
      real(ReKi), intent(in) :: x
      integer, intent(in) :: problem

      select case (problem)
      case (1)
         residual = x-0.25_ReKi
      case (2)
         residual = x*x*x-0.7_ReKi
      case (3)
         residual = cos(x)-x
      case (4)
         residual = exp(x)-1.7_ReKi
      case (5)
         residual = (x-0.35_ReKi)**3
      end select
   end function residual

   subroutine port_step(a,b,c,fa,fb,fc,m,tol,e,d,next_b,kind)
      real(ReKi), intent(in) :: a,b,c,fa,fb,fc,m,tol
      real(ReKi), intent(inout) :: e,d
      real(ReKi), intent(out) :: next_b
      integer(c_int), intent(out) :: kind
      call trial(a,b,c,fa,fb,fc,m,tol,e,d,next_b,kind)
   end subroutine port_step

   ! Step formulas and ordering from the pinned mod_root1dim.f90.
   subroutine reference(a,b,c,fa,fb,fc,m,tol,e,d,next_b,kind)
      real(ReKi), intent(in) :: a,b,c,fa,fb,fc,m,tol
      real(ReKi), intent(inout) :: e,d
      real(ReKi), intent(out) :: next_b
      integer(c_int), intent(out) :: kind
      real(ReKi) :: s,p,q,r

      kind=0
      if (abs(e)>=tol .and. abs(fa)>abs(fb)) then
         s=fb/fa
         if (a/=c) then
            q=fa/fc
            r=fb/fc
            p=s*(2.0_ReKi*m*q*(q-r)-(b-a)*(r-1.0_ReKi))
            q=(q-1.0_ReKi)*(r-1.0_ReKi)*(s-1.0_ReKi)
            kind=1
         else
            p=2.0_ReKi*m*s
            q=1.0_ReKi-s
            kind=2
         end if
         if (p<=0.0_ReKi) then
            p=-p
         else
            q=-q
         end if
         s=e
         e=d
         if (2.0_ReKi*p>=3.0_ReKi*m*q-abs(tol*q) .or. p>=abs(0.5_ReKi*s*q)) then
            e=m
            d=m
            kind=3
         else
            d=p/q
         end if
      else
         e=m
         d=m
      end if
      if (abs(d)<=tol) then
         if (m>0.0_ReKi) then
            next_b=b+tol
         else
            next_b=b-tol
         end if
      else
         next_b=b+d
      end if
   end subroutine
end program

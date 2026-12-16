!> Unit ad-glue: ofk::Err::set (common/ofk_errstat.hpp) against NWTC's SetErrStat. Random sequences of calls on error
!! variables of several lengths (short ones so that the text is truncated), with empty, blank-padded and blank-led local
!! messages, status values 0..4 and a non-zero status with a stale message at the start. After every call the status
!! and the whole character variable must be equal. OFK_ET_SEED, OFK_ET_CASES (default 1, 20000).
program errstat_test
   use iso_c_binding
   use NWTC_Library
   implicit none
   interface
      subroutine ofk_et_init(stat, msg, cap) bind(C, name='ofk_et_init')
         import; integer(c_int), value :: stat, cap; character(kind=c_char), intent(in) :: msg(*)
      end subroutine
      subroutine ofk_et_set(lclStat, lclMsg, lenLcl, routine, lenR) bind(C, name='ofk_et_set')
         import; integer(c_int), value :: lclStat, lenLcl, lenR; character(kind=c_char), intent(in) :: lclMsg(*), routine(*)
      end subroutine
      subroutine ofk_et_get(stat, msg, cap) bind(C, name='ofk_et_get')
         import; integer(c_int), intent(out) :: stat; character(kind=c_char), intent(inout) :: msg(*); integer(c_int), value :: cap
      end subroutine
   end interface
   integer, parameter :: caps(6) = [1, 7, 20, 60, 200, ErrMsgLen]
   character(*), parameter :: names(5) = [character(28) :: 'AD_CalcOutput', 'RotCalcOutput', 'SetInputs', 'X', 'RotCalcConstrStateResidual']
   character(ErrMsgLen) :: big, cbig, lcl
   character(16) :: v
   integer :: seed, ncases, ic, is, cap, nsteps, st, cst, lst, ll, k, nfail, lv, es, ncalls, ntrunc
   real :: r(4)

   seed = 1; ncases = 20000
   call get_environment_variable('OFK_ET_SEED', v, lv, es);  if (es == 0 .and. lv > 0) read(v(1:lv), *) seed
   call get_environment_variable('OFK_ET_CASES', v, lv, es); if (es == 0 .and. lv > 0) read(v(1:lv), *) ncases
   call seed_rng(seed)
   nfail = 0; ncalls = 0; ntrunc = 0
   do ic = 1, ncases
      call random_number(r)
      cap = caps(1 + int(r(1)*size(caps)))
      nsteps = 1 + int(r(2)*8)
      ! start: ErrID_None with a clean or a stale message, or a status with a message
      st = merge(0, 1 + int(r(4)*4), r(3) < 0.7)
      big = ''
      if (r(3) > 0.4) big = 'stale text from the previous call'
      call ofk_et_init(st, big, cap)
      do is = 1, nsteps
         call random_number(r)
         lst = int(r(1)*5)                                  ! 0..4
         ll = int(r(2)*r(2)*300)                            ! length of the local message
         lcl = ''
         do k = 1, ll
            lcl(k:k) = achar(32 + mod(7*k + 13*is + ic, 90))  ! printable, with blanks
         end do
         if (r(3) < 0.2) lcl = ''                           ! empty
         if (r(3) > 0.8) lcl(1:3) = '   '                   ! leading blanks
         k = 1 + int(r(4)*size(names))
         call apply(big(1:cap), st, lst, lcl, trim(names(k)))
         call ofk_et_set(lst, lcl, len(lcl), trim(names(k)), len_trim(names(k)))
         cbig = ''
         call ofk_et_get(cst, cbig, cap)
         ncalls = ncalls + 1
         if (len_trim(big(1:cap)) == cap) ntrunc = ntrunc + 1
         ! the message is defined only when the status is not ErrID_None
         if (cst /= st .or. (st /= ErrID_None .and. cbig(1:cap) /= big(1:cap))) then
            nfail = nfail + 1
            if (nfail <= 5) write(*,'(a,i0,a,i0,a,i0,a,i0,3a)') 'FAIL case ', ic, ' step ', is, ' cap ', cap, ': status ', cst, &
               ' vs Fortran ', trim(num2lstr(st)), ' or text differs'
         end if
      end do
   end do
   write(*,'(a,i0,a,i0,a,i0,a,i0,a)') 'errstat_test: ', ncases, ' sequences, ', ncalls, ' SetErrStat calls (', ntrunc, &
      ' with the variable full), ', nfail, ' failures'
   if (nfail /= 0 .or. ntrunc == 0) then
      write(*,'(a)') 'errstat_test: FAIL'
      error stop 1
   end if
   write(*,'(a)') 'errstat_test: PASS'
contains
   subroutine apply(msg, stat, lclStat, lclMsg, routine)
      character(*), intent(inout) :: msg
      integer, intent(inout) :: stat
      integer, intent(in) :: lclStat
      character(*), intent(in) :: lclMsg, routine
      call SetErrStat(lclStat, lclMsg, stat, msg, routine)
   end subroutine
   subroutine seed_rng(s)
      integer, intent(in) :: s
      integer :: n, i
      integer, allocatable :: a(:)
      call random_seed(size=n)
      allocate(a(n))
      a = [(s*7919 + 104729*i, i = 1, n)]
      call random_seed(put=a)
   end subroutine
end program

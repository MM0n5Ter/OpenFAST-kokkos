   subroutine start_sampling(dump)
      integer, intent(out) :: dump
      integer :: nseed, seed, status
      integer, allocatable :: seeds(:)
      character(1024) :: arg

      seed = 1
      if (command_argument_count() > 0) then
         call get_command_argument(1, arg, status=status)
         if (status /= 0) error stop 'Invalid seed argument'
         read(arg,*) seed
      end if
      call random_seed(size=nseed)
      allocate(seeds(nseed), source=seed)
      call random_seed(put=seeds)
      print *, 'L0 seed:', seed, ' cases per sweep:', samples
      dump = 0
      if (command_argument_count() > 1) then
         call get_command_argument(2, arg, status=status)
         if (status /= 0) error stop 'Invalid dump path'
         open(newunit=dump, file=trim(arg), access='stream', form='unformatted', status='replace')
      end if
   end subroutine

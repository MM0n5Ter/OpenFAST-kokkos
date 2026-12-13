program check_brent_solver
   use BEMTUnCoupled
   use mod_root1dim, only: trial=>sub_brent
   use mod_root1dim_ref, only: oracle=>sub_brent
   use iso_fortran_env, only: int8
   implicit none
   type(BEMT_ParameterType) :: p
   type(BEMT_InputType) :: u
   type(AFI_ParameterType) :: af
   integer(IntKi) :: i,j,status,status0
   integer :: k,count0
   real(ReKi) :: a,b,x,x0,expected(size(trace))
   logical :: valid,valid0
   character(ErrMsgLen) :: msg,msg0
   p%maxIndIterations=200
   p%aTol=0
   do i=1,4
      do j=1,2
         do k=-15,15
            target=k/16.0_ReKi
            a=merge(-1.0_ReKi,1.0_ReKi,j==1)
            b=-a
            calls=0
            call oracle(p,u,i,j,x0,a,b,af,valid0,status0,msg0)
            count0=calls
            expected(1:calls)=trace(1:calls)
            calls=0
            call trial(p,u,i,j,x,a,b,af,valid,status,msg)
            if (status/=0.or.status0/=status.or.msg/=msg0.or.(valid.neqv.valid0)) error stop 'Brent status mismatch'
            if (calls/=count0.or.calls<3.or.calls>=202) error stop 'Brent evaluation count'
            if (any(transfer([x,trace(1:calls)],[0_int8])/=transfer([x0,expected(1:calls)],[0_int8]))) &
               error stop 'Brent solution or evaluation trace mismatch'
         end do
      end do
   end do
   print *, 'PASS 248 paired solver traces'
end program

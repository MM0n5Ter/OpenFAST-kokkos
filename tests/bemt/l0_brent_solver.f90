! Test-only residual for driving the unchanged pin solver and the overlay solver.
module BEMTUnCoupled
   use NWTC_Library, only: ReKi, IntKi, ErrMsgLen
   use BEMT_Types, only: BEMT_ParameterType, BEMT_InputType
   use AirFoilInfo_Types, only: AFI_ParameterType
   implicit none
   integer :: calls
   real(ReKi) :: trace(256), target
contains
   real(ReKi) function BEMTU_InductionWithResidual(p,u,i,j,phi,af,valid,status,msg) result(f)
      type(BEMT_ParameterType), intent(in) :: p
      type(BEMT_InputType), intent(in) :: u
      type(AFI_ParameterType), intent(in) :: af
      integer(IntKi), intent(in) :: i,j
      real(ReKi), intent(in) :: phi
      logical, intent(out) :: valid
      integer(IntKi), intent(out) :: status
      character(ErrMsgLen), intent(out) :: msg
      status=0
      msg=''
      valid=.true.
      calls=calls+1
      if (calls>size(trace)) error stop 'Brent trace overflow'
      trace(calls)=phi
      select case(i)
      case(1)
         f=phi-target
      case(2)
         f=phi**3-target**3
      case(3)
         f=exp(5*phi)-exp(5*target)
      case(4)
         f=(phi-target)**3
      end select
      if (j==2) f=-f
   end function
end module

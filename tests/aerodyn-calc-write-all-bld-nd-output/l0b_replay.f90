program replay_nodal
   use AeroDyn_AllBldNdOuts_IO, only: Calc_WriteAllBldNdOutput
   use AeroDyn_Types
   use calc_write_output_l0b
   implicit none

   type(RotParameterType) :: p
   type(AD_ParameterType) :: p_ad
   type(RotInputType), target :: u
   type(RotInflowType) :: inflow
   type(RotContinuousStateType) :: x
   type(AD_MiscVarType), target :: m_ad
   type(RotOutputType), target :: y
   type(RotOtherStateType) :: other
   type(RotDiscreteStateType) :: xd
   type(MeshType), allocatable, target :: external(:)
   integer :: indx, irot, status
   character(1024) :: input, result
   character(ErrMsgLen) :: message

   if (command_argument_count() /= 2) error stop 'usage: replay INPUT RESULT'
   call NWTC_Init(EchoLibVer=.false.)
   call get_command_argument(1, input)
   call get_command_argument(2, result)
   call load_snapshot(trim(input), p, p_ad, u, inflow, x, m_ad, y, other, xd, indx, irot, external)
   call Calc_WriteAllBldNdOutput(p, p_ad, u, m_ad%rotors(irot), m_ad, x, y, other, inflow, indx, irot, status, message)
   call write_result(trim(result), u, y, m_ad%rotors(irot), status, message)
end program

program replay
   use NWTC_Library
   use AeroDyn_Types
   use AeroDyn_AllBldNdOuts_IO, only: AllBldNdOuts_SetParameters
   implicit none
   type(AD_InputFile) :: data
   type(RotParameterType) :: p
   type(AD_ParameterType) :: ad
   integer :: stream, ua, n, ErrStat2
   character(ErrMsgLen) :: ErrMsg2
   open(newunit=stream,file='input.bin',access='stream',form='unformatted',status='old')
   read(stream) p%NumBlades,p%NumBlNds,p%MHK,ad%Wake_Mod,ua,data%BldNd_BladesOut,n,data%BldNd_BlOutNd_Str
   ad%UA_Flag=ua==1
   data%BldNd_NumOuts=n
   allocate(data%BldNd_OutList(n))
   read(stream) data%BldNd_OutList
   close(stream)
   call AllBldNdOuts_SetParameters(data,p,ad,ErrStat2,ErrMsg2)
   open(newunit=stream,file='actual.bin',access='stream',form='unformatted',status='new')
   include 'l0b_result.inc'
   close(stream)
   print *, 'channels, nodes, total',n,p%BldNd_NumNodesOut,p%BldNd_TotNumOuts
end program

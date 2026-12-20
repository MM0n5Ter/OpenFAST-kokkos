program stride
   use NWTC_Library, only: ReKi
   use AeroDyn_Types, only: RotParameterType, RotInputType
   use AeroDyn_IO, only: candidate=>Calc_MaxRadius
   use AeroDyn_IO_ref, only: oracle=>Calc_MaxRadius
   implicit none
   type(RotParameterType) :: p
   type(RotInputType) :: u
   real(ReKi), target :: hub(6,1)
   real(ReKi) :: saved(6,1),a,b
   integer :: i
   p%NumBlades=1
   p%NumBlNds=1
   allocate(u%HubMotion%Orientation(3,3,1),u%BladeMotion(1))
   allocate(u%BladeMotion(1)%Position(3,1))
   hub(:,1)=[1,999,2,998,3,997]
   saved=hub
   u%HubMotion%Position=>hub(1:6:2,:)
   u%HubMotion%Orientation=0
   do i=1,3
      u%HubMotion%Orientation(i,i,1)=1
   end do
   u%BladeMotion(1)%Position(:,1)=[99,7,15]
   a=oracle(p,u)
   b=candidate(p,u)
   if (a/=13 .or. b/=13 .or. any(hub/=saved)) error stop 'stride'
   print *, 'PASS stride'
end program

module candidate_scalars
   use NWTC_Library, only: ReKi, R8Ki
   use AeroDyn_Types, only: RotInputType
   implicit none
   private
   public :: speed, skew
   interface
      pure function probe_speed(v,m) bind(C) result(r)
         import ReKi, R8Ki
         real(ReKi), intent(in) :: v(3)
         real(R8Ki), intent(in) :: m(3,3)
         real(ReKi) :: r
      end function
      function probe_skew(v,x,tol) bind(C) result(r)
         import ReKi
         real(ReKi), intent(in) :: v(3)
         real(ReKi), value :: x,tol
         real(ReKi) :: r
      end function
   end interface
contains
   pure real(ReKi) function speed(u)
      type(RotInputType), intent(in) :: u
      speed=probe_speed(u%HubMotion%RotationVel(:,1),u%HubMotion%Orientation(:,:,1))
   end function
   real(ReKi) function skew(v,x)
      real(ReKi), intent(in) :: v(3),x
      real(ReKi), parameter :: tol=100._ReKi*epsilon(1._ReKi)/2._ReKi
      skew=probe_skew(v,x,tol)
   end function
end module

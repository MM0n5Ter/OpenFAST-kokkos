! Isolated R8 expressions from AeroDyn_IO.f90:330,347-348.
subroutine ref_wind(d,v,y)
   use iso_c_binding, only: dp=>c_double
   implicit none
   real(dp),intent(in)::d(3,3),v(3)
   real(dp),intent(out)::y(3)
   y=matmul(d,v)
end subroutine
function ref_power(d,m,w) result(y)
   use iso_c_binding, only: dp=>c_double
   implicit none
   real(dp),intent(in)::d(3,3),m(3),w
   real(dp)::y,tmp(3)
   tmp=matmul(d,m)
   y=w*tmp(1)
end function

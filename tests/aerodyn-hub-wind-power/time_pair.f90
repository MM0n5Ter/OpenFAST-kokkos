program time_pair
   use iso_c_binding, only: dp=>c_double
   use iso_fortran_env, only: int64
   implicit none
   interface
      subroutine wind(d,v,y) bind(C,name='ofk_output_hub_wind_r8')
         import dp
         real(dp),intent(in)::d(3,3),v(3)
         real(dp),intent(out)::y(3)
      end subroutine
      function power(d,m,w) result(y) bind(C,name='ofk_output_blade_power_r8')
         import dp
         real(dp),intent(in)::d(3,3),m(3)
         real(dp),value::w
         real(dp)::y
      end function
      subroutine ref_wind(d,v,y)
         import dp
         real(dp),intent(in)::d(3,3),v(3)
         real(dp),intent(out)::y(3)
      end subroutine
      function ref_power(d,m,w) result(y)
         import dp
         real(dp),intent(in)::d(3,3),m(3),w
         real(dp)::y
      end function
   end interface
   integer,parameter :: reps=400000
   integer :: f,k,i,j,side,turn,pair,which,blade
   integer(int64) :: t1,t2,rate
   real(dp) :: d(3,3,3),v(3,3),m(3,3,3),w(3,3),y(3),p,ns(0:1),s(3,0:1)
   open(newunit=f,file='trace.bin',form='unformatted',access='stream',status='old')
   do i=1,3
      read(f) d(:,:,i),v(:,i),y
      do k=1,3
         read(f) blade,m(:,k,i),w(k,i),p
         if (blade/=k) error stop 'index'
      end do
   end do
   close(f)
   call system_clock(count_rate=rate)
   print '(a)','kernel,pair,calls,pin_ns,on_ns'
   do which=1,2
      do pair=0,16
         s=0
         do turn=0,1
            side=mod(pair+turn,2)
            call system_clock(t1)
            do j=1,reps
               i=1+mod(j,3)
               if (which==1) then
                  if (side==0) then
                     call ref_wind(d(:,:,i),v(:,i),y)
                  else
                     call wind(d(:,:,i),v(:,i),y)
                  end if
                  s(:,side)=s(:,side)+y
               else
                  do k=1,3
                     if (side==0) then
                        p=ref_power(d(:,:,i),m(:,k,i),w(k,i))
                     else
                        p=power(d(:,:,i),m(:,k,i),w(k,i))
                     end if
                     s(k,side)=s(k,side)+p
                  end do
               end if
            end do
            call system_clock(t2)
            if (t2<=t1) error stop 'timer'
            ns(side)=1.e9_dp*(t2-t1)/rate/(reps*merge(1,3,which==1))
         end do
         if (any(s(:,0)/=s(:,1)).or.all(s(:,0)==0)) error stop 'sums'
         if (pair>0) print '(a,2(",",i0),2(",",f0.5))',trim(merge('wind ','power',which==1)),pair,reps*merge(1,3,which==1),ns
      end do
   end do
end program

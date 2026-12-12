! Scalar R8 boundary timings on synthetic inputs, separate from captured data.
subroutine time_helpers()
   use BEMT_Types, only: BEMMod_3D
   use BEMTUnCoupled, only: project=>Transform_ClCd_to_CxCy, velocity=>GetRelativeVelocity, &
       loss=>getHubTipLossCorrection, tangent=>getTangentialInduction, coeff=>getEmpiricalCoefficients, &
       thrust=>axialInductionFromEmpiricalThrust
   use BEMTUnCoupled_ref, only: project0=>Transform_ClCd_to_CxCy, velocity0=>GetRelativeVelocity, &
       loss0=>getHubTipLossCorrection, tangent0=>getTangentialInduction, coeff0=>getEmpiricalCoefficients, &
       thrust0=>axialInductionFromEmpiricalThrust
   implicit none
   character(12), parameter :: names(*)=[character(12)::'projection','velocity','hub_tip','tangential','coefficients','quadratic','quartic']
   integer :: op,side,pair,i,j,n
   integer(8) :: start,finish,rate
   real(8) :: y(3,0:1),ns(0:1),angles(256)
   angles=[(0.05d0+i/512d0,i=1,256)]
   call system_clock(count_rate=rate)
   do op=1,size(names)
      n=merge(256000,2560000,op==7)
      do i=1,size(angles)
         do side=0,1
            call evaluate(angles(i),y(:,side))
         end do
         if(any(transfer(y(:,0),[0_8])/=transfer(y(:,1),[0_8]))) error stop 'Helper mismatch'
      end do
      do pair=0,8
         do j=0,1
            side=mod(j+pair,2)
            call system_clock(start)
            do i=1,n
               call evaluate(angles(1+mod(i,256)),y(:,side))
            end do
            call system_clock(finish)
            ns(side)=1d9*(finish-start)/rate/n
         end do
         print '(a,1x,i0,3(1x,f12.4))',trim(names(op)),pair,ns,ns(1)/ns(0)
      end do
   end do
contains
   subroutine evaluate(phi,z)
      real(8),intent(in) :: phi
      real(8),intent(out) :: z(3)
      z=0
      select case(op)
      case(1)
         if(side==0) then
            call project0(phi,.true.,.true.,1.2d0,0.03d0,z(1),z(2))
         else
            call project(phi,.true.,.true.,1.2d0,0.03d0,z(1),z(2))
         end if
      case(2)
         if(side==0) then
            call velocity0(0.2d0,0.1d0,12d0,20d0,phi,0.2d0,z(3),z(1:2))
         else
            call velocity(0.2d0,0.1d0,12d0,20d0,phi,0.2d0,z(3),z(1:2))
         end if
      case(3)
         if(side==0) then
            z(1)=loss0(BEMMod_3D,.true.,.true.,0.3d0,0.4d0,phi,0.1d0)
         else
            z(1)=loss(BEMMod_3D,.true.,.true.,0.3d0,0.4d0,phi,0.1d0)
         end if
      case(4)
         if(side==0) then
            call tangent0(0.3d0,0.8d0,0.6d0,12d0,0.8d0,1d0,0.1d0,phi,12d0,0.2d0,1d0,.true.,z(1),z(2))
         else
            call tangent(0.3d0,0.8d0,0.6d0,12d0,0.8d0,1d0,0.1d0,phi,12d0,0.2d0,1d0,.true.,z(1),z(2))
         end if
      case(5)
         if(side==0) then
            call coeff0(phi,0.8d0,z(1),z(2),z(3),.true.)
         else
            call coeff(phi,0.8d0,z(1),z(2),z(3),.true.)
         end if
      case(6,7)
         if(side==0) then
            call thrust0(phi,0.2d0,3d0,0.8d0,z(1),z(2),op==7,op==7)
         else
            call thrust(phi,0.2d0,3d0,0.8d0,z(1),z(2),op==7,op==7)
         end if
      end select
   end subroutine
end subroutine

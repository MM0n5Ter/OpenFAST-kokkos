! Measure paired public calls using the same deterministic inputs, in one process.
! Setup and file I/O are intentionally outside the timed intervals.
program time_afi
   use NWTC_Library
   use AirfoilInfo_Types
   use AirfoilInfo_ref, only: ref_init => AFI_Init, ref_polar => AFI_ComputeAirfoilCoefs, ref_ua => AFI_ComputeUACoefs
   use AirfoilInfo, only: AFI_Init, AFI_ComputeAirfoilCoefs, AFI_ComputeUACoefs
   use, intrinsic :: ieee_arithmetic, only: ieee_is_finite
   use iso_fortran_env, only: int64
   implicit none
   integer, parameter :: n=1024, loops=200, repeats=7
   type(AFI_ParameterType) :: a,b
   type(AFI_InitInputType) :: cfg
   character(1024) :: root
   character(ErrMsgLen) :: msg
   real(ReKi) :: angle(n), re(n), user(n), sums(2), elapsed(2)
   integer :: i, run, side, j, status, mode
   if (command_argument_count()/=1) error stop 'usage: time_afi R_TEST_ROOT'
   call get_command_argument(1,root)
   call NWTC_Init(EchoLibVer=.false.)
   do mode=AFITable_1,AFITable_2User
      cfg = AFI_InitInputType(FileName="", AFTabMod=mode, InCol_Alfa=1, InCol_Cl=2, InCol_Cd=3, &
                              InCol_Cm=4, InCol_Cpmin=0, UAMod=UA_Gonzalez)
      select case(mode)
      case(AFITable_1)
         cfg%FileName=trim(root)//'/modules/unsteadyaero/ua_redfreq/DU21_A17.dat'
      case(AFITable_2Re)
         cfg%FileName=trim(root)//'/modules/aerodyn/ad_VerticalAxis_OLAF/Polars.dat'
      case(AFITable_2User)
         cfg%FileName=trim(root)//'/glue-codes/openfast/Fake5MW_AeroLin_B3_UA6/NACA64_A17_2Prop.dat'
      end select
      call ref_init(cfg,a,status,msg,0)
      if (status/=ErrID_None) error stop 'reference initialization'
      call AFI_Init(cfg,b,status,msg,0)
      if (status/=ErrID_None) error stop 'candidate initialization'
      do i=1,n
         angle(i)=0.4_ReKi*sin(i*0.037_ReKi)
         re(i)=a%Table(1)%Re+(a%Table(a%NumTabs)%Re-a%Table(1)%Re)*real(mod(17*i,n),ReKi)/n
         user(i)=a%Table(1)%UserProp+(a%Table(a%NumTabs)%UserProp-a%Table(1)%UserProp)*real(mod(13*i,n),ReKi)/n
      end do
      do run=0,repeats
         do j=1,2
            side=1+mod(j+run,2)
            if (side==1) then
               call measure(a,ref_polar,ref_ua,sums(side),elapsed(side))
            else
               call measure(b,AFI_ComputeAirfoilCoefs,AFI_ComputeUACoefs,sums(side),elapsed(side))
            end if
         end do
         if (sums(1)/=sums(2) .or. .not.ieee_is_finite(sums(1))) error stop 'different AFI checksums'
         if (run>0) write(*,'(a,3(1x,i0),2(1x,f12.4))') 'AFI_NS',mode,run,n*loops,elapsed
      end do
   end do
contains
   subroutine measure(p,query,params,total,ns)
      type(AFI_ParameterType),intent(in) :: p
      procedure(AFI_ComputeAirfoilCoefs) :: query
      procedure(AFI_ComputeUACoefs) :: params
      real(ReKi),intent(out) :: total,ns
      type(AFI_OutputType) :: y
      type(AFI_UA_BL_Type) :: u
      integer(int64) :: t0,t1,rate
      integer :: iteration,k,err
      character(ErrMsgLen) :: message
      total=0
      call system_clock(t0,rate)
      do iteration=1,loops
         do k=1,n
            call query(angle(k),re(k),user(k),p,y,err,message)
            if (err/=ErrID_None) error stop 'polar status'
            call params(p,re(k),user(k),u,message,err)
            if (err/=ErrID_None) error stop 'UA status'
            total=total+y%Cl+u%alpha0
         end do
      end do
      call system_clock(t1)
      ns=1.e9_ReKi*(t1-t0)/rate/(loops*n)
   end subroutine
end program

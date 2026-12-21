"""Reuse the output comparison machinery with a dedicated load-frame case list."""
from pathlib import Path

HERE = Path(__file__).resolve().parent


def generate(path):
    src = (HERE.parent/"aerodyn-calc-write-output/l0_calc_write_output.f90").read_text()
    start = src.index("   call NWTC_Init()")
    end = src.index("contains\n",start)
    src = src[:start]+"""   integer :: probe,unit
   call NWTC_Init()
   open(newunit=unit,file='loads.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'loads ',probe
      opt=options(blades=1+mod(probe,4),sample=1+mod(probe,2))
      opt%scale=real(mod(251*probe,499)+1,ReKi)/64
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (mod(probe,7)==0) opt%mhk=.true.
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (probe==2) opt=options(blades=0,blade_out=0)
      if (probe==4) opt=options(blades=4,repeat=.true.)
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS paired calls 408'
"""+src[end:]
    i = src.index("   subroutine exercise(o)")
    src = src[:i]+"""   function frame(angle) result(dcm)
      real(R8Ki),intent(in) :: angle
      real(R8Ki) :: dcm(3,3),c,s,v,w
      c=cos(angle)
      s=sin(angle)
      v=cos(0.43_R8Ki*angle)
      w=sin(0.43_R8Ki*angle)
      dcm(1,:)=[c*v,s*v,-w]
      dcm(2,:)=[-s,c,0._R8Ki]
      dcm(3,:)=[c*w,s*w,v]
   end function

   subroutine set_frames(f,o)
      type(fixture),intent(inout)::f
      type(options),intent(in)::o
      integer :: blade
      if (.not.o%mhk) f%u%HubMotion%Orientation(:,:,1)=frame(probe*0.073_R8Ki)
      do blade=1,o%blades
         f%u%BladeRootMotion(blade)%Orientation(:,:,1)=frame(blade*0.31_R8Ki-probe*0.097_R8Ki)
      end do
   end subroutine

"""+src[i:]
    src = src.replace("      call init(b,o)","""      call init(b,o)
      call set_frames(a,o)
      call set_frames(b,o)""")
    src = src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         write(unit) a%m%AllOuts([RtAeroFxh,RtAeroFyh,RtAeroFzh,RtAeroMxh,RtAeroMyh,RtAeroMzh,RtAeroPwr, &
            BAeroFx(1),BAeroFy(1),BAeroFz(1),BAeroMx(1),BAeroMy(1),BAeroMz(1)])""")
    with path.open("x") as stream:
        stream.write(src)

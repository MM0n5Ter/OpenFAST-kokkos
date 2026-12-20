"""Run the hub wind and individual blade power cases against the saved pin."""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-rotor-loads"))
from run_loads import run, ROOT


def generate(path):
    src = (HERE.parent/"aerodyn-calc-write-output/l0_calc_write_output.f90").read_text()
    start = src.index("   call NWTC_Init()")
    end = src.index("contains\n",start)
    src = src[:start]+"""   integer :: probe,unit
   call NWTC_Init()
   open(newunit=unit,file='power.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'power ',probe
      opt=options(blades=1+mod(probe,4),sample=1+mod(probe,2))
      opt%scale=real(mod(89*probe,127)+1,ReKi)/16
      opt%wind=real([mod(211*probe,379)-143,mod(59*probe,193)-90,mod(17*probe,87)-40],ReKi)/13
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (probe==2) opt=options(blades=0,blade_out=0,wind=[0._ReKi,3._ReKi,-5._ReKi])
      if (probe==4) opt=options(blades=5,repeat=.true.)
      if (probe==5) opt%wind=0
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS power 408'
"""+src[end:]
    i = src.index("   subroutine exercise(o)")
    src = src[:i]+"""   subroutine prepare_hub(f,o)
      type(fixture),intent(inout)::f
      type(options),intent(in)::o
      real(R8Ki) :: c,s,v,w
      c=cos(probe*0.117_R8Ki)
      s=sin(probe*0.117_R8Ki)
      v=cos(probe*0.053_R8Ki)
      w=sin(probe*0.053_R8Ki)
      f%u%HubMotion%Orientation(1,:,1)=[c*v,s*v,-w]
      f%u%HubMotion%Orientation(2,:,1)=[-s,c,0._R8Ki]
      f%u%HubMotion%Orientation(3,:,1)=[c*w,s*w,v]
      f%m%BEMT_u(o%sample)%omega=real(mod(17*probe,53)-26,ReKi)/7
      f%u%HubMotion%RotationVel(:,1)=real([probe-131,3-probe,probe+7],ReKi)/83
   end subroutine

"""+src[i:]
    src = src.replace("      call init(b,o)","""      call init(b,o)
      call prepare_hub(a,o)
      call prepare_hub(b,o)""")
    src = src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         call bits(a%m%V_diskAvg,o%wind,'input wind')
         write(unit) a%m%AllOuts([RtVAvgxh,RtVAvgyh,RtVAvgzh,BAeroPwr])""")
    with path.open("x") as stream:
        stream.write(src)


if __name__=="__main__":
    primary,root = (Path(s).resolve() for s in sys.argv[1:3])
    trace = None
    if sys.argv[4]=="capture":
        sys.path.insert(0,str(HERE))
        from capture_power import record as trace
    run(primary,root,*sys.argv[3:],fixture=generate,trace=trace,previous=ROOT/"build-rotor-loads",
        bindings=("hub_wind","blade_power"),stem="power",values=408*7,
        mutation=("hub_component(dcm, moment, 0)","hub_component(dcm, moment, 1)"))

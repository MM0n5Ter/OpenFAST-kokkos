"""Full output comparisons with signed speeds, radii and the SiKi FVW guard."""
from pathlib import Path
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-rotor-loads"))
from run_loads import run, ROOT


def generate(path):
    src=(HERE.parent/"aerodyn-calc-write-output/l0_calc_write_output.f90").read_text()
    start=src.index("   call NWTC_Init()")
    end=src.index("contains\n",start)
    src=src[:start]+"""   integer :: probe,unit
   real(SiKi), parameter :: tol=50._SiKi*epsilon(1._SiKi)
   real(ReKi) :: edge(6)
   call NWTC_Init()
   open(newunit=unit,file='summary.bin',form='unformatted',access='stream',status='new')
   edge=[0._ReKi,real(nearest(tol,-1._SiKi),ReKi),real(tol,ReKi),nearest(real(tol,ReKi),1._ReKi), &
         real(nearest(tol,1._SiKi),ReKi),0.04_ReKi]
   do probe=1,406
      write(case_name,'(a,i0)') 'summary ',probe
      opt=options(blades=1+mod(probe/4,4),sample=1+mod(probe/8,2))
      opt%axial=real(mod(probe*37,251)-125,ReKi)/11
      opt%model=merge(BEMMod_2D,BEMMod_3D,btest(probe,0))
      opt%blade_out=mod(probe,10)
      opt%scale=real(mod(157*probe,241)+1,ReKi)/32
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (probe==1) opt=options(blades=2,tower_out=3,blade_out=9)
      if (probe==2) opt=options(blades=0,blade_out=0,tower_out=0)
      if (probe==3) opt=options(blades=5,blade_out=9,tower_out=3,repeat=.true.)
      if (probe==4) opt=options(blades=3,blade_out=0,sample=2,model=BEMMod_3D)
      if (probe==5) opt=options(blades=3,blade_out=9,wake=WakeMod_FVW,rotor=2)
      if (probe>=6.and.probe<=17) then
         opt=options(blades=2,wake=WakeMod_FVW,axial=edge(1+(probe-6)/2))
         if (mod(probe,2)==1) opt%axial=-opt%axial
      end if
      if (probe==18) opt=options(blades=0,blade_out=0,wake=WakeMod_FVW,axial=-1.25_ReKi)
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS summary 408'
"""+src[end:]
    i=src.index("   subroutine exercise(o)")
    src=src[:i]+"""   subroutine set_inputs(f,o)
      type(fixture),intent(inout)::f
      type(options),intent(in)::o
      integer::t
      real(ReKi)::q
      q=real(mod(probe*17,213)-106,ReKi)/13
      f%u%HubMotion%RotationVel(:,1)=[q+1,q/3,q-2]
      do t=1,2
         f%m%BEMT_u(t)%omega=q*t/7
         if (o%blades>0) f%m%BEMT_u(t)%rLocal(:,1)=abs(q)+t*17.1_ReKi
      end do
   end subroutine

"""+src[i:]
    src=src.replace("      call init(b,o)","""      call init(b,o)
      call set_inputs(a,o)
      call set_inputs(b,o)""")
    src=src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         write(unit) a%m%AllOuts([RtSpeed,RtArea,RtAeroMxh,RtAeroPwr,RtTSR,RtAeroCp,RtAeroCq,RtAeroCt])""")
    with path.open("x") as stream:
        stream.write(src)


if __name__=="__main__":
    primary,root=(Path(s).resolve() for s in sys.argv[1:3])
    trace=None
    if sys.argv[4]=="capture":
        sys.path.insert(0,str(HERE))
        from capture_summary import record as trace
    run(primary,root,*sys.argv[3:],fixture=generate,trace=trace,previous=ROOT/"build-section-kinematics",
        bindings=("rotor_summary",),stem="summary",values=408*8,
        mutation=("out[0] = speed * rpm_factor;","out[0] = -speed * rpm_factor;"))

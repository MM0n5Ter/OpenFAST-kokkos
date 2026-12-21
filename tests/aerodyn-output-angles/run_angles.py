"""Full output comparisons with wrapped azimuth and signed output angles."""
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
   call NWTC_Init()
   open(newunit=unit,file='angles.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'angles ',probe
      opt=options(blades=1+mod(probe/4,4),sample=1+mod(probe/8,2))
      opt%tail=btest(probe,1)
      opt%axial=real(mod(probe*37,251)-125,ReKi)/11
      opt%model=merge(BEMMod_2D,BEMMod_3D,btest(probe,0))
      opt%blade_out=mod(probe,10)
      opt%scale=real(mod(157*probe,241)+1,ReKi)/32
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (probe==1) opt=options(blades=3,tower_out=3,blade_out=9,tail=.true.)
      if (probe==2) opt=options(blades=0,blade_out=0,tower_out=0)
      if (probe==3) opt=options(blades=5,blade_out=9,tower_out=3,repeat=.true.)
      if (probe==4) opt=options(blades=3,blade_out=0,sample=2,model=BEMMod_3D)
      if (probe==5) opt=options(blades=3,blade_out=9,wake=WakeMod_FVW,rotor=2)
      if (probe>=6.and.probe<=9) opt=options(blades=3,blade_out=1,tail=.true.)
      if (probe==10) opt=options(blades=0,blade_out=0,wake=WakeMod_FVW,tail=.true.)
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS angles 408'
"""+src[end:]
    i=src.index("   subroutine exercise(o)")
    src=src[:i]+"""   subroutine set_inputs(f,o)
      type(fixture),intent(inout)::f
      type(options),intent(in)::o
      integer::t,b,j
      real(ReKi)::q
      q=real(mod(probe*17,213)-106,ReKi)/7
      if (o%tail) f%m%TFinAlpha=q
      do b=1,o%blades
         do j=1,nodes
            f%m%Cant(j,b)=b*q-j/3._ReKi
         end do
         do t=1,2
            f%m%BEMT_u(t)%chi0=q*t/3
            f%m%BEMT_u(t)%psi_s(b)=b*q*t
         end do
      end do
      select case(probe)
      case(1)
         f%m%BEMT_u(1)%psi_s=[-Pi/2,Pi/2,3*Pi]
      case(6)
         f%m%BEMT_u(1)%psi_s=[-0._ReKi,TwoPi,-TwoPi]
      case(7)
         f%m%BEMT_u(1)%psi_s=[nearest(TwoPi,-1._ReKi),nearest(TwoPi,1._ReKi),0._ReKi]
      case(8)
         f%m%BEMT_u(1)%psi_s=[nearest(-TwoPi,-1._ReKi),nearest(-TwoPi,1._ReKi),-4*Pi]
      case(9)
         f%m%BEMT_u(1)%psi_s=[-9*Pi,9*Pi,-epsilon(1._ReKi)]
      end select
   end subroutine

"""+src[i:]
    src=src.replace("      call init(b,o)","""      call init(b,o)
      call set_inputs(a,o)
      call set_inputs(b,o)""")
    src=src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         if (o%wake==WakeMod_FVW) call require(a%m%AllOuts(BAzimuth(1))==initial_channel(BAzimuth(1)),'FVW azimuth')
         if (.not.o%tail) call require(a%m%AllOuts(TFAlpha)==initial_channel(TFAlpha),'tail angle')
         write(unit) a%m%AllOuts([BAzimuth,RtSkew,TFAlpha,reshape(BNCurve,[size(BNCurve)])])""")
    with path.open("x") as stream:
        stream.write(src)


if __name__=="__main__":
    primary,root=(Path(s).resolve() for s in sys.argv[1:3])
    trace=None
    if sys.argv[4]=="capture":
        sys.path.insert(0,str(HERE))
        from capture_angles import record as trace
    run(primary,root,*sys.argv[3:],fixture=generate,trace=trace,previous=ROOT/"build-rotor-summary",
        bindings=("angles",),stem="angles",values=408*32,
        mutation=("angle += Real{360}","angle -= Real{360}"))

"""Full output comparisons with inactive, tower, support and combined clearance."""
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
   open(newunit=unit,file='clearance.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'clearance ',probe
      opt=options(blades=1+mod(probe/4,5),sample=1+mod(probe/8,2))
      opt%clearance=mod(probe,4)
      opt%blade_out=mod(probe/4,10)
      opt%scale=real(mod(157*probe,241)+1,ReKi)/32
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (probe==1) opt=options(blades=3,blade_out=9,clearance=3)
      if (probe==2) opt=options(blades=0,blade_out=9,clearance=3)
      if (probe==3) opt=options(blades=5,blade_out=9,clearance=3,repeat=.true.)
      if (probe>=4.and.probe<=7) opt=options(blades=3,blade_out=9,clearance=probe-4)
      if (probe==8) opt=options(blades=3,blade_out=0,clearance=3)
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS clearance 408'
"""+src[end:]
    i=src.index("   subroutine exercise(o)")
    src=src[:i]+"""   subroutine set_inputs(f,o)
      type(fixture),intent(inout)::f
      type(options),intent(in)::o
      integer::b,j
      real(ReKi)::q
      do b=1,o%blades
         do j=2,nodes-1
            q=real(mod(probe*17+5*j+11*b,213)-106,ReKi)/13
            if (allocated(f%m%TwrClrnc)) f%m%TwrClrnc(j,b)=q
            if (allocated(f%m%GSClrnc)) f%m%GSClrnc(j,b)=merge(q,-q,j==5)
         end do
      end do
      if (probe==1) then
         f%m%TwrClrnc(2:3,1)=[-0._ReKi,0._ReKi]
         f%m%GSClrnc(2:3,1)=[0._ReKi,-0._ReKi]
      end if
   end subroutine

"""+src[i:]
    src=src.replace("      call init(b,o)","""      call init(b,o)
      call set_inputs(a,o)
      call set_inputs(b,o)""")
    src=src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         write(unit) a%m%AllOuts(reshape(BNClrnc,[size(BNClrnc)]))""")
    with path.open("x") as stream:
        stream.write(src)


if __name__=="__main__":
    primary,root=(Path(s).resolve() for s in sys.argv[1:3])
    trace=None
    if sys.argv[4]=="capture":
        sys.path.insert(0,str(HERE))
        from capture_clearance import record as trace
    run(primary,root,*sys.argv[3:],fixture=generate,trace=trace,previous=ROOT/"build-output-angles",
        bindings=("clearance",),stem="clearance",values=408*27,
        mutation=("std::min(secondary[node], value)","std::max(secondary[node], value)"))

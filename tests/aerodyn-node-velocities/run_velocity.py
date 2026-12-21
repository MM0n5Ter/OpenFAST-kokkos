"""Full output comparisons with independent tower and blade frames."""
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
   open(newunit=unit,file='velocity.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'velocity ',probe
      opt=options(blades=1+mod(probe/4,4),sample=1+mod(probe/8,2))
      opt%tower_out=mod(probe,4)
      opt%blade_out=mod(probe,10)
      opt%scale=real(mod(157*probe,241)+1,ReKi)/32
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (probe==1) opt=options(blades=2,tower_out=3,blade_out=9)
      if (probe==2) opt=options(blades=0,blade_out=0,tower_out=0)
      if (probe==3) opt=options(blades=5,blade_out=9,tower_out=3,repeat=.true.)
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS velocity 408'
"""+src[end:]
    i=src.index("   subroutine exercise(o)")
    src=src[:i]+"""   function frame(t) result(d)
      real(R8Ki),intent(in)::t
      real(R8Ki)::d(3,3),c,s,v,w
      c=cos(t)
      s=sin(t)
      v=cos(0.61_R8Ki*t)
      w=sin(0.61_R8Ki*t)
      d(1,:)=[c*v,s*v,-w]
      d(2,:)=[-s,c,0._R8Ki]
      d(3,:)=[c*w,s*w,v]
   end function

   subroutine set_inputs(f,o)
      type(fixture),intent(inout)::f
      type(options),intent(in)::o
      integer::blade,node
      real(ReKi)::q
      q=probe/17._ReKi
      do node=1,tower_nodes-1
         f%u%TowerMotion%Orientation(:,:,node)=frame(probe*0.033_R8Ki+node)
         f%inflow%Tower%InflowVel(:,node)=[node*q,-q,4*q+node]
         f%u%TowerMotion%TranslationVel(:,node)=[-node*q,3*q,node-q]
      end do
      do blade=1,o%blades
         do node=1,nodes
            f%m%orientationAnnulus(:,:,node,blade)=frame(probe*0.019_R8Ki+blade-node*0.41_R8Ki)
            f%inflow%Blade(blade)%InflowVel(:,node)=[q+node,blade*q,-q]
            f%m%DisturbedInflow(:,node,blade)=[blade-q,3*q-node,q/5]
            f%u%BladeMotion(blade)%TranslationVel(:,node)=[-q,node*q+blade,2*q-node]
         end do
      end do
   end subroutine

"""+src[i:]
    src=src.replace("      call init(b,o)","""      call init(b,o)
      call set_inputs(a,o)
      call set_inputs(b,o)""")
    src=src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         write(unit) a%m%AllOuts([TwNVUnd(:,1),TwNSTV(:,1),BNVUndx(1,1),BNVUndy(1,1),BNVUndz(1,1), &
            BNVDisx(1,1),BNVDisy(1,1),BNVDisz(1,1),BNSTVx(1,1),BNSTVy(1,1),BNSTVz(1,1)])""")
    with path.open("x") as stream:
        stream.write(src)


if __name__=="__main__":
    primary,root=(Path(s).resolve() for s in sys.argv[1:3])
    trace=None
    if sys.argv[4]=="capture":
        sys.path.insert(0,str(HERE))
        from capture_velocity import record as trace
    run(primary,root,*sys.argv[3:],fixture=generate,trace=trace,previous=ROOT/"build-buoyancy-loads",
        bindings=("tower_velocity","blade_velocity"),stem="velocity",values=408*15,
        mutation=("rotate_loads(dcm, wind, disturbed,","rotate_loads(dcm, disturbed, wind,"))

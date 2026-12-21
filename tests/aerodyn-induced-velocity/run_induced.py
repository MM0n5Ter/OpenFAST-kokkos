"""Full output comparisons with independent oblique induction frames."""
from pathlib import Path
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-rotor-loads"))
from run_loads import run, ROOT


def generate(path):
    src=(HERE.parent/"aerodyn-calc-write-output/l0_calc_write_output.f90").read_text()
    start=src.index("   call NWTC_Init()")
    end=src.index("contains\n",start)
    src=src[:start]+"""   integer :: probe,unit,nb
   real(ReKi) :: sample_out(3,nodes,3)
   call NWTC_Init()
   open(newunit=unit,file='induced.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'induced ',probe
      opt=options(blades=1+mod(probe/4,4),sample=1+mod(probe/8,2))
      opt%model=merge(BEMMod_2D,BEMMod_3D,btest(probe,0))
      opt%blade_out=mod(probe,10)
      opt%scale=real(mod(157*probe,241)+1,ReKi)/32
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (probe==1) opt=options(blades=2,tower_out=3,blade_out=9)
      if (probe==2) opt=options(blades=0,blade_out=0,tower_out=0)
      if (probe==3) opt=options(blades=5,blade_out=9,tower_out=3,repeat=.true.)
      if (probe==4) opt=options(blades=3,blade_out=0,sample=2,model=BEMMod_3D)
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS induced 408'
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
      integer::blade,node,t
      real(ReKi)::q
      do blade=1,o%blades
         do node=1,nodes
            q=real(probe+7*blade-19*node,ReKi)/13
            f%m%orientationAnnulus(:,:,node,blade)=frame(probe*0.031_R8Ki+blade-node*0.47_R8Ki)
            if (o%wake==WakeMod_BEMT) then
               f%m%BEMT_y%axInduction(node,blade)=(q+node)/43
               f%m%BEMT_y%tanInduction(node,blade)=(blade-q)/37
            end if
            do t=1,2
               f%m%BEMT_u(t)%Vx(node,blade)=q-t*node/3._ReKi
               f%m%BEMT_u(t)%Vy(node,blade)=blade+q*t/7
            end do
         end do
      end do
   end subroutine

"""+src[i:]
    src=src.replace("      call init(b,o)","""      call init(b,o)
      call set_inputs(a,o)
      call set_inputs(b,o)""")
    src=src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         sample_out=sentinel
         nb=min(o%blades,3)
         if (nb>0) sample_out(:,:,1:nb)=a%m%Vind_i(:,:,1:nb)
         write(unit) sample_out""")
    with path.open("x") as stream:
        stream.write(src)


if __name__=="__main__":
    primary,root=(Path(s).resolve() for s in sys.argv[1:3])
    trace=None
    if sys.argv[4]=="capture":
        sys.path.insert(0,str(HERE))
        from capture_induced import record as trace
    run(primary,root,*sys.argv[3:],fixture=generate,trace=trace,previous=ROOT/"build-node-velocities",
        control_field="Vind_i",bindings=("induced",),stem="induced",values=408*81,
        mutation=("local[row] * dcm[3 * col + row]","local[row] * dcm[3 * row + col]"))

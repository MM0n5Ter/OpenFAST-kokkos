"""Full output comparisons with BEMT wrap boundaries and unwrapped FVW angles."""
from pathlib import Path
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-rotor-loads"))
from run_loads import run, ROOT


def generate(path):
    src=(HERE.parent/"aerodyn-calc-write-output/l0_calc_write_output.f90").read_text()
    start=src.index("   call NWTC_Init()")
    end=src.index("contains\n",start)
    src=src[:start]+"""   integer :: probe,unit,slot
   call NWTC_Init()
   open(newunit=unit,file='kinematics.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'kinematics ',probe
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
      if (probe==5) opt=options(blades=3,blade_out=9,wake=WakeMod_FVW,rotor=2)
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS kinematics 408'
"""+src[end:]
    i=src.index("   subroutine exercise(o)")
    src=src[:i]+"""   subroutine set_inputs(f,o)
      type(fixture),intent(inout)::f
      type(options),intent(in)::o
      integer::blade,node,t,iw
      real(ReKi)::q,angles(9)
      angles=[-Pi,Pi,-TwoPi,TwoPi,-0.0_ReKi,nearest(Pi,-1._ReKi),nearest(Pi,1._ReKi), &
              nearest(-Pi,-1._ReKi),nearest(-Pi,1._ReKi)]
      do blade=1,o%blades
         do node=1,nodes
            q=real(probe+7*blade-19*node,ReKi)/13
            if (o%wake==WakeMod_FVW) then
               iw=f%p_ad%FVW%Bld2Wings(o%rotor,blade)
               associate(w=>f%m_ad%FVW%W(iw))
                  w%BN_alpha(node)=q+node
                  w%BN_phi(node)=q/7
                  w%PitchAndTwist(node)=-q/5
                  w%BN_UrelWind_s(:,node)=[q-node,q/3+blade,-q]
                  w%BN_AxInd(node)=q/39
                  w%BN_TanInd(node)=-q/51
               end associate
            else
               f%m%BEMT_y%phi(node,blade)=q/3
               do t=1,2
                  f%m%BEMT_u(t)%theta(node,blade)=q*t/7
                  f%m%BEMT_u(t)%Vx(node,blade)=q-node*t
                  f%m%BEMT_u(t)%Vy(node,blade)=q/3+blade*t
               end do
               if (probe==1.and.blade==1) then
                  f%m%BEMT_y%phi(node,blade)=angles(node)
                  f%m%BEMT_u(1)%theta(node,blade)=0
               end if
            end if
         end do
      end do
   end subroutine

"""+src[i:]
    src=src.replace("      call init(b,o)","""      call init(b,o)
      call set_inputs(a,o)
      call set_inputs(b,o)""")
    src=src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         do slot=1,9
            write(unit) a%m%AllOuts([BNVIndx(slot,1),BNVIndy(slot,1),BNAlpha(slot,1),BNTheta(slot,1),BNPhi(slot,1)])
         end do""")
    with path.open("x") as stream:
        stream.write(src)


if __name__=="__main__":
    primary,root=(Path(s).resolve() for s in sys.argv[1:3])
    trace=None
    if sys.argv[4]=="capture":
        sys.path.insert(0,str(HERE))
        from capture_kinematics import record as trace
    run(primary,root,*sys.argv[3:],fixture=generate,trace=trace,previous=ROOT/"build-induced-velocity",
        bindings=("kinematics",),stem="kinematics",values=408*45,
        mutation=("if (alpha > pi)","if (alpha >= pi)"))

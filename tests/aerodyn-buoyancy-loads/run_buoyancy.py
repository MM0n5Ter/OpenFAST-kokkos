"""Full output comparisons with independent buoyancy and nacelle drag switches."""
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
   open(newunit=unit,file='buoyancy.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'buoyancy ',probe
      opt=options(blades=1+mod(probe/4,4),sample=1+mod(probe/8,2))
      opt%mhk=btest(probe,0)
      opt%drag=btest(probe,1)
      opt%tower_out=mod(probe/4,4)
      opt%blade_out=mod(probe/4,10)
      opt%scale=real(mod(157*probe,241)+1,ReKi)/32
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (probe==1) opt=options(blades=2,tower_out=3,blade_out=9,mhk=.true.,drag=.true.)
      if (probe==2) opt=options(blades=0,blade_out=0,mhk=.true.)
      if (probe==3) opt=options(blades=5,blade_out=9,tower_out=3,mhk=.true.,drag=.true.,repeat=.true.)
      call exercise(opt)
   end do
   close(unit)
   print *, 'PASS buoyancy 408'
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
      f%u%NacelleMotion%Orientation(:,:,1)=frame(probe*0.073_R8Ki)
      if (o%mhk) then
         f%m%HubMB=[-q,3*q,4-q]
         f%m%NacFB=[q-1,q+2,-q]
         f%m%NacMB=[-q,3*q-2,q/5]
         do node=1,tower_nodes
            if (node<3) f%u%TowerMotion%Orientation(:,:,node)=frame(probe*0.033_R8Ki+node)
            f%m%TwrBuoyLoad%Force(:,node)=[node*q,-q,4*q+node]
            f%m%TwrBuoyLoad%Moment(:,node)=[-node*q,3*q,node-q]
         end do
         do blade=1,o%blades
            do node=1,nodes
               f%u%BladeMotion(blade)%Orientation(:,:,node)=frame(probe*0.019_R8Ki+blade-node*0.41_R8Ki)
            end do
         end do
      else
         deallocate(f%m%HubFB,f%m%HubMB,f%m%NacFB,f%m%NacMB)
      end if
      if (o%drag) then
         f%m%NacDragF=[4*q,-q,2-q]
         f%m%NacDragM=[q/7,q+1,3*q]
      else
         deallocate(f%m%NacDragF,f%m%NacDragM)
      end if
   end subroutine

"""+src[i:]
    src=src.replace("      call init(b,o)","""      call init(b,o)
      call set_inputs(a,o)
      call set_inputs(b,o)""")
    src=src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         if (o%drag.or.o%mhk) then
            call bits(a%m%AllOuts([NcFxi,NcFyi,NcFzi]),a%m%NacFi,'global force')
            call bits(a%m%AllOuts([NcMxi,NcMyi,NcMzi]),a%m%NacMi,'global moment')
         end if
         if (.not.o%drag) call require(a%m%AllOuts(NcMdz)==initial_channel(NcMdz),'disabled drag')
         write(unit) a%m%AllOuts([TwNFbx(1),TwNMbz(1),HbFbx,HbMby,NcFbz,NcMbx,NcFdx,NcMdz, &
            NcFxi,NcMzi,BNFbn(1,1),BNMbs(1,1),RtAeroPwr])""")
    with path.open("x") as stream:
        stream.write(src)


if __name__=="__main__":
    primary,root=(Path(s).resolve() for s in sys.argv[1:3])
    trace=None
    if sys.argv[4]=="capture":
        sys.path.insert(0,str(HERE))
        from capture_buoyancy import record as trace
    run(primary,root,*sys.argv[3:],fixture=generate,trace=trace,previous=ROOT/"build-hub-wind-power",
        stem="buoyancy",values=408*13)

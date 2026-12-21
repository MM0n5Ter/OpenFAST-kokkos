"""Generate only the new radius cases using the existing full output fixture."""
from pathlib import Path

HERE = Path(__file__).resolve().parent


def generate(path):
    src = (HERE.parent/"aerodyn-calc-write-output/l0_calc_write_output.f90").read_text()
    start = src.index("   call NWTC_Init()")
    end = src.index("contains\n",start)
    src = src[:start]+"""   integer :: probe,active,idx,unit
   real(ReKi),allocatable :: radii(:,:)
   call NWTC_Init()
   open(newunit=unit,file='radius.bin',form='unformatted',access='stream',status='new')
   do probe=1,406
      write(case_name,'(a,i0)') 'radius ',probe
      opt=options(blades=3,blade_out=0)
      active=nodes
      select case(probe)
      case(1)
         opt%blades=0
      case(2)
         active=0
         opt%axial=0
      case(3)
         opt%sample=2
      case(4)
         opt%wake=WakeMod_none
      case(5)
         opt%axial=0
      case(6)
         opt%wake=WakeMod_FVW
      case default
         active=1+mod(probe,9)
         opt%blades=1+mod(probe/9,4)
         opt%sample=1+mod(probe/3,2)
         if (mod(probe,5)==0) opt%wake=WakeMod_none
      end select
      idx=opt%sample
      if (active>0.and.opt%blades>0.and.opt%wake/=WakeMod_FVW) then
         allocate(radii(-1:active+2,0:opt%blades+1))
         radii=90000
         do k=1,opt%blades
            do j=1,active
               radii(j,k)=real(1+mod(103*j+401*k+479*probe*j*k,999),ReKi)/16
            end do
         end do
         if (probe==3) radii(4,1)=100
         if (probe==4) radii(active,opt%blades)=101
         if (probe==5) radii(1:active,1:opt%blades)=-1
      end if
      call exercise(opt)
      if (allocated(radii)) deallocate(radii)
   end do
   close(unit)
   print *, 'PASS output radius 406'
""" + src[end:]
    i = src.index("   subroutine exercise(o)")
    src = src[:i]+"""   subroutine inject(f)
      type(fixture),intent(inout)::f
      f%p%NumBlNds=active
      if (allocated(f%m%BEMT_u(idx)%rLocal)) deallocate(f%m%BEMT_u(idx)%rLocal)
      if (allocated(radii)) then
         allocate(f%m%BEMT_u(idx)%rLocal,mold=radii)
         f%m%BEMT_u(idx)%rLocal=radii
         f%m%BEMT_u(3-idx)%rLocal=80000
      end if
   end subroutine

"""+src[i:]
    src = src.replace("      call init(b,o)","""      call init(b,o)
      call inject(a)
      call inject(b)""")
    src = src.replace("         call compare_call(a,b,o)","""         call compare_call(a,b,o)
         if (allocated(radii)) then
            call require(all(a%m%BEMT_u(idx)%rLocal==radii),'radius input')
            call require(all(a%m%BEMT_u(3-idx)%rLocal==80000),'inactive time')
         end if
         write(unit) a%m%AllOuts([RtArea,RtSpeed,RtAeroCq])""")
    with path.open("x") as stream:
        stream.write(src)

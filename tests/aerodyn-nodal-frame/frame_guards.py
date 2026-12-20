"""Isolated R8 no-output probes for the polar-frame dispatch guard."""
import csv
from pathlib import Path
import re
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from run_frame import BASE, ND, ROOT, build_parts, generate_channels

MAIN = """
   integer :: probe
   type(options) :: opt
   call NWTC_Init(EchoLibVer=.false.)
   opt=options(blades=1,requested=1)
   do probe=1,4
      write(test_name,'(a,i0)') 'frame guard ',probe
      call exercise(opt,probe)
   end do
   call require(total==4,'expected four pairs')
   print *, 'PASS frame guards',total
"""

PAIR = """
   subroutine exercise(o,which)
      type(options), intent(in) :: o
      integer, intent(in) :: which
      type(fixture), target :: a,b
      call setup_one(a,o,['VUNDXP'],'1',.false.)
      call setup_one(b,o,['VUNDXP'],'1',.true.)
      call configure(a,which)
      call configure(b,which)
      call matched(a,b,o,ErrID_None)
      call sentinels(a,0)
      call sentinels(b,0)
      a%p%NumBlades=o%blades
      b%p%NumBlades=o%blades
      call destroy(a)
      call destroy(b)
   end subroutine

   subroutine configure(f,which)
      type(fixture), intent(inout) :: f
      integer, intent(in) :: which
      call require(f%p%NumBlades==1.and.f%p%BldNd_BladesOut==1.and.f%p%BldNd_NumOuts==1,'setup')
      f%p%BldNd_TotNumOuts=0
      select case(which)
      case(1)
         f%p%BldNd_BladesOut=0
      case(2)
         f%p%BldNd_NumOuts=0
      case(3)
         f%p%BldNd_NumNodesOut=0
      case(4)
         ! Synthetic inconsistent counts after setup. No selected station
         ! may dereference the zero-extent R_pi in either implementation.
         f%p%BldNd_NumNodesOut=0
         f%p%NumBlades=0
      end select
   end subroutine
end program
"""


def generate(folder):
    text=(BASE/'l0_all_blade_node.f90').read_text()
    start=text.index('   call NWTC_Init')
    helpers=text[text.index('contains\n',start):text.index('   subroutine exercise(',start)]
    (folder/'guards.f90').write_text(text[:start]+MAIN+helpers+PAIR)


def count(path):
    lines=path.read_text().splitlines()
    index,=[i for i,line in enumerate(lines) if 'if (p%NumBlades > 0) call nodal_frame(' in line]
    edges=[int(m[1]) for line in lines[index+1:index+4]
           if (m:=re.match(r'branch\s+\d+ taken (\d+)',line))]
    if len(edges)!=2:
        raise ValueError((path,edges))
    return edges


def run(primary, out, mode):
    build=primary.parent/'openfast-pin-r8'
    pin,fc,flags,libs=build_parts(build)
    saved=ROOT/'build-selection/r8'
    folder=out/mode
    folder.mkdir(parents=True)
    generate_channels((pin/ND).read_text(),folder/'channel_inventory.inc')
    generate(folder)
    def command(*args):
        sp.run(args,cwd=folder,check=True)
    opts=['-O0','-ffrontend-optimize'] if mode=='inlinecov' else ['-O3']
    command(fc,*flags,*opts,'--coverage','-DOPENFAST_KOKKOS','-c',ROOT/'src'/ND,'-o','candidate.o')
    command(fc,'-I',folder,'-I',saved,*flags,'-O0','-fcheck=all','-c','guards.f90','-o','guards.o')
    command(fc,*flags,'--coverage','-Wl,--stack,33554432','guards.o',saved/'oracle.o','candidate.o',
            ROOT/'build-nodal-frame/on-r8/nodal.o',ROOT/'build-nodes/on-r8/lookup.o',
            '-lstdc++',*libs,'-o','guards.exe')
    command(folder/'guards.exe')
    command('gcov','-b','-c','candidate.o')
    old=count(ROOT/'build-nodal-frame'/(mode+'-r8')/(ND.name+'.gcov'))
    new=count(folder/(ND.name+'.gcov'))
    if old!=[408,0] or new!=[1,1]:
        raise ValueError((mode,old,new))
    return [mode,*old,*new]


if __name__=='__main__':
    primary,out=map(lambda x:Path(x).resolve(),sys.argv[1:])
    rows=[run(primary,out,mode) for mode in ('inlinecov','releasecov')]
    with (out/'guard-coverage.csv').open('x',newline='') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow(['mode','archived_call','archived_skip','probe_call','probe_skip'])
        writer.writerows(rows)

"""Compare the first failing frame across the saved O0 and Release objects."""
from pathlib import Path
import subprocess as sp
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
from run_loads import build_parts


def diagnose(primary,root):
    pin,fc,flags,libs = build_parts(primary.parent/"openfast-pin-r8")
    saved = primary/"build-vtk-port/r8-on"
    folder = root/"diagnose"
    folder.mkdir()
    source = (root/"coverage-r8/l0_loads.f90").read_text()
    source = source.replace("do probe=1,406","do probe=1,1")
    mark = "      call bits(a%m%AllOuts,b%m%AllOuts,'AllOuts')"
    assert source.count(mark)==1
    source = source.replace(mark,"""      block
         real(R8Ki) :: row(3),v(3)
         integer :: fd
         row = a%u%BladeRootMotion(2)%Orientation(1,:,1)
         v = a%m%BladeRootLoad(2)%force(:,1)
         if (BAeroFx(2)/=176) error stop 'channel offset'
         open(newunit=fd,file='frame.bin',access='stream',form='unformatted',status='new')
         write(fd) row,v,a%m%AllOuts(BAeroFx(2)),b%m%AllOuts(BAeroFx(2))
         close(fd)
         stop
      end block""")
    (folder/"first.f90").write_text(source)
    for label in ("coverage","on"):
        obj = root/(label+"-r8")
        work = folder/label
        work.mkdir()
        oracle = obj/"oracle.o" if label=="coverage" else saved/"oracle.o"
        objects = [obj/"candidate.o",saved/"setoutparam.o",root.parent/"build-blade-inputs/on-r8/cant_angle.o",
                   root.parent/"build-tower/on-r8/tower.o",obj/"calc_write_output.o",oracle]
        # Preserve the original gcda counters by relocating instrumented output.
        import os
        env = dict(os.environ,GCOV_PREFIX=str(work/"gcov"),GCOV_PREFIX_STRIP="0")
        sp.run([fc,"-I",obj,*flags,"-I",saved,"-O0","-fcheck=all","-Wl,--stack,33554432",
                folder/"first.f90",*objects,*libs,"-lstdc++","--coverage","-o","first.exe"],cwd=work,check=True)
        sp.run([work/"first.exe"],env=env,cwd=work,check=True)


if __name__=="__main__":
    diagnose(*(Path(a).resolve() for a in sys.argv[1:]))

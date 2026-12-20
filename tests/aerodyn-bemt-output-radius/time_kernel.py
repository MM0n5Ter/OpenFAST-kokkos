"""Compare an extracted pin loop and the production C++ object in separate translation units."""
from pathlib import Path
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output"))
from run_l0 import build_parts


def run(primary,root):
    pin,fc,flags,_ = build_parts(primary.parent/"openfast-pin-omp")
    work = root/"kernel"
    work.mkdir()
    text = (pin/"modules/aerodyn/src/AeroDyn_IO.f90").read_text()
    start = text.index("      rmax = 0.0_ReKi",text.index("SUBROUTINE Calc_WriteOutput("))
    loop = text[start:text.index("end do !k=blades",start)+len("end do !k=blades")]
    for old,new in (("p%NumBlades","b"),("p%NumBlNds","n"),("m%BEMT_u(indx)%rLocal","r")):
        loop = loop.replace(old,new)
    (work/"original.f90").write_text("""function original(n,b,ld,r) result(rmax)
   use iso_c_binding, only: ReKi=>c_double,c_size_t
   implicit none
   integer,intent(in) :: n,b
   integer(c_size_t),intent(in) :: ld
   real(ReKi),intent(in) :: r(ld,b)
   real(ReKi) :: rmax
   integer :: j,k
"""+loop+"\nend function\n")
    sp.run([fc,*flags,"-O3","-c","original.f90"],cwd=work,check=True)
    sp.run([fc,*flags,"-O3",HERE/"time_kernel.f90","original.o",root/"on-omp/calc_write_output.o",
            "-lstdc++","-o","time.exe"],cwd=work,check=True)
    with (work/"kernel.csv").open("xb") as f:
        sp.run([work/"time.exe"],cwd=work,stdout=f,check=True)


if __name__=="__main__":
    run(*(Path(a).resolve() for a in sys.argv[1:]))

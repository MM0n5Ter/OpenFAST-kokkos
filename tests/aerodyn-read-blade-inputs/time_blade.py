"""Time a 51-row public read and two strict drivers in the OpenMP build."""
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
from run_blade import ROOT, HERE, build_parts
from run_cant import output_object
from time_cant import drivers


def main(primary, root):
    os.environ.update(OFK_MODE="strict",OMP_NUM_THREADS="4",OPENBLAS_NUM_THREADS="1",OMP_DYNAMIC="FALSE")
    out = root/"timing"
    out.mkdir()
    saved = primary/"build-vtk-port/omp-on"
    _,fc,flags,libs = build_parts(primary.parent/"openfast-pin-omp")
    on = root/"on-omp"
    shutil.copyfile(ROOT/"build-cant/replay-omp/input/Helix_AeroDyn_blade.dat",out/"blade.dat")
    exe = out/"time.exe"
    sp.run([fc,"-I",on,"-I",saved,*flags,"-O3","-Wl,--stack,33554432",HERE/"time_blade.f90",
            saved/"oracle.o",on/"candidate.o",on/"cant_angle.o",ROOT/"build-tower/on-omp/tower.o",
            saved/"setoutparam.o",output_object(on, saved),*libs,"-lstdc++","-o",exe],cwd=out,check=True)
    with (out/"setup.csv").open("xb") as log:
        sp.run([exe],cwd=out,stdout=log,check=True)
    drivers(primary,ROOT/"build-cant",root/"system",out)


if __name__=="__main__":
    main(*(Path(s).resolve() for s in sys.argv[1:]))

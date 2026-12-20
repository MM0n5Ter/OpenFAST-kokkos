"""Measure isolated expressions and strict OpenMP drivers in sequence."""
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from run_power import ROOT
from run_loads import build_parts
from time_cant import drivers

if __name__=="__main__":
    primary,root = [Path(s).resolve() for s in sys.argv[1:]]
    os.environ.update(OFK_MODE="strict",OMP_NUM_THREADS="4",OPENBLAS_NUM_THREADS="1",OMP_DYNAMIC="FALSE")
    out=root/"timing"
    out.mkdir()
    _,fc,flags,_=build_parts(primary.parent/"openfast-pin-omp")
    shutil.copyfile(root/"capture-omp/pin_trace/trace.bin",out/"trace.bin")
    sp.run([fc,*flags,"-O3","-c",HERE/"reference.f90"],cwd=out,check=True)
    sp.run([fc,*flags,"-O3",HERE/"time_pair.f90","reference.o",root/"on-omp/calc_write_output.o",
            "-lstdc++","-o","time.exe"],cwd=out,check=True)
    with (out/"kernel.csv").open("xb") as f:
        sp.run([out/"time.exe"],cwd=out,stdout=f,check=True)
    drivers(primary,ROOT/"build-cant",root/"system",out)

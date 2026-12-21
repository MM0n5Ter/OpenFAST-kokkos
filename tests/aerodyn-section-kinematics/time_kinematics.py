"""MHK OpenMP driver process timings for the section kinematics output path."""
import os
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"aerodyn-set-vtk-surface"))
from time_tower import drivers

if __name__=="__main__":
    primary,root = [Path(s).resolve() for s in sys.argv[1:]]
    os.environ.update(OFK_MODE="strict",OMP_NUM_THREADS="4",OPENBLAS_NUM_THREADS="1",OMP_DYNAMIC="FALSE")
    out = root/"timing"
    out.mkdir()
    drivers(primary,root,out)

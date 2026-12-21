"""Run both short driver timings sequentially with identical thread settings."""
import os
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"aerodyn-section-kinematics"))
from time_kinematics import drivers
from time_helix import run

if __name__=="__main__":
    primary,root = [Path(s).resolve() for s in sys.argv[1:]]
    os.environ.update(OFK_MODE="strict",OMP_NUM_THREADS="4",OPENBLAS_NUM_THREADS="1",OMP_DYNAMIC="FALSE")
    out=root/"timing"
    out.mkdir()
    drivers(primary,root,out)
    run(primary,root)

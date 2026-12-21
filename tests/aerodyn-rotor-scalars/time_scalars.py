"""Use the existing strict OpenMP driver harness on fresh executables."""
import os
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
from run_scalars import ROOT
from time_cant import drivers

if __name__ == "__main__":
    primary,root = [Path(s).resolve() for s in sys.argv[1:]]
    os.environ.update(OFK_MODE="strict",OMP_NUM_THREADS="4",OPENBLAS_NUM_THREADS="1",OMP_DYNAMIC="FALSE")
    out = root/"timing"
    out.mkdir()
    drivers(primary,ROOT/"build-cant",root/"system",out)

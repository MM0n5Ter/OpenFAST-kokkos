"""Check the FVW path separately using the archived short HelicalWake deck."""
import csv
import os
from pathlib import Path
import shutil
from statistics import median
import subprocess as sp
import sys
from time import perf_counter_ns

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-set-cant-angle"))
from time_cant import DRIVER, outputs


def run(primary,root):
    deck=HERE.parents[1]/"build-cant/replay-omp"
    expected=outputs(deck/"pin")
    if len(expected)!=1:
        raise ValueError(deck)
    binaries=[primary/"build-nodal-gpin"/DRIVER,root/"system/omp"/DRIVER]
    out=root/"timing-helix"
    out.mkdir()
    ratios=[]
    with (out/"pairs.csv").open("x",newline="") as stream:
        writer=csv.writer(stream,lineterminator="\n")
        writer.writerow(["case","pair","first","pin_ms","on_ms","ratio"])
        for pair in range(21):
            times=[0.,0.]
            for side in (pair%2,1-pair%2):
                folder=out/f"helix-{pair}-{side}"
                shutil.copytree(deck/"input",folder)
                with (folder/"driver.log").open("xb") as log:
                    start=perf_counter_ns()
                    sp.run([binaries[side],"ad_driver.dvr"],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
                    times[side]=(perf_counter_ns()-start)/1.e6
                if "terminated normally" not in (folder/"driver.log").read_text(errors="replace") or outputs(folder)!=expected:
                    raise ValueError(folder)
            if pair:
                ratios.append(times[1]/times[0])
                writer.writerow(["helix",pair,("pin","on")[pair%2],*times,ratios[-1]])
    print("HelicalWake",median(ratios),sum(x>1.10 for x in ratios))


if __name__=="__main__":
    os.environ.update(OFK_MODE="strict",OMP_NUM_THREADS="4",OPENBLAS_NUM_THREADS="1",OMP_DYNAMIC="FALSE")
    run(*(Path(s).resolve() for s in sys.argv[1:]))

"""Paired driver timings on decks with active nodal projections."""
import csv
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys
from time import perf_counter_ns

sys.path.insert(0,str(Path(__file__).resolve().parent))
from capture_frame import outputs, payload


def run(primary,root,deck,folder):
    folder.mkdir()
    active=root/"active-omp"
    path="modules/aerodyn/aerodyn_driver.exe"
    binaries=(primary/"build-nodal-gpin"/path,root/"system/omp"/path)
    def data(d):
        if deck=="helix":
            return outputs(d)
        vtk={p.name:p.read_bytes() for p in (d/"vtk").iterdir() if p.is_file()}
        if len(vtk)!=17:
            raise ValueError(d)
        return payload(d/"ad_driver.outb"),vtk
    expected=data(active/"pin_trace"/deck)
    with (folder/"pairs.csv").open("x",newline="") as f:
        writer=csv.writer(f,lineterminator="\n")
        writer.writerow(["case","pair","first","pin_ms","on_ms","ratio"])
        for pair in range(21):
            times=[0.,0.]
            for side in (pair%2,1-pair%2):
                dest=folder/f"{deck}-{pair}-{side}"
                shutil.copytree(active/"input"/deck,dest)
                with (dest/"driver.log").open("xb") as log:
                    start=perf_counter_ns()
                    sp.run([binaries[side],"ad_driver.dvr"],cwd=dest,stdout=log,stderr=sp.STDOUT,check=True)
                    times[side]=(perf_counter_ns()-start)/1.e6
                if "terminated normally" not in (dest/"driver.log").read_text(errors="replace") or data(dest)!=expected:
                    raise ValueError(dest)
            if pair:
                writer.writerow([deck,pair,("pin","on")[pair%2],*times,times[1]/times[0]])
                f.flush()


if __name__=="__main__":
    primary,root=(Path(v).resolve() for v in sys.argv[1:])
    os.environ.update(OFK_MODE="strict",OMP_NUM_THREADS="4",OPENBLAS_NUM_THREADS="1",OMP_DYNAMIC="FALSE")
    run(primary,root,"mhk",root/"timing")
    run(primary,root,"helix",root/"timing-helix")

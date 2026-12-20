"""Exercise the new setup against the saved OLAF capture and collect isolated coverage."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
SEL = HERE.parent/"aerodyn-bld-nd-outs-set-out-param"
sys.path[:0] = [str(SEL),str(HERE.parent/"aerodyn-all-bld-nd-outs-init-out")]
from run_replay import unpack, build_parts
from run_capture import coverage


def replay(root, prior, builds, job):
    timed = job=="time"
    config = "omp" if timed else "r8"
    _,fc,flags,libs = build_parts(builds/("openfast-pin-"+config))
    prev = root/("on-"+config)
    work = root/job
    work.mkdir()
    inputs,expected = unpack((prior/"olaf-r8/setup.bin").read_bytes())
    if not expected or expected!=(prior/"olaf-r8/actual.bin").read_bytes():
        raise ValueError("invalid reference")
    (work/"input.bin").write_bytes(inputs)
    caller = SEL/("time_selection.f90" if timed else "l0b_selection.f90")
    extra = [prior/config/"oracle.o"] if timed else []
    opts = ["-O3"] if timed else ["-O0","-fcheck=all"]
    run = work/"check.exe"
    sp.run([fc,"-I",prev,"-I",prior/config,"-I",SEL,*flags,*opts,"-Wl,--stack,33554432",
            caller,*extra,prev/"candidate.o",prev/"nodal.o",prev/"lookup.o","-lstdc++",*libs,"-o",run],
           cwd=work,check=True)
    with (work/("time.csv" if timed else "check.log")).open("xb") as log:
        sp.run([run],cwd=work,stdout=log,check=True)
    if not timed:
        if (work/"actual.bin").read_bytes()!=expected:
            raise ValueError("OLAF replay mismatch")
        print("exact",len(expected),sha256(expected).hexdigest())


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("job",choices=["coverage","replay","time"])
    parser.add_argument("builds",type=Path)
    parser.add_argument("root",type=Path)
    args = parser.parse_args()
    root = args.root.resolve()
    builds = args.builds.resolve()
    os.environ["OMP_NUM_THREADS"] = "4" if args.job=="time" else "1"
    if args.job=="coverage":
        _,fc,flags,libs = build_parts(builds/"openfast-pin-r8")
        (root/"coverage").mkdir()
        coverage(root/"on-r8",root/"coverage",fc,flags,libs,dump="nodes.bin")
    else:
        replay(root,root.parent/"build-selection",builds,args.job)

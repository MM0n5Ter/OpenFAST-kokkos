"""Paired complete-process costs of the two short nodal selection decks."""
import argparse
import csv
import os
from pathlib import Path
import shutil
from statistics import median
import subprocess
from time import perf_counter_ns


def outputs(folder):
    result = {}
    for path in folder.glob("ad_driver*.out"):
        rows = path.read_bytes().splitlines()
        i = next(i for i,line in enumerate(rows) if line.split()[:1] == [b"Time"])
        if len(rows)-i<3 or b"AB1N001CmA" not in rows[i]:
            raise ValueError(path)
        result[path.name] = rows[i:]
    return result


def measure(src, dest, exe, expected):
    shutil.copytree(src, dest, ignore=shutil.ignore_patterns("*.log","*.out*","vtk*"))
    env = dict(os.environ, OFK_MODE="strict", OMP_NUM_THREADS="4", OPENBLAS_NUM_THREADS="1", OMP_DYNAMIC="FALSE")
    with (dest/"driver.log").open("xb") as log:
        start = perf_counter_ns()
        subprocess.run([exe,"ad_driver.dvr"],cwd=dest,env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
        ms = (perf_counter_ns()-start)/1.e6
    if b"terminated normally" not in (dest/"driver.log").read_bytes() or outputs(dest)!=expected:
        raise ValueError(f"driver validation failed in {dest}")
    return ms


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("review","pin","output"):
        parser.add_argument(key,type=Path)
    parser.add_argument("--driver-build",type=Path)
    args = parser.parse_args()
    decks = args.review/"decks/pin/modules/aerodyn"
    drivers = [(root/"modules/aerodyn/aerodyn_driver.exe").resolve() for root in (args.pin,args.driver_build or args.review/"fomp")]
    args.output.mkdir(parents=True)
    shutil.copytree(decks/"BAR_Baseline", args.output/"BAR_Baseline")
    with (args.output/"pairs.csv").open("x",newline="") as stream:
        writer = csv.writer(stream,lineterminator="\n")
        writer.writerow(["case","pair","first","pin_ms","on_ms","ratio"])
        for name, count in [("ad_B1n2_OLAF",1),("ad_MultipleHAWT",2)]:
            src = decks/name
            expected = outputs(src)
            if len(expected)!=count:
                raise ValueError(src)
            ratios = []
            for pair in range(21):
                ms = [0.,0.]
                for i in (pair%2,1-pair%2):
                    ms[i] = measure(src,args.output/f"{name}-{pair}-{i}",drivers[i],expected)
                if pair:
                    ratios.append(ms[1]/ms[0])
                    writer.writerow([name,pair,("pin","on")[pair%2],*ms,ratios[-1]])
                    stream.flush()
            print(name,median(ratios),flush=True)


if __name__=="__main__":
    main()

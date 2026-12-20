"""OpenMP R8 setup timing plus paired strict drivers on the saved MHK VTK deck."""
import csv
import os
from pathlib import Path
import shutil
from statistics import median
import subprocess as sp
import sys
from time import perf_counter_ns

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_tower import build_parts, ROOT, HERE
from run_cant import output_object


def setup(primary, root, out):
    saved = primary/"build-vtk-port/omp-on"
    _, fc, flags, libs = build_parts(primary.parent/"openfast-pin-omp")
    on = root/"on-omp"
    shutil.copyfile(root/"capture-omp/pin_trace/mhk/tower.bin", out/"tower.bin")
    exe = out/"time.exe"
    cant = on if (on/"cant_angle.o").exists() else ROOT/"build-cant-simd/pure-on-omp"
    sp.run([fc, "-I", on, "-I", saved, *flags, "-O3", "-Wl,--stack,33554432",
            HERE/"time_tower.f90", saved/"oracle.o", on/"candidate.o", on/"tower.o",
            cant/"cant_angle.o", saved/"setoutparam.o",
            output_object(on, saved), *libs, "-lstdc++", "-o", exe], cwd=out, check=True)
    with (out/"setup.csv").open("xb") as stream:
        sp.run([exe], cwd=out, stdout=stream, check=True)


def outputs(folder):
    return {p.name:p.read_bytes() for p in (folder/"vtk").iterdir() if p.is_file()}


def drivers(primary, root, out):
    src = primary/"build-vtk-r5/omp/mhk"
    expected = outputs(src/"pin")
    if len(expected)!=17 or sum("TowerSurface" in key for key in expected)!=2:
        raise ValueError(src)
    drivers = [(folder/"modules/aerodyn/aerodyn_driver.exe") for folder in
               (primary/"build-nodal-gpin", root/"system/omp")]
    ratios = []
    with (out/"pairs.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["case", "pair", "first", "pin_ms", "on_ms", "ratio"])
        for pair in range(21):
            ms = [0., 0.]
            for side in (pair%2, 1-pair%2):
                dest = out/f"mhk-{pair}-{side}"
                shutil.copytree(src/"input", dest)
                with (dest/"driver.log").open("xb") as log:
                    start = perf_counter_ns()
                    sp.run([drivers[side], "ad_driver.dvr"], cwd=dest,
                           stdout=log, stderr=sp.STDOUT, check=True)
                    ms[side] = (perf_counter_ns()-start)/1.e6
                if b"terminated normally" not in (dest/"driver.log").read_bytes() or outputs(dest)!=expected:
                    raise ValueError(dest)
            if pair:
                ratios.append(ms[1]/ms[0])
                writer.writerow(["mhk",pair,("pin","on")[pair%2],*ms,ratios[-1]])
                stream.flush()
        print("MHK",median(ratios),flush=True)


if __name__=="__main__":
    primary, root = (Path(s).resolve() for s in sys.argv[1:])
    os.environ.update(OFK_MODE="strict", OMP_NUM_THREADS="4", OPENBLAS_NUM_THREADS="1", OMP_DYNAMIC="FALSE")
    out = root/"timing"
    out.mkdir()
    setup(primary, root, out)
    drivers(primary, root, out)

"""Time public calls and strict OpenMP drivers on an otherwise idle CPU."""
import csv
import os
from pathlib import Path
import shutil
from statistics import median
import subprocess as sp
import sys
from time import perf_counter_ns

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output"))
sys.path.insert(0, str(HERE))
from run_cant import build_parts, output_object

DRIVER = "modules/aerodyn/aerodyn_driver.exe"


def outputs(folder):
    result = {}
    for path in folder.glob("ad_driver*.out"):
        rows = path.read_bytes().splitlines()
        start = next(i for i, row in enumerate(rows) if row.split()[:1] == [b"Time"])
        if len(rows)-start < 3 or any(b"***" in row for row in rows[start+2:]):
            raise ValueError(path)
        result[path.name] = rows[start:]
    return result


def setup(primary, root, out):
    saved = primary/"build-vtk-port/omp-on"
    build = primary.parent/"openfast-pin-omp"
    _, fc, flags, libs = build_parts(build)
    on = root/"pure-on-omp"
    shutil.copyfile(root/"replay-omp/trace/cant.bin", out/"cant.bin")
    exe = out/"time.exe"
    sp.run([fc, "-I", on, "-I", saved, *flags, "-O3", "-Wl,--stack,33554432",
            HERE/"time_cant.f90", saved/"oracle.o", on/"candidate.o", on/"cant_angle.o",
            saved/"setoutparam.o", output_object(on, saved),
            (on if (on/"vtk_blade.o").exists() else saved)/"vtk_blade.o",
            *libs, "-lstdc++", "-o", exe], cwd=out, check=True)
    with (out/"setup.csv").open("xb") as stream:
        sp.run([exe], cwd=out, stdout=stream, check=True)


def drivers(primary, root, system, out):
    base = HERE.parents[1]/"build-selection/review/decks/pin/modules/aerodyn"
    shutil.copytree(base/"BAR_Baseline", out/"BAR_Baseline")
    executables = [primary/"build-nodal-gpin"/DRIVER, system/"omp"/DRIVER]
    cases = [("helix", root/"replay-omp/input", root/"replay-omp/pin", 1),
             ("multiple", base/"ad_MultipleHAWT", base/"ad_MultipleHAWT", 2)]
    with (out/"pairs.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["case", "pair", "first", "pin_ms", "on_ms", "ratio"])
        for name, src, prior, count in cases:
            expected = outputs(prior)
            if len(expected) != count:
                raise ValueError(prior)
            ratios = []
            for pair in range(21):
                ms = [0., 0.]
                for side in (pair%2, 1-pair%2):
                    dest = out/f"{name}-{pair}-{side}"
                    shutil.copytree(src, dest, ignore=shutil.ignore_patterns("*.log", "*.out*", "vtk*"))
                    with (dest/"driver.log").open("xb") as log:
                        start = perf_counter_ns()
                        sp.run([executables[side], "ad_driver.dvr"], cwd=dest,
                               stdout=log, stderr=sp.STDOUT, check=True)
                        ms[side] = (perf_counter_ns()-start)/1.e6
                    if b"terminated normally" not in (dest/"driver.log").read_bytes() or outputs(dest) != expected:
                        raise ValueError(dest)
                if pair:
                    ratios.append(ms[1]/ms[0])
                    writer.writerow([name, pair, ("pin", "on")[pair%2], *ms, ratios[-1]])
                    stream.flush()
            print(name, median(ratios), flush=True)


if __name__ == "__main__":
    primary, root, system = (Path(v).resolve() for v in sys.argv[1:])
    os.environ.update(OFK_MODE="strict", OMP_NUM_THREADS="4", OPENBLAS_NUM_THREADS="1", OMP_DYNAMIC="FALSE")
    out = root/"timing"
    out.mkdir()
    setup(primary, root, out)
    drivers(primary, root, system, out)

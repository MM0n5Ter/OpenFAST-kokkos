"""Paired VTK driver timings on the saved OpenMP R8 fallback decks."""
import argparse
import csv
from hashlib import sha256
import os
from pathlib import Path
import re
import shutil
from statistics import median
import subprocess
import sys
from time import perf_counter_ns

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_l0b import surfaces


def driver(root, overlay):
    config = dict(re.findall(r"(?m)^(\w+):[^=\n]+=(.*)$", (root/"CMakeCache.txt").read_text()))
    if (config["CMAKE_BUILD_TYPE"] != "Release" or config["OPENMP"] != "ON"
            or config["DOUBLE_PRECISION"] != "ON"
            or (config.get("OPENFAST_KOKKOS") == "ON") != overlay):
        raise ValueError(f"expected matched Release R8 OpenMP builds: {root}")
    return root/"modules/aerodyn"/("aerodyn_driver.exe" if os.name == "nt" else "aerodyn_driver")


def run(exe, folder, env, expected):
    with (folder/"driver.log").open("xb") as log:
        start = perf_counter_ns()
        subprocess.run([exe, "ad_driver.dvr"], cwd=folder, stdout=log,
                       stderr=subprocess.STDOUT, env=env, check=True)
        ms = (perf_counter_ns()-start)/1.e6
    text = (folder/"driver.log").read_text(errors="replace")
    if text.count("Profile coordinates missing") != 1 or "terminated normally" not in text:
        raise ValueError(f"missing fallback or incomplete run in {folder}")
    actual = {name: sha256(path.read_bytes()).hexdigest() for name, path in surfaces(folder).items()}
    if actual != expected:
        raise ValueError(f"VTK difference in {folder}")
    return ms


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("campaign", "pin", "overlay", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    exes = [driver(root.resolve(), i == 1) for i, root in enumerate((args.pin, args.overlay))]
    env = dict(os.environ, OFK_MODE="strict", OMP_NUM_THREADS="4", OPENBLAS_NUM_THREADS="1",
               OMP_DYNAMIC="FALSE")
    args.output.mkdir(parents=True)
    with (args.campaign/"vtk.csv").open(newline="") as stream:
        manifest = list(csv.DictReader(stream))
    with (args.output/"pairs.csv").open("x", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["case", "pair", "first", "pin_ms", "overlay_ms", "ratio"])
        for case, count in (("mhk", 17), ("elliptic", 13), ("helix", 17)):
            expected = {r["file"]: r["sha256"] for r in manifest if r["case"] == case}
            if len(expected) != count:
                raise ValueError(f"incomplete manifest for {case}")
            ratios = []
            for pair in range(21):
                elapsed = [None, None]
                for index in (pair % 2, 1 - pair % 2):
                    folder = args.output/case/f"{pair:02}-{index}"
                    shutil.copytree(args.campaign/case/"input", folder)
                    elapsed[index] = run(exes[index], folder, env, expected)
                if pair:
                    ratios.append(elapsed[1]/elapsed[0])
                    writer.writerow([case, pair, ("pin", "overlay")[pair % 2], *elapsed, ratios[-1]])
                    stream.flush()
            print(case, "median paired ratio", median(ratios), flush=True)


if __name__ == "__main__":
    main()

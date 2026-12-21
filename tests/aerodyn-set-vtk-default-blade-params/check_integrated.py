"""Run an integrated strict AeroDyn driver against a completed run_l0b.py campaign."""
import argparse
import csv
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_l0b import CASES, surfaces


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("campaign", type=Path)
    parser.add_argument("driver", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    runner = args.driver.resolve()
    env = dict(os.environ, OFK_MODE="strict", OPENBLAS_NUM_THREADS="1", OMP_DYNAMIC="FALSE")
    env.setdefault("OMP_NUM_THREADS", "1")
    with (args.campaign/"vtk.csv").open(newline="") as f:
        manifest = list(csv.DictReader(f))
    for label, _, _, blades, _, hits in CASES:
        folder = args.output/label
        shutil.copytree(args.campaign/label/"input", folder)
        with (folder/"driver.log").open("wb") as log:
            subprocess.run([runner, "ad_driver.dvr"], cwd=folder, stdout=log,
                           stderr=subprocess.STDOUT, env=env, check=True)
        log = (folder/"driver.log").read_text(errors="replace")
        if log.count("Profile coordinates missing") != int(hits > 0) or "terminated normally" not in log:
            raise ValueError(f"unexpected log {folder}")
        files = surfaces(folder)
        expected = {r["file"]:r["sha256"] for r in manifest if r["case"] == label}
        if label != "disabled" and len(expected) < 2*blades:
            raise ValueError(f"incomplete manifest for {label}")
        if files.keys() != expected.keys():
            raise ValueError(f"file set mismatch {label}")
        for name, path in files.items():
            frozen = args.campaign/label/"pin"/name
            if sha256(frozen.read_bytes()).hexdigest() != expected[name] or path.read_bytes() != frozen.read_bytes():
                raise ValueError(f"difference in {label} {name}")
        print(label, len(files), "matched", flush=True)


if __name__ == "__main__":
    main()

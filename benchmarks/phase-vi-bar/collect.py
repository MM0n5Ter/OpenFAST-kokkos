#!/usr/bin/env python3
"""Combine complete Serial and Discovery reports, retaining like-for-like comparisons."""
import argparse
from pathlib import Path
from collections import Counter
import math
import shutil

from metrics import BAR, HERE, read, write


def collect(batches, home):
    seen = set()
    hashes = {}
    combined = {file: [] for file in ["perf", "profile", "precision", "time", "loads", "checks"]}
    for batch in batches:
        tables = {file: read(batch/(file+".csv")) for file in combined}
        costs = tables["perf"]
        models = {r["label"] for r in costs}
        if models & seen:
            raise ValueError("Use only one run of each hardware configuration")
        for platform in ("omp1", "omp8", "h100", "serial"):
            labels = {label for label in models if label.endswith(platform)}
            if not labels:
                continue
            required = {f"port-{mode}-{platform}" for mode in ["strict", "fast"]}
            if platform != "h100":
                required.add("pin-"+platform)
            if labels != required:
                raise ValueError(f"Incomplete {platform} matrix")
        for label in models:
            names = BAR if label.endswith("omp8") else BAR+["ramp", "holds"]
            if Counter(r["case"] for r in costs if r["label"] == label) != Counter(names):
                raise ValueError(f"Missing or duplicate cases for {label}")
            if label.startswith("port"):
                checks = [r for r in tables["checks"] if r["model"] == label]
                if Counter(r["case"] for r in checks) != Counter(names) or any(
                        not math.isfinite(float(r["max_rel"])) for r in checks):
                    raise ValueError(f"Missing or invalid checks for {label}")
                if sum(r["label"] == label for r in tables["profile"]) != 1:
                    raise ValueError(f"Missing diagnostic for {label}")
        seen |= models
        for row in costs:
            name = row["case"]
            if row["input_sha256"] != hashes.setdefault(name, row["input_sha256"]):
                raise ValueError(f"Deck mismatch between systems for {name}")
            if min(float(row[k]) for k in ("wall_s", "loop_s", "speedup")) <= 0:
                raise ValueError(f"Invalid timing for {name}")
        for filename, rows in tables.items():
            combined[filename].extend(rows)
        dest = home/"report/series"
        dest.mkdir(parents=True, exist_ok=True)
        for records in (batch/"runs").glob("*/records.tar.xz"):
            target = home/"runs"/records.parent.name
            target.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(records, target/records.name)
        for src in (batch/"series").glob("*.csv"):
            shutil.copyfile(src, dest/src.name)
    for file, rows in combined.items():
        folder = "perf" if file in ("perf", "profile") else "report"
        write(home/f"{folder}/{file}.csv", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("batches", type=Path, nargs="+")
    parser.add_argument("--home", type=Path, default=HERE)
    args = parser.parse_args()
    collect(args.batches, args.home)

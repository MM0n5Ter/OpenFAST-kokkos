#!/usr/bin/env python3
"""Precision of one run against another (notes/benchmarks.md §3): per output channel, the maximum relative difference,
the variance-normalised RMSE and whether the channel is identical at output resolution; optionally the error against time.
  compare.py <reference run dir> <run dir> [--csv out.csv] [--curve out.csv]
Both directories hold the same output files at the same relative paths (.outb, or .out text). Prints one summary line per
file and one line in all. Needs numpy and OpenFAST's reg_tests/lib (run with opt/venv-rtest/bin/python).
The .outb format stores channels quantised to 16 bits, so "identical" there means identical at that resolution; use
full-precision text output (OutFmt ES25.16E3 in the deck) when the last bits matter."""
import csv
import glob
import os
import sys

import numpy as np

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(here, "..", "deps", "openfast", "reg_tests", "lib"))
from fast_io import load_output  # noqa: E402


def channels(path):
    data, info, _ = load_output(path)
    return np.asarray(data, dtype=float), [str(n).strip() for n in info["attribute_names"]]


def main():
    a_dir, b_dir = sys.argv[1], sys.argv[2]
    out = sys.argv[sys.argv.index("--csv") + 1] if "--csv" in sys.argv else None
    curve = sys.argv[sys.argv.index("--curve") + 1] if "--curve" in sys.argv else None
    rows, curves, nfile, nident, worst = [], [], 0, 0, (0.0, "", "")
    files = sorted(glob.glob(os.path.join(a_dir, "**", "*.outb"), recursive=True)) or \
        sorted(glob.glob(os.path.join(a_dir, "**", "*.out"), recursive=True))
    for f in files:
        rel = os.path.relpath(f, a_dir)
        g = os.path.join(b_dir, rel)
        if not os.path.exists(g):
            print(f"{rel}: MISSING in {b_dir}")
            continue
        a, names = channels(f)
        b, _ = channels(g)
        if a.shape != b.shape:
            print(f"{rel}: SHAPE {a.shape} vs {b.shape}")
            continue
        nfile += 1
        ident = 0
        err_t = np.zeros(a.shape[0])
        for k, name in enumerate(names):
            x, y = a[:, k], b[:, k]
            same = np.array_equal(x, y, equal_nan=True)
            scale = np.nanmax(np.abs(x)) or 1.0
            d = np.abs(y - x)
            maxrel = float(np.nanmax(d) / scale)
            sd = float(np.nanstd(x))
            vrmse = float(np.sqrt(np.nanmean((y - x) ** 2)) / sd) if sd > 0 else (0.0 if same else float("inf"))
            ident += same
            rows.append([rel, name, int(same), f"{maxrel:.3e}", f"{vrmse:.3e}"])
            if k > 0:  # channel 0 is time
                err_t = np.maximum(err_t, np.nan_to_num(d / scale))
                if maxrel > worst[0]:
                    worst = (maxrel, rel, name)
        nident += ident == len(names)
        curves.append((rel, a[:, 0], err_t))
        print(f"{rel}: {ident} of {len(names)} channels identical; worst max-relative difference "
              f"{max(float(r[3]) for r in rows[-len(names):]):.1e}")
    print(f"TOTAL {nfile} files, {nident} with every channel identical; worst {worst[0]:.1e} ({worst[1]} {worst[2]})")
    if out:
        with open(out, "w", newline="") as fh:
            w = csv.writer(fh)
            w.writerow(["file", "channel", "identical", "max_rel_diff", "vrmse"])
            w.writerows(rows)
    if curve:
        with open(curve, "w", newline="") as fh:
            w = csv.writer(fh)
            w.writerow(["file", "time", "max_over_channels_rel_diff"])
            for rel, t, e in curves:
                w.writerows([rel, f"{ti:.6g}", f"{ei:.3e}"] for ti, ei in zip(t, e))


if __name__ == "__main__":
    main()

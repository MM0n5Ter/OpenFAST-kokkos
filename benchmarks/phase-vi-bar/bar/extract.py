#!/usr/bin/env python3
"""Pack a BAR global wake VTK frame for one-to-one comparison of pin and port.

points holds global xyz (m). segments indexes pairs of points, with signed
circulation gamma (m²/s) in the same order. To recover blade/age/span indexing,
reshape points[:90*near_rows] to (3, near_rows, 30, 3) and the remainder to
(3, far_rows, 2, 3). Row zero contains the lifting lines in the near wake.
"""
import argparse
from pathlib import Path

import numpy as np


def read_segments(path):
    """Read the ASCII POLYDATA layout emitted by OLAF's AllSeg writer."""
    rows = path.read_text().splitlines()
    start = rows.index("DATASET POLYDATA") + 1
    kind, count, _ = rows[start].split()
    if kind != "POINTS":
        raise ValueError(f"Missing POINTS in {path}")
    end = start + 1 + int(count)
    points = np.loadtxt(rows[start + 1:end], ndmin=2)
    start = next(i for i in range(end, len(rows)) if rows[i].startswith("LINES "))
    _, count, size = rows[start].split()
    count = int(count)
    end = start + 1 + count
    lines = np.loadtxt(rows[start + 1:end], dtype=np.int32, ndmin=2)
    if (int(size) != count * 3 or lines.shape != (count, 3) or
            not np.all(lines[:, 0] == 2)):
        raise ValueError(f"Invalid segment connectivity in {path}")
    segments = lines[:, 1:]
    if segments.min() < 0 or segments.max() >= len(points):
        raise ValueError(f"Invalid point index in {path}")
    start = rows.index(f"CELL_DATA {count}", end)
    if rows[start+1].split()[:2] != ["SCALARS", "Gamma"] or rows[start+2] != "LOOKUP_TABLE default":
        raise ValueError(f"Missing Gamma in {path}")
    gamma = np.loadtxt(rows[start + 3:start + 3 + count], ndmin=1)
    if gamma.shape != (count,) or not (np.isfinite(gamma).all() and np.isfinite(points).all()):
        raise ValueError(f"Invalid position or circulation in {path}")
    return points, segments, gamma


def extract(case, output, step=None):
    def field(filename, key):
        rows = (case / filename).read_text().splitlines()
        value, = [r.split()[0] for r in rows if r.split()[1:2] == [key]]
        return float(value)

    dt = field("ad_driver.dvr", "DT")
    if step is None:
        step = round(field("ad_driver.dvr", "TMax") / dt)
    path = case / "vtk_fvw" / f"ad_driver.FVW_Glb.AllSeg.{step:09d}.vtk"
    points, segments, gamma = read_segments(path)
    # These decks use one OLAF update per driver step and 30 nodes per blade.
    near = int(field("OLAF.dat", "nNWPanels"))
    far = int(field("OLAF.dat", "nFWPanels"))
    near_rows = min(step, near) + 2
    far_rows = min(step - near, far) + 1 if step > near else 0
    if points.shape != (3 * (30 * near_rows + 2 * far_rows), 3):
        raise ValueError(f"Unexpected BAR wake layout in {path}")
    np.savez_compressed(output, points=points, segments=segments, gamma=gamma,
                        step=step, time_s=step * dt, near_rows=near_rows, far_rows=far_rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("case", type=Path, help="Completed bar-frames case directory")
    parser.add_argument("output", type=Path, help="Output .npz file")
    parser.add_argument("--step", type=int, help="VTK step number (default: final step)")
    args = parser.parse_args()
    extract(args.case, args.output, args.step)

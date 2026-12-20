#!/usr/bin/env python3
"""Plot three matched BAR OLAF wake frames and highlight VTK differences."""
import argparse
from pathlib import Path

from matplotlib.collections import LineCollection
from matplotlib.figure import Figure
from matplotlib.lines import Line2D
import numpy as np


NAVY, TEAL, RED = "#15283D", "#007F86", "#CA4935"
SLATE, RULE = "#4C6275", "#D9E2EA"


def load_pair(pin, port, step):
    frames = []
    for folder in (pin, port):
        path = folder / f"frame-{step}.npz"
        with np.load(path, allow_pickle=False) as f:
            frame = dict(f)
        points, segments, gamma = frame["points"], frame["segments"], frame["gamma"]
        if (frame["step"] != step or not np.isclose(frame["time_s"], step / 10) or
                frame["near_rows"] <= 0 or frame["far_rows"] < 0 or gamma.ndim != 1 or
                points.shape != (90 * frame["near_rows"] + 6 * frame["far_rows"], 3) or
                segments.shape != (len(gamma), 2) or segments.min() < 0 or
                segments.max() >= len(points) or not np.isfinite(points).all() or
                not np.isfinite(gamma).all()):
            raise ValueError(f"Invalid BAR frame at step {step} in {path}")
        frames.append(frame)
    for key in ("time_s", "near_rows", "far_rows", "segments"):
        if not np.array_equal(frames[0][key], frames[1][key]):
            raise ValueError(f"Mismatched {key} at step {step}")
    return frames


def project(points):
    """Shared orthographic view, preserving lengths in the image plane."""
    az, el, roll = np.deg2rad([-37, 32, -22])
    sa, ca = np.sin(az), np.cos(az)
    sr, cr = np.sin(roll), np.cos(roll)
    view = np.array([[ca, sa, 0], [sa*np.sin(el), -ca*np.sin(el), np.cos(el)]])
    return points @ view.T @ np.array([[cr, sr], [-sr, cr]])


def draw_wake(ax, frame, color, changed=None):
    xy = project(frame["points"])
    lines = xy[frame["segments"]]
    n = int(frame["near_rows"])
    near = xy[:90*n].reshape(3, n, 30, 2)
    far = xy[90*n:].reshape(3, -1, 2, 2)
    # Always show the full filament mesh, including zero-strength segments.
    ax.add_collection(LineCollection(lines, colors=color, alpha=.26, linewidths=.53))
    ax.add_collection(LineCollection(near[:, :, -1], colors=color, linewidths=1.3))
    if far.size:
        ax.add_collection(LineCollection(far[:, :, -1], colors=color, linewidths=1.3))
    ax.add_collection(LineCollection(near[:, 0], colors=NAVY if changed is None else SLATE,
                                     linewidths=2.4, capstyle="round"))
    if changed is not None and changed.any():
        ax.add_collection(LineCollection(lines[changed], colors=RED, linewidths=1.7,
                                         capstyle="round"))


def plot(pin, port, output, label):
    pairs = [load_pair(pin, port, step) for step in (40, 80, 120)]
    xy = project(np.vstack([frame["points"] for pair in pairs for frame in pair]))
    low, high = xy.min(axis=0) - 6, xy.max(axis=0) + 6
    fig = Figure(figsize=(12, 10), facecolor="white")

    def text(x, y, value, size=12, color=NAVY, weight="normal", ha="left"):
        fig.text(x, y, value, fontsize=size, color=color, weight=weight, ha=ha, va="center")

    text(.018, .958, "BAR rotor wake", 21, weight="bold")
    text(.982, .958, "OLAF   /   90 wake panels   /   8 m/s at 140 m", 12, SLATE, ha="right")
    # Equal-aspect axes use the smaller of the two available physical scales.
    dx, dy = high - low
    length = 50 * min(.28 / dx, .234 * 10 / (12 * dy))
    fig.add_artist(Line2D([.338, .338 + length], [.958, .958], color=SLATE, linewidth=1.6,
                          marker="|", markersize=7, markeredgewidth=1.6))
    text(.352 + length, .958, "50 m", color=SLATE)
    centers = (.244, .535, .826)
    for x, name, color in zip(centers, ["OpenFAST pin", label, "Difference"], [NAVY, TEAL, RED]):
        text(x, .894, name, min(15, 355 / max(len(name), 1)), color, "bold", "center")
    for i, (ref, test) in enumerate(pairs):
        top = .863 - i * .259
        fig.add_artist(Line2D([.018, .982], [top, top], color=RULE, linewidth=1))
        text(.018, top - .089, f"{float(ref['time_s']):g} s", 17, weight="bold")
        text(.018, top - .133, f"{len(ref['segments']):,}", 12, SLATE)
        text(.018, top - .159, "segments", 11.5, SLATE)
        dr = np.linalg.norm(test["points"] - ref["points"], axis=1)
        dg = np.abs(test["gamma"] - ref["gamma"])
        changed = (dr[ref["segments"]] > 0).any(axis=1) | (dg > 0)
        for col, (frame, color) in enumerate(zip((ref, test, ref), (NAVY, TEAL, "#A5B6C5"))):
            ax = fig.add_axes([centers[col] - .14, top - .245, .28, .234])
            ax.set(xlim=(low[0], high[0]), ylim=(low[1], high[1]), aspect="equal")
            ax.axis("off")
            draw_wake(ax, frame, color, changed if col == 2 else None)
        text(.975, top - .206, f"Δr  {dr.max():.2g} m", 12, RED if dr.max() else SLATE,
             ha="right")
        text(.975, top - .237, f"ΔΓ  {dg.max():.2g} m²/s", 12, RED if dg.max() else SLATE,
             ha="right")
    fig.add_artist(Line2D([.018, .982], [.084, .084], color=RULE, linewidth=1))
    text(.018, .056, "Red marks changed segments. Δr is the largest point displacement and ΔΓ the largest absolute circulation change.")
    text(.018, .025, "All frames use the same view and scale. Zero means agreement at VTK precision (8 significant digits).", color=SLATE)
    fig.savefig(output, dpi=160)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pin", type=Path)
    parser.add_argument("port", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--label", default="Kokkos port")
    args = parser.parse_args()
    plot(args.pin, args.port, args.output, args.label)

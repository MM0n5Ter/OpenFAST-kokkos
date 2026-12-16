#!/usr/bin/env python3
"""Make the README figures from recorded results, without rerunning a solver."""
import argparse
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import MaxNLocator, NullLocator
import numpy as np

from bar.extract import extract
from bar.plot import load_pair
from metrics import BAR, HERE, TUNNEL, read, write

NAVY, TEAL, RED = "#15283D", "#007F86", "#CA4935"
BLUE, GREY, RULE = "#406A9C", "#476078", "#D9E2EA"


def figure(title, subtitle, columns, height=5):
    fig, axes = plt.subplots(1, columns, figsize=(12, height))
    fig.subplots_adjust(left=.08, right=.972, bottom=.18, top=.705, wspace=.29)
    fig.text(.025, .894, title, size=20, weight="bold", color=NAVY)
    fig.text(.974, .90, subtitle, size=12, color=GREY, ha="right")
    for ax in axes:
        ax.grid(axis="y", color=RULE, lw=.8)
        ax.tick_params(length=0, pad=5, labelsize=11, labelcolor=GREY)
        ax.set_axisbelow(True)
        for spine in ax.spines.values():
            spine.set_visible(False)
    return fig, axes


def legend(fig, ax, col):
    fig.legend(*ax.get_legend_handles_labels(), loc="upper left", ncol=col,
               bbox_to_anchor=(.018, .862), frameon=False, fontsize=11, labelcolor=NAVY)


def performance(costs, dest):
    by_case = {(r["label"], r["case"]): r for r in costs}
    gpu = ("port-fast-h100", BAR[0]) in by_case
    omp = ("pin-omp8", BAR[0]) in by_case
    base = "pin-omp1" if omp else "pin-serial"
    cases = [by_case[base, name] for name in BAR]
    node, job = cases[0]["node"], cases[0]["job"]
    series = [(base, "OpenFAST · 1 thread", NAVY, "o", "-")]
    if omp:
        series += [("pin-omp8", "OpenFAST · 8 threads", BLUE, "D", "--"),
                   ("port-fast-omp1", "Kokkos · 1 thread", TEAL, "^", "-"),
                   ("port-fast-omp8", "Kokkos · 8 threads", TEAL, "s", "--")]
    else:
        series += [("port-fast-serial", "Kokkos · 1 thread", TEAL, "^", "-")]
    if gpu:
        series += [("port-fast-h100", "Kokkos · H100", RED, "o", "-")]
    subtitle = "Fast mode   /   " + (f"Discovery {node}" if omp else cases[0]["cpu"])
    fig, axes = figure("BAR rotor with OLAF", subtitle, 2, 5.2)
    for ax, field, title in zip(axes, ["wall_s", "ms_per_step"],
                                ["Wall time per trajectory (s)", "Wall time per step (ms)"]):
        for label, caption, color, marker, style in series:
            data = [by_case[label, name] for name in BAR]
            if any((r["node"], r["job"]) != (node, job) for r in data):
                raise ValueError("Hardware or job mismatch")
            ax.plot(range(4), [float(r[field]) for r in data], marker=marker, ms=7, lw=2.1,
                    color=color, ls=style, mfc="white", mew=1.8, label=caption)
        ax.set_title(title, loc="left", fontsize=14, pad=12, weight="bold", color=NAVY)
        ax.set_xticks(range(4), [f"{int(r['full_segments']):,}" for r in cases])
        ax.set_xlim(-.13, 3.13)
        if gpu:
            ticks = [1, 2, 5, 10, 20, 50, 100] if field == "wall_s" else [10, 20, 50, 100, 200, 400]
            ax.set_yscale("log")
            ax.set_yticks(ticks, [str(t) for t in ticks])
            ax.yaxis.set_minor_locator(NullLocator())
        else:
            ax.set_ylim(bottom=0)
            ax.yaxis.set_major_locator(MaxNLocator(5))
    legend(fig, axes[0], len(series))
    fig.text(.5, .045, "Vortex segments at full wake length", color=NAVY, ha="center", fontsize=12)
    fig.savefig(dest, dpi=165)
    plt.close(fig)


def drift(records, dest):
    device = "h100" if any(r["model"].endswith("h100") for r in records) else (
        "omp1" if any(r["model"].endswith("omp1") for r in records) else "serial")
    label = {"h100": "H100", "omp1": "1 CPU thread", "serial": "Serial"}[device]
    fig, axes = figure("BAR wake error over time", label+"   /   542 channels", 2, 5.3)
    maximum = max(float(r["max_rel"]) for r in records if r["model"].endswith(device))
    threshold = 1e-16
    for ax, mode in zip(axes, ["strict", "fast"]):
        for case, color in zip(BAR, [BLUE, TEAL, RED, NAVY]):
            rows = [r for r in records if r["model"] == f"port-{mode}-{device}" and r["case"] == case]
            x = np.array([float(r["time_s"]) for r in rows])
            y = np.array([float(r["max_rel"]) for r in rows])
            if len(x) != int(case.split("-")[1])*4//3 or not np.all(np.diff(x) > 0):
                raise ValueError(f"Missing or unordered steps for {case} {mode}")
            ax.plot(x, y, lw=1.45, color=color, alpha=.9, label=f"{case[4:]} wake rows")
        ax.set_title(mode.capitalize(), loc="left", weight="bold", fontsize=14, color=NAVY)
        ax.set_xlim(0, 24)
        ax.set_xticks(np.arange(0, 25, 4))
        if maximum > 0:
            ax.set_yscale("symlog", linthresh=threshold, linscale=.55)
            ax.set_ylim(-.07*threshold, max(threshold, 2*maximum))
        else:
            ax.set_yticks([0])
        if not any(np.any(line.get_ydata()) for line in ax.lines):
            ax.text(.5, .51, "All samples agree", color=TEAL, ha="center", transform=ax.transAxes)
    legend(fig, axes[0], 4)
    fig.text(.5, .05, "Simulated time (s)   /   largest absolute difference divided by each channel’s peak",
             ha="center", fontsize=11.5, color=NAVY)
    fig.savefig(dest, dpi=165)
    plt.close(fig)


def wake(runs, report):
    rows = []
    with TemporaryDirectory() as tmp:
        folders = [Path(tmp)/s for s in ["pin-serial", "port-fast-serial"]]
        for folder in folders:
            folder.mkdir()
            for step in (0, 40, 80, 120):
                extract(runs/folder.name/"bar-frames", folder/f"frame-{step}.npz", step)
        for step in (0, 40, 80, 120):
            a, b = load_pair(*folders, step)
            rows.append(dict(step=step, time_s=float(a["time_s"]), points=len(a["points"]),
                             segments=len(a["segments"]),
                             max_distance_m=np.linalg.norm(a["points"]-b["points"], axis=1).max(),
                             max_gamma_m2_s=np.abs(a["gamma"]-b["gamma"]).max()))
        write(report/"wake.csv", rows)
        subprocess.run([sys.executable, HERE/"bar/plot.py", *folders, report/"figures/wake.png",
                        "--label", "Kokkos · Serial fast"], check=True)


def render(home, work):
    report = home/"report"
    figs = report/"figures"
    figs.mkdir(parents=True, exist_ok=True)
    phase = [report/"series"/(l+"-holds.csv") for l in ("pin-serial", "port-strict-serial")]
    subprocess.run([sys.executable, HERE/"phase-vi/plot.py", TUNNEL, *phase,
                    figs/"phase-vi.png", "--label", "Kokkos · Serial strict"], check=True)
    wake(work/"runs", report)
    performance(read(home/"perf/perf.csv"), figs/"cost.png")
    drift(read(report/"time.csv"), figs/"drift.png")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path, help="unpacked Serial run directory")
    parser.add_argument("--home", type=Path, default=HERE)
    args = parser.parse_args()
    render(args.home, args.work)

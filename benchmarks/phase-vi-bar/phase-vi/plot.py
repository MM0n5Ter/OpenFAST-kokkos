#!/usr/bin/env python3
"""Plot Phase VI tunnel means, two three-turn model means and their differences."""
import argparse
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import MaxNLocator, NullLocator
import numpy as np

NAVY = "#15283D"
TEAL = "#007F86"
RED = "#CA4935"
MUTED = "#476078"
RULE = "#D9E2EA"
SPEEDS = np.arange(5, 26)
LOADS = (
    ("power_kw", "Rotor power", "kW"),
    ("torque_knm", "Shaft torque", "kN·m"),
    ("flap_knm", "Root flap moment", "kN·m"),
)


def read_csv(path, measured=False):
    data = np.genfromtxt(path, delimiter=",", names=True, encoding="utf-8")
    if not np.array_equal(data["wind_ms"], SPEEDS):
        raise ValueError(f"{path} must contain each setpoint from 5 to 25 m/s in order")
    for name, _, _ in LOADS:
        series = data[name]
        if not np.isfinite(series).all():
            raise ValueError(f"{path} has nonfinite {name}")
        if measured and not ((data[name + "_min"] <= series) & (series <= data[name + "_max"])).all():
            raise ValueError(f"{path} has invalid ranges for {name}")
    return data


def style(ax):
    ax.set_xlim(4.5, 25.5)
    ax.set_xticks([5, 10, 15, 20, 25])
    ax.grid(axis="y", color=RULE, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.tick_params(length=0, pad=6, labelsize=11, labelcolor=MUTED)
    for side in ax.spines.values():
        side.set_visible(False)


def difference(ax, delta, unit):
    """Keep exact zeros visible even when positive errors span several decades."""
    positive = delta[delta > 0]
    maximum = delta.max()
    if maximum == 0:
        ax.set_ylim(-0.11, 1.1)
        ax.set_yticks([0])
        ax.text(0.5, 0.59, f"All {len(delta)} differences are zero", ha="center",
                color=MUTED, fontsize=11, transform=ax.transAxes)
    elif maximum / positive.min() > 100:
        power = int(np.floor(np.log10(positive.min())))
        top = int(np.floor(np.log10(maximum)))
        ax.set_yscale("symlog", linthresh=10.0 ** power)
        ax.set_ylim(-0.09 * (top - power + 1) * 10.0 ** power, 2 * maximum)
        ticks = np.array([power + (top - power - 1) // 3, top])
        ax.set_yticks([0, *10.0 ** ticks], ["0", *(rf"$10^{{{p}}}$" for p in ticks)])
        ax.yaxis.set_minor_locator(NullLocator())
        ax.set_title(f"Absolute difference ({unit})", color=MUTED, fontsize=11, pad=8)
    else:
        # Scale only tick labels. Data retain the physical units of the top panel.
        power = int(np.floor(np.log10(maximum)))
        step = 10.0 ** power
        upper = np.ceil(maximum / step)
        ax.set_ylim(-0.11 * step * upper, 1.1 * step * upper)
        labels = [0, upper / 2, upper]
        ax.set_yticks(np.array(labels) * step, [f"{x:g}" for x in labels])
        annotation = rf"Scale $\times\,10^{{{power}}}$ {unit}" if power else unit
        ax.set_title(annotation, color=MUTED, fontsize=11, pad=8)
    ax.vlines(SPEEDS, 0, delta, color=TEAL, linewidth=1.5)
    ax.scatter(SPEEDS, delta, color=TEAL, s=26, edgecolor="white", linewidth=0.5, zorder=3)


def plot(measured, pin, port, figure, label):
    fig, axes = plt.subplots(2, 3, figsize=(12, 7.25), sharex="col",
                             gridspec_kw={"height_ratios": [2.35, 1]})
    fig.subplots_adjust(left=0.062, right=0.98, bottom=0.108, top=0.763,
                        wspace=0.24, hspace=0.71)
    fig.text(0.032, 0.931, "NREL Phase VI rotor at zero yaw", size=20, weight="bold", color=NAVY)
    fig.text(0.978, 0.936, "NASA Ames  /  Sequence S", size=12, ha="right", color=MUTED)
    for i, (name, title, unit) in enumerate(LOADS):
        top, bottom = axes[:, i]
        style(top)
        style(bottom)
        top.set_title(f"{title} ({unit})", fontsize=14, color=NAVY, weight="bold", pad=10)
        top.yaxis.set_major_locator(MaxNLocator(nbins=6, steps=[1, 2, 3, 4, 5, 10]))
        top.tick_params(labelbottom=False)
        y = measured[name]
        low, high = measured[name + "_min"], measured[name + "_max"]
        top.set_ylim(0, 1.1 * max(high.max(), pin[name].max(), port[name].max()))
        original, = top.plot(SPEEDS, pin[name], lw=2.15, color=NAVY, label="OpenFAST")
        ported, = top.plot(SPEEDS, port[name], "o", mec=TEAL, mfc="white", mew=1.65, ms=7.4,
                           label=label, zorder=3)
        tunnel = top.errorbar(SPEEDS, y, yerr=[y - low, high - y], fmt="D", color=RED,
                              ms=4.6, mec="white", mew=0.5, elinewidth=1.35, capsize=3,
                              label="Tunnel mean and range", zorder=4)
        difference(bottom, np.abs(port[name] - pin[name]), unit)
    fig.legend(handles=[tunnel, original, ported], loc="center left", bbox_to_anchor=(0.024, 0.865),
               ncol=3, frameon=False, fontsize=12, labelcolor=NAVY, handletextpad=0.65)
    fig.text(0.032, 0.347, "Absolute difference between Kokkos and OpenFAST",
             color=NAVY, size=14, weight="bold")
    fig.text(0.52, 0.026, "Nominal wind speed (m/s)", ha="center", fontsize=12, color=NAVY)
    figure.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(figure, dpi=180, facecolor="white")
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("measured", type=Path)
    parser.add_argument("pin", type=Path)
    parser.add_argument("port", type=Path)
    parser.add_argument("figure", type=Path)
    parser.add_argument("--label", default="Kokkos", help="name of the port configuration")
    args = parser.parse_args()
    plot(read_csv(args.measured, True), read_csv(args.pin), read_csv(args.port), args.figure, args.label)


if __name__ == "__main__":
    main()

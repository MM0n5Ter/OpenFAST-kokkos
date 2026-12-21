#!/usr/bin/env python3
"""Paper-style figures from measured section loads and the OLAF VTK grid."""
import argparse
import shutil
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import ScalarFormatter
from matplotlib.colors import LogNorm
import numpy as np

from analyze import CL, GAMMA0, PANELS, analyze
from pdf_report import make
from run import MODES, read_csv, write_csv
from selection import best_modes, zero_core_errors

plt.rcParams.update(
    {
        "font.family": "DejaVu Sans",
        "font.size": 9,
        "axes.labelsize": 10,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "axes.linewidth": 0.72,
        "axes.axisbelow": True,
        "axes.grid": True,
        "grid.color": "#dfdfdf",
        "grid.linewidth": 0.5,
        "legend.fontsize": 8,
        "legend.framealpha": 0.96,
        "legend.edgecolor": "#cecece",
        "legend.borderpad": 0.4,
        "lines.linewidth": 1.35,
        "xtick.labelsize": 8.5,
        "ytick.labelsize": 8.5,
        "mathtext.fontset": "dejavusans",
        "pdf.fonttype": 42,
        "axes.formatter.use_mathtext": True,
    }
)
BLUE, ORANGE, GREEN, RED = "#1f77b4", "#ff7f0e", "#2ca02c", "#d62728"
COLORS = [BLUE, ORANGE]
LABELS = ["Fortran", "Kokkos"]
CASES = [("driver", "AeroDyn driver"), ("coupled", "OpenFAST")]


def select(data, case, mode, grid="precision"):
    return [r for r in data if (r["case"], r["mode"], r["grid"]) == (case, mode, grid)]


def col(rows, name):
    return np.array([float(r[name]) for r in rows])


def panel(ax, letter, x=-0.13, y=1.055):
    ax.text(x, y, f"({letter})", transform=ax.transAxes, fontsize=12, weight="bold", va="bottom")


def save(fig, folder, name):
    for ext in ["png", "pdf"]:
        fig.savefig(folder / f"{name}.{ext}", dpi=300, bbox_inches="tight", pad_inches=0.09)
    plt.close(fig)


def grid(raw, mode):
    folder = raw / "driver/wake/runs" / mode / "vtk_fvw"
    (f,) = folder.glob("*Grid.cross.000000009.vtk")
    with f.open() as stream:
        h = [next(stream).strip() for _ in range(10)]
    if (
        h[5] != "DIMENSIONS 5 201 126"
        or h[9] != "VECTORS Velocity double"
        or not np.allclose(np.array(h[6].split()[1:], float), [0.5, -1.5, 98.5])
        or not np.allclose(np.array(h[7].split()[1:], float), [4, 0.04, 0.04])
    ):
        raise ValueError(f"Unexpected VTK format in {f}")
    a = np.loadtxt(f, skiprows=10).reshape(126, 201, 5, 3)
    if not np.isfinite(a).all():
        raise ValueError("Nonfinite VTK velocity")
    return a


def wake(raw, report, folder):
    # Figure 4's two rows and five snapshots. Slices are simultaneous downstream stations.
    fields = [grid(raw, m) for m in MODES]
    rows = []
    xs = np.arange(5) * 4 + 0.5
    for m, values in zip(MODES[1:], fields[1:]):
        for k, x in enumerate(xs):
            d = values[:, :, k] - fields[0][:, :, k]
            rows.append(
                dict(
                    mode=m,
                    x_m=x,
                    points=d.shape[0] * d.shape[1],
                    changed_w=np.count_nonzero(d[..., 2]),
                    max_abs_velocity_component=float(np.abs(d).max()),
                    max_abs_vertical=float(np.abs(d[..., 2]).max()),
                    vertical_rmse=float(np.sqrt(np.mean(d[..., 2] ** 2))),
                )
            )
    write_csv(report / "vtk.csv", rows)
    best = best_modes(read_csv(report.parent / "perf/summary.csv"))
    driver = best["driver", "stock"]
    selected = MODES.index(driver)
    trace = read_csv(report / "trajectory.csv")
    fig = plt.figure(figsize=(12.7, 5.8))
    outer = fig.add_gridspec(1, 2, width_ratios=(2.05, 1), wspace=0.16)
    gs = outer[0].subgridspec(2, 5, wspace=0.035, hspace=0.04)
    for i, m in enumerate([0, selected]):
        for k, x in enumerate(xs):
            ax = fig.add_subplot(gs[i, k])
            ax.grid(False)
            im = ax.imshow(
                (fields[m][:, :, k, 2] - 0.1).T,
                origin="lower",
                extent=(-1.5, 3.5, -1.5, 6.5),
                cmap="RdBu_r",
                vmin=-0.08,
                vmax=0.08,
                aspect="auto",
                interpolation="nearest",
            )
            ax.set(xticks=[], yticks=[])
            for s in ax.spines.values():
                s.set_visible(False)
            if not i:
                ax.text(
                    0.026,
                    0.976,
                    f"$x={x:.1f}$ m",
                    c="white",
                    fontsize=8.5,
                    va="top",
                    transform=ax.transAxes,
                    bbox=dict(boxstyle="round,pad=.18", fc=".1", ec="none", alpha=0.7),
                )
            if not k:
                ax.set_ylabel(LABELS[i], labelpad=7)
                if not i:
                    panel(ax, "a", -0.25, 1.025)
                    anchor = ax.get_position()
            if i and k == 4:
                end = ax.get_position()
    cax = fig.add_axes([anchor.x0 + 0.058, end.y0 - 0.094, end.x1 - anchor.x0 - 0.116, 0.021])
    fig.colorbar(
        im,
        cax=cax,
        orientation="horizontal",
        extend="both",
        ticks=[-0.08, -0.04, 0, 0.04, 0.08],
        label=r"Vertical velocity perturbation $w-0.1$  (m s$^{-1}$)",
    )
    side = outer[1].subgridspec(2, 1, hspace=0.58)
    ax = fig.add_subplot(side[0])
    panel(ax, "b", -0.19)
    for i, mode in enumerate(["pin", driver]):
        s = select(trace, "driver", mode)
        ax.plot(
            col(s, "time_s"),
            col(s, "chord_weighted_cl"),
            color=[BLUE, ORANGE][i],
            label=LABELS[i],
            marker=["o", "x"][i],
            ms=5,
            mfc="none",
            ls=["-", "--"][i],
        )
    ax.axhline(CL, color="black", ls=":", lw=1, label="Lifting line")
    ax.set(xlabel="Time (s)", ylabel=r"Weighted $C_l$", ylim=(0.455, 0.64))
    ax.legend()
    ax = fig.add_subplot(side[1])
    panel(ax, "c", -0.19)
    for (case, label), color, marker in zip(CASES, [BLUE, ORANGE], ["o", "s"]):
        s = select(trace, case, best[case, "stock"])
        ax.plot(
            col(s, "time_s"),
            col(s, "max_abs_dcl"),
            color=color,
            label=label,
            marker=marker,
            ms=4,
            mfc="white",
        )
    ax.set(xlabel="Time (s)", ylabel=r"Max. $|C_l^{\rm Kokkos}-C_l^{\rm Fortran}|$")
    ax.set_ylim(bottom=-0.06 * ax.get_ylim()[1])
    ax.yaxis.set_major_formatter(ScalarFormatter(useMathText=True))
    ax.ticklabel_format(axis="y", style="sci", scilimits=(0, 0))
    ax.legend()
    save(fig, folder, "wake")

    fig, axes = plt.subplots(1, 5, figsize=(10.7, 3.1), sharey=True)
    fig.subplots_adjust(wspace=0.11, right=0.88)
    diff = fields[selected][..., 2] - fields[0][..., 2]
    limit = max(np.max(abs(diff)), 1e-12)
    norm = LogNorm(vmin=limit * 1.0e-5, vmax=limit, clip=True)
    for k, ax in enumerate(axes):
        iz, iy = np.nonzero(diff[:, :, k])
        im = ax.scatter(
            -1.5 + 0.04 * iz,
            -1.5 + 0.04 * iy,
            c=abs(diff[iz, iy, k]),
            cmap="viridis",
            norm=norm,
            s=11,
            edgecolor="#232323",
            linewidth=0.25,
        )
        ax.set(xlim=(-1.5, 3.5), ylim=(-1.5, 6.5))
        ax.text(
            0.04,
            0.98,
            f"{len(iz)} points",
            ha="left",
            va="top",
            transform=ax.transAxes,
            fontsize=8,
            bbox=dict(boxstyle="round,pad=.16", fc=".15", ec="none", alpha=0.68),
            color="white",
        )
        ax.set_title(f"$x={xs[k]:.1f}$ m", fontsize=10)
        ax.set_xticks([-1, 1, 3])
    axes[0].set_ylabel("Span coordinate $y$ (m)")
    axes[2].set_xlabel("Height relative to wing (m)")
    cax = fig.add_axes([0.905, 0.12, 0.014, 0.746])
    fig.colorbar(
        im, cax=cax, ticks=np.logspace(-13, -8, 6), label=r"$|w_{\rm Kokkos}-w_{\rm Fortran}|$  (m s$^{-1}$)"
    )
    save(fig, folder, "wake_difference")


def lift(report, folder):
    spans, data = read_csv(report / "span.csv"), read_csv(report / "precision.csv")
    best = best_modes(read_csv(report.parent / "perf/summary.csv"))
    fig, axes = plt.subplots(2, 2, figsize=(10.7, 6.5))
    fig.subplots_adjust(wspace=0.32, hspace=0.43)
    xx = np.linspace(-1, 1, 500)
    for j, (name, truth, ylabel) in enumerate(
        [
            ("gamma", GAMMA0 * np.sqrt(1 - xx**2), r"Circulation $\Gamma$ (m$^2$ s$^{-1}$)"),
            ("cl", np.full_like(xx, CL), r"Section lift coefficient $C_l$"),
        ]
    ):
        ax = axes[0, j]
        panel(ax, "ab"[j])
        ax.plot(xx, truth, "k-", label="Lifting line", lw=1.5)
        for mode, marker, color, label in [
            ("pin", "o", BLUE, LABELS[0]),
            (best["driver", "stock"], "x", "red", LABELS[1]),
        ]:
            s = select(spans, "driver", mode)
            ax.plot(
                col(s, "xi"),
                col(s, name),
                marker,
                mfc="none",
                ms=5 if marker == "o" else 4,
                color=color,
                mew=0.95,
                label=label,
            )
        ax.set(xlabel=r"Span coordinate $2y/b-1$", ylabel=ylabel, xlim=(-1.05, 1.05))
        ax.legend(loc="lower center")
    for j, (quantity, ylabel) in enumerate(
        [("wing_rel_err", r"Wing $C_L$ error (%)"), ("gamma_rel_l2", r"Relative $L_2$ error in $\Gamma$ (%)")]
    ):
        ax = axes[1, j]
        panel(ax, "cd"[j])
        circulation = quantity == "gamma_rel_l2"
        for i, (case, label) in enumerate(CASES):
            values = [
                100 * float(select(data, case, best[case, f"timed-p{n}"], f"p{n}")[0][quantity])
                for n in PANELS
            ]
            ax.plot(
                PANELS,
                values,
                marker=["o", "s"][i],
                ls=["-", "--"][i],
                mfc="white",
                ms=7.5 if circulation and case == "driver" else 5,
                color=COLORS[i],
                label="OpenFAST (1 mm core)" if circulation and case == "coupled" else label,
            )
        if circulation:
            # The two low-error curves overlap. Keep the driver's open circles visible.
            control = zero_core_errors(read_csv(report / "sensitivity.csv"), best, PANELS)
            ax.plot(
                PANELS,
                [control[n] for n in PANELS],
                color=GREEN,
                ls=(0, (1.6, 2.4)),
                lw=2,
                marker="+",
                ms=5.4,
                mew=1.5,
                label="OpenFAST (zero core)",
            )
        ax.set(xscale="log", xlabel="Spanwise panels", ylabel=ylabel)
        ax.set_xticks(PANELS, labels=PANELS)
        ax.minorticks_off()
        ax.legend(loc="upper right" if j == 0 else "upper left", fontsize=8.5)
    save(fig, folder, "lifting_line")


def speed(report, folder):
    perf = read_csv(report.parent / "perf/summary.csv")
    samples = read_csv(report.parent / "perf/perf.csv")
    best = best_modes(perf)
    fig, axes = plt.subplots(1, 3, figsize=(12.1, 3.52), gridspec_kw={"width_ratios": [1, 1, 1]})
    fig.subplots_adjust(wspace=0.36)
    ax = axes[0]
    panel(ax, "a", -0.16)
    for i, (label, color) in enumerate(zip(LABELS, COLORS)):
        modes = [best[case, "stock"] if i else "pin" for case, _ in CASES]
        s = [select(perf, case, mode, "stock")[0] for (case, _), mode in zip(CASES, modes)]
        x = np.arange(2) + (i - 0.5) * 0.32
        med = col(s, "median_ms")
        ax.bar(x, med, width=0.30, color=color, label=label, zorder=2)
        for k, (case, _) in enumerate(CASES):
            trials = 1000 * col(select(samples, case, modes[k], "stock"), "wall_s")
            ax.scatter(
                x[k] + np.linspace(-0.075, 0.075, len(trials)), trials, s=4, c="k", alpha=0.23, zorder=3
            )
        ax.errorbar(
            x,
            med,
            yerr=[med - col(s, "q25_ms"), col(s, "q75_ms") - med],
            fmt="none",
            ecolor="black",
            elinewidth=0.9,
            capsize=3,
            zorder=4,
        )
    ax.set_xticks([0, 1], labels=["AeroDyn", "OpenFAST"])
    ax.set(ylabel="Wall time per run (ms)", xlabel="Original 40-node cases")
    ax.set_ylim(0, ax.get_ylim()[1] * 1.3)
    ax.legend(loc="upper left", ncol=1)
    for j, (case, title) in enumerate(CASES):
        ax = axes[j + 1]
        panel(ax, "bc"[j], -0.15)
        for i, (label, color, mark) in enumerate(zip(LABELS, COLORS, ["o", "s"])):
            rows = [
                select(perf, case, best[case, f"timed-p{n}"] if i else "pin", f"timed-p{n}")[0]
                for n in PANELS
            ]
            y = col(rows, "median_ms")
            ax.plot(PANELS, y, marker=mark, color=color, ms=4, mfc="white", label=label)
            ax.fill_between(PANELS, col(rows, "q25_ms"), col(rows, "q75_ms"), color=color, alpha=0.18)
        ax.set(xscale="log", ylabel="Wall time per run (ms)", xlabel="Spanwise panels")
        ax.set_ylim(bottom=0)
        ax.set_xticks(PANELS, labels=PANELS)
        ax.minorticks_off()
        ax.text(
            0.035,
            0.95,
            title,
            va="top",
            ha="left",
            color="white",
            transform=ax.transAxes,
            bbox=dict(boxstyle="round,pad=.22", fc=".2", alpha=0.76, ec="none"),
        )
    save(fig, folder, "cost")


def render(raw, out):
    """Rebuild the tables and all four figures from recorded runs, without a solver."""
    home = out / "elliptical-wing"
    pdf = out / "benchmark_elliptical_wing.pdf"
    if pdf.exists() or home.exists():
        raise FileExistsError(f"Use a fresh output directory: {out}")
    analyze(raw, home)
    report = home / "report"
    folder = report / "figures"
    folder.mkdir()
    wake(raw, report, folder)
    lift(report, folder)
    speed(report, folder)
    # The two migrations predate this experiment. Their token counts are fixed.
    usage = Path(__file__).resolve().parent / "report/migration_tokens.json"
    shutil.copyfile(usage, report / usage.name)
    make(home, pdf)
    print(f"Report: {pdf}")
    return home


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("raw", type=Path)
    p.add_argument(
        "--out", type=Path, required=True, help="Destination for the benchmark folder and sibling PDF"
    )
    args = p.parse_args()
    render(args.raw, args.out)

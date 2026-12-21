#!/usr/bin/env python3
"""Figures and summary tables for the final presentation, from the benchmark runs of 2026-12-21.

    python make_figures.py [--build DIR] [--only speed,cpu,precision,load,anim]

Inputs (run directories written by ../h100.sbatch and ../cpu_timing.sbatch, under --build):
  bench-h100/run-3027958  H100 node, 8 host threads; original = OpenMP build (speed figure)
  bench-cpu/run-3027959   med node; original = OpenMP build; port CPU (speed figure, CPU)
  bench-cpu/run-3019011   med node; original = OpenMP-off build; port CPU (more port trials, anim frames)
  bench-h100/run-3019010  H100 node; original = OpenMP-off build, the byte-for-byte reference
                          (precision, blade-load figure, GPU wake frames)
Outputs: figures/*.png|pdf|gif and data/*.csv next to this script.
"""
import argparse, collections, glob, json, os, re, statistics as st
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.colors import LinearSegmentedColormap

HERE = os.path.dirname(os.path.abspath(__file__))
FIG, DATA = os.path.join(HERE, "figures"), os.path.join(HERE, "data")
# Reference palette (dataviz skill, light mode): text inks, categorical slots 1-3, blue ramp.
INK, INK2, GRID = "#191919", "#666666", "#e6e6e6"
BLUE, ORANGE, AQUA = "#257de0", "#f47230", "#00b894"
RAMP = ["#cce3fd", "#9dc8f7", "#6aabf1", "#338ced", "#2370cd", "#1757ac", "#0e3d7e"]
ORDINAL4 = ["#84b9f3", "#338ced", "#1b64be", "#0e3d7e"]           # steps 250/400/550/700
CASES = ["bar-45", "bar-90", "bar-135", "bar-180"]
SEGMENTS = {"bar-45": 6432, "bar-90": 12687, "bar-135": 18942, "bar-180": 25197}
HUB_RADIUS = 3.0   # HubRad(1) in the BAR driver deck

plt.rcParams.update({
    "font.size": 11, "axes.edgecolor": INK2, "axes.labelcolor": INK, "xtick.color": INK2,
    "ytick.color": INK2, "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8,
    "axes.spines.top": False, "axes.spines.right": False, "text.color": INK,
    "axes.titleweight": "bold", "axes.titlesize": 12, "legend.frameon": False,
    "savefig.dpi": 200, "figure.dpi": 100})


def save(fig, name, pdf=True):
    os.makedirs(FIG, exist_ok=True)
    fig.savefig(os.path.join(FIG, name + ".png"), bbox_inches="tight", facecolor="white")
    if pdf:
        fig.savefig(os.path.join(FIG, name + ".pdf"), bbox_inches="tight", facecolor="white")
    plt.close(fig)
    print("wrote", os.path.join("figures", name + ".png"))


def write_csv(name, header, rows):
    os.makedirs(DATA, exist_ok=True)
    with open(os.path.join(DATA, name), "w") as f:
        f.write(",".join(header) + "\n")
        for r in rows:
            f.write(",".join(str(x) for x in r) + "\n")
    print("wrote", os.path.join("data", name))


def walls(run_dirs):
    """{(case, label): [wall_s, ...]} over every b3 pass of the given runs (profile runs excluded)."""
    g = collections.defaultdict(list)
    for d in run_dirs:
        for f in glob.glob(os.path.join(d, "b3*", "runs", "*", "*", "run.json")):
            r = json.load(open(f))
            if not r.get("profile"):
                g[(r["case"], r["label"])].append(r["wall_s"])
    return g


def node_line(run_dir):
    p = os.path.join(run_dir, "node.txt")
    if not os.path.exists(p):
        return ""
    m = re.search(r"cpu '([^']+)'.*gpu '([^']+)'", open(p).read())
    return f"{m.group(1)} + {m.group(2)}" if m else ""


def label_end(ax, x, y, text, color, dy=0.0):
    ax.annotate(text, (x, y), xytext=(8, dy), textcoords="offset points", va="center",
                color=INK, fontsize=10, annotation_clip=False)


# ---------------------------------------------------------------- speed, H100 node
def fig_speed(build):
    run = os.path.join(build, "bench-h100", "run-3027958")
    g = walls([run])
    series = [("pin-omp1", "Original, 1 thread", INK2, "--"),
              ("pin-omp8", "Original, 8 threads", INK2, "-"),
              ("port-fast-omp8", "Kokkos CPU, 8 threads", BLUE, "-"),
              ("port-fast-h100", "Kokkos H100", ORANGE, "-")]
    x = [SEGMENTS[c] for c in CASES]
    rows = []
    fig, (a, b) = plt.subplots(1, 2, figsize=(12, 4.6), gridspec_kw={"width_ratios": [1.25, 1]})
    for lab, name, col, ls in series:
        med = [st.median(g[(c, lab)]) for c in CASES]
        lo = [min(g[(c, lab)]) for c in CASES]
        hi = [max(g[(c, lab)]) for c in CASES]
        a.plot(x, med, ls, color=col, lw=2, marker="o", ms=8, mec="white", mew=2, zorder=3)
        if any(len(g[(c, lab)]) > 1 for c in CASES):
            a.fill_between(x, lo, hi, color=col, alpha=0.15, lw=0)
        label_end(a, x[-1], med[-1], name, col)
        rows += [(c, lab, len(g[(c, lab)]), round(m, 3), round(l, 3), round(h, 3))
                 for c, m, l, h in zip(CASES, med, lo, hi)]
    a.set_yscale("log")
    a.set_xticks(x, [f"{s/1000:.1f}k" for s in x])
    a.set_xlabel("Vortex-wake segments")
    a.set_ylabel("Wall time per run (s)")
    a.set_title("(a) Run time grows with the wake")
    a.set_xlim(x[0] - 1500, x[-1] + 9500)

    base = {c: st.median(g[(c, "pin-omp8")]) for c in CASES}
    w = 0.38
    idx = np.arange(len(CASES))
    for k, (lab, name, col) in enumerate([("port-fast-omp8", "Kokkos CPU, 8 threads", BLUE),
                                          ("port-fast-h100", "Kokkos H100", ORANGE)]):
        sp = [base[c] / st.median(g[(c, lab)]) for c in CASES]
        bars = b.bar(idx + (k - 0.5) * w, sp, w - 0.04, color=col, label=name, zorder=3)
        b.annotate(f"{sp[-1]:.1f}×", (idx[-1] + (k - 0.5) * w, sp[-1]), xytext=(0, 4),
                   textcoords="offset points", ha="center", fontsize=10, fontweight="bold")
        rows += [(c, lab + "_speedup_vs_pin-omp8", "", round(s, 2), "", "") for c, s in zip(CASES, sp)]
    b.axhline(1, color=INK2, lw=1, ls=":")
    b.set_xticks(idx, CASES)
    b.set_xlabel("BAR case (longer wake →)")
    b.set_ylabel("Speed-up over the original, 8 threads")
    b.set_title("(b) Kokkos speed-up, same node")
    b.legend(loc="upper left")
    fig.suptitle("BAR rotor with OLAF free vortex wake · one H100 node", x=0.01, ha="left",
                 fontsize=14, fontweight="bold")
    fig.text(0.01, -0.03, node_line(run) + " · Kokkos H100: median of 3 runs (band: min–max); "
             "others: 1 run · fast mode", fontsize=8.5, color=INK2)
    save(fig, "speed_h100")
    write_csv("speed_h100.csv", ["case", "label", "n", "median_s", "min_s", "max_s"], rows)


# ---------------------------------------------------------------- speed, CPU node
def fig_speed_cpu(build):
    new = os.path.join(build, "bench-cpu", "run-3027959")
    old = os.path.join(build, "bench-cpu", "run-3019011")
    gn, go = walls([new]), walls([old])
    g = collections.defaultdict(list)
    for k, v in gn.items():
        g[k] += v
    for k, v in go.items():          # same port tree in both runs: pool the port trials
        if k[1].startswith("port-"):
            g[k] += v
    series = [("pin-omp1", "Original, 1 thread", INK2, "--"),
              ("pin-omp8", "Original, 8 threads", INK2, "-"),
              ("port-fast-omp1", "Kokkos CPU, 1 thread", AQUA, "-"),
              ("port-fast-omp8", "Kokkos CPU, 8 threads", BLUE, "-")]
    x = [SEGMENTS[c] for c in CASES]
    rows = []
    fig, a = plt.subplots(figsize=(7.5, 4.6))
    nudge = {"pin-omp8": 7, "port-fast-omp1": -7}
    for lab, name, col, ls in series:
        med = [st.median(g[(c, lab)]) for c in CASES]
        a.plot(x, med, ls, color=col, lw=2, marker="o", ms=8, mec="white", mew=2, zorder=3)
        a.fill_between(x, [min(g[(c, lab)]) for c in CASES], [max(g[(c, lab)]) for c in CASES],
                       color=col, alpha=0.15, lw=0)
        label_end(a, x[-1], med[-1], name, col, nudge.get(lab, 0))
        rows += [(c, lab, len(g[(c, lab)]), round(m, 3)) for c, m in zip(CASES, med)]
    a.set_yscale("log")
    a.set_xticks(x, [f"{s/1000:.1f}k" for s in x])
    a.set_xlim(x[0] - 1500, x[-1] + 10500)
    a.set_xlabel("Vortex-wake segments")
    a.set_ylabel("Wall time per run (s)")
    sp8 = st.median(g[("bar-180", "pin-omp8")]) / st.median(g[("bar-180", "port-fast-omp8")])
    sp1 = st.median(g[("bar-180", "pin-omp1")]) / st.median(g[("bar-180", "port-fast-omp8")])
    a.set_title(f"BAR on one CPU node: Kokkos {sp8:.1f}× faster than the original at 8 threads",
                loc="left")
    fig.text(0.01, -0.03, "med node: Intel Xeon Gold 6448Y", fontsize=8.5, color=INK2)
    fig.text(0.01, -0.07, "medians; band: min–max (original 3 runs, Kokkos 6 runs) · fast mode",
             fontsize=8.5, color=INK2)
    save(fig, "speed_cpu")
    write_csv("speed_cpu.csv", ["case", "label", "n", "median_s"], rows)
    print(f"  CPU bar-180: {sp8:.1f}x vs original 8t, {sp1:.1f}x vs original 1t")


# ---------------------------------------------------------------- precision
def read_out(path):
    with open(path) as f:
        lines = f.read().splitlines()
    i = next(k for k, l in enumerate(lines) if l.split()[:1] == ["Time"])
    names = lines[i].split()
    rows = [l.split() for l in lines[i + 2:] if l.strip()]
    return names, np.array(rows, dtype=float)


def drift(ref, new):
    """Per time row: max over channels of |new - ref| / max_t |ref| (channels with ref == 0 skipped)."""
    scale = np.abs(ref).max(axis=0)
    ok = scale > 0
    d = np.abs(new[:, ok] - ref[:, ok]) / scale[ok]
    return d.max(axis=1), d.max(axis=0)


def fig_precision(build):
    run = os.path.join(build, "bench-h100", "run-3019010", "b3-1", "runs")
    comps = [("port-strict-omp1", "Kokkos CPU, strict", INK2),
             ("port-fast-omp1", "Kokkos CPU, fast", BLUE),
             ("port-strict-h100", "Kokkos H100, strict", AQUA),
             ("port-fast-h100", "Kokkos H100, fast", ORANGE)]
    rows = []
    fig, a = plt.subplots(figsize=(8.5, 4.6))
    for lab, name, col in comps:
        n_ch = n_eq = n_files = n_files_eq = 0
        worst = 0.0
        for ref_path in sorted(glob.glob(os.path.join(run, "pin-omp1", "*", "*.out"))):
            new_path = ref_path.replace("/pin-omp1/", f"/{lab}/")
            if not os.path.exists(new_path):
                continue
            names, ref = read_out(ref_path)
            _, new = read_out(new_path)
            per_t, per_ch = drift(ref[:, 1:], new[:, 1:])
            n_files += 1
            n_files_eq += int(np.array_equal(ref, new))
            n_ch += ref.shape[1] - 1
            n_eq += int(np.sum(np.all(ref[:, 1:] == new[:, 1:], axis=0)))
            worst = max(worst, float(per_ch.max()))
            if "/bar-180/" in ref_path and per_t.max() > 0:
                t = ref[:, 0]
                m = per_t > 0
                a.plot(t[m], per_t[m], color=col, lw=2, zorder=3)
                nud = {"port-fast-h100": 7, "port-fast-omp1": -7}.get(lab, 0)
                label_end(a, t[-1], per_t[-1] if per_t[-1] > 0 else per_t[m][-1], name, col, nud)
        rows.append((lab, n_files, n_files_eq, n_ch, n_eq, f"{worst:.3e}"))
    a.set_yscale("log")
    a.axhline(1e-2, color=INK2, lw=1, ls=":")
    a.annotate("OpenFAST's own regression tolerance (1e-2)", (0.3, 1e-2), xytext=(0, 5),
               textcoords="offset points", fontsize=9, color=INK2)
    a.set_ylim(1e-17, 1)
    a.set_xlim(0, 24)
    a.set_xlabel("Simulated time (s)")
    a.set_ylabel("Largest difference vs original\n(fraction of channel peak)")
    a.set_title("BAR, 25k wake segments: Kokkos vs the original over the run", loc="left")
    strict = next(r for r in rows if r[0] == "port-strict-omp1")
    a.text(0.3, 3e-17, f"Kokkos CPU strict: identical to the original in every channel and step "
           f"({strict[4]}/{strict[3]} channels, {strict[2]}/{strict[1]} files)", fontsize=9.5,
           color=INK)
    fig.text(0.01, -0.03, "Largest of all 542 AeroDyn output channels at each step; original = OpenFAST "
             "12fa3fc (OpenMP off), same H100 node", fontsize=8.5, color=INK2)
    save(fig, "precision_drift")
    write_csv("precision.csv", ["label", "files", "files_identical", "channels",
                                "channels_identical", "max_rel_diff"], rows)
    for r in rows:
        print("  ", r)


# ---------------------------------------------------------------- blade-load centroid (Fig. 3c style)
def blade_r():
    import io
    path = glob.glob(os.path.join(BUILD, "bench-h100", "run-3019010", "b3-1", "input",
                                  "BAR_Baseline", "*AeroDyn_blade.dat"))[0]
    lines = open(path).read().splitlines()
    n = int(lines[3].split()[0])
    span = np.array([float(l.split()[0]) for l in lines[6:6 + n]])
    return HUB_RADIUS + span


def fig_load(build):
    """Fig. 3(c) style: original and Kokkos side by side, one line per blade station."""
    run = os.path.join(build, "bench-h100", "run-3019010", "b3-1", "runs")
    r = blade_r()
    R = r[-1]
    stations = [int(np.argmin(np.abs(r / R - q))) + 1 for q in (0.3, 0.5, 0.7, 0.9)]
    panels = [("pin-omp1", "Original (Fortran)"), ("port-fast-h100", "Kokkos on H100 (fast mode)")]
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.4), sharey=True)
    rows, curves = [], {}
    for ax, (lab, title) in zip(axes, panels):
        names, d = read_out(os.path.join(run, lab, "bar-180", "ad_driver.out"))
        t = d[:, 0]
        for node, col in zip(stations, ORDINAL4):
            g = d[:, names.index(f"AB1N{node:03d}Gam")]
            ax.plot(t, g, color=col, lw=2, label=f"r/R = {r[node-1]/R:.2f}")
            curves[(lab, node)] = g
        ax.set_title(title)
        ax.set_xlabel("Time (s)")
        ax.set_xlim(0, 24)
    for node in stations:
        a, b = curves[("pin-omp1", node)], curves[("port-fast-h100", node)]
        rows.append((node, round(float(r[node-1] / R), 3), f"{np.abs(a - b).max() / np.abs(a).max():.2e}"))
    worst = max(float(x[2]) for x in rows)
    axes[0].set_ylabel("Blade circulation Γ (m²/s)")
    axes[1].legend(loc="upper left", bbox_to_anchor=(1.01, 1), fontsize=9, title="Blade station", title_fontsize=9)
    fig.suptitle("Blade circulation as the free vortex wake develops: original vs Kokkos", x=0.01,
                 ha="left", fontsize=14, fontweight="bold")
    fig.text(0.01, -0.03, f"BAR rotor, 25k wake segments, blade 1 · largest difference between the "
             f"panels: {worst:.1e} of the peak", fontsize=8.5, color=INK2)
    save(fig, "blade_circulation")
    write_csv("blade_circulation.csv", ["node", "r_over_R", "max_rel_diff"], rows)


# ---------------------------------------------------------------- wake animation
def read_vtk(path):
    import vtk
    from vtk.util.numpy_support import vtk_to_numpy
    rd = vtk.vtkPolyDataReader()
    rd.SetFileName(path)
    rd.Update()
    pd = rd.GetOutput()
    pts = vtk_to_numpy(pd.GetPoints().GetData())
    conn = vtk_to_numpy(pd.GetLines().GetData()).reshape(-1, 3)[:, 1:]
    gam = vtk_to_numpy(pd.GetCellData().GetArray("Gamma"))
    return pts, conn, gam


def fig_anim(build, stride=2):
    from matplotlib.animation import FuncAnimation, PillowWriter
    srcs = [(os.path.join(build, "bench-cpu", "run-3019011", "anim", "pin"), "Original (Fortran, CPU)"),
            (os.path.join(build, "bench-h100", "run-3019010", "anim", "cuda-strict"), "Kokkos on H100")]
    frames = [sorted(glob.glob(os.path.join(d, "vtk_fvw", "*AllSeg*.vtk"))) for d, _ in srcs]
    n = min(len(f) for f in frames)
    idx = list(range(0, n, stride))
    p_last, _, g_last = read_vtk(frames[0][n - 1])
    gmax = np.percentile(np.abs(g_last), 99)
    cmap = LinearSegmentedColormap.from_list("blue", RAMP[1:])
    xlo, xhi = p_last[:, 0].min() - 5, p_last[:, 0].max() + 5
    zlo, zhi = p_last[:, 2].min() - 5, p_last[:, 2].max() + 5
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.6), sharey=True)
    lcs, diffs = [], []
    for ax, (_, title) in zip(axes, srcs):
        lc = LineCollection([], linewidths=0.6, cmap=cmap)
        lc.set_clim(0, gmax)
        ax.add_collection(lc)
        lcs.append(lc)
        ax.set_xlim(xlo, xhi); ax.set_ylim(zlo, zhi); ax.set_aspect("equal")
        ax.set_title(title); ax.set_xlabel("Downwind distance x (m)"); ax.grid(False)
    axes[0].set_ylabel("Height z (m)")
    clock = fig.text(0.01, 0.95, "", fontsize=12, fontweight="bold")
    fig.subplots_adjust(bottom=0.17, top=0.86)
    note = fig.text(0.01, 0.015, "", fontsize=9, color=INK2)
    cb = fig.colorbar(lcs[1], ax=axes, shrink=0.8, pad=0.01)
    cb.set_label("|Circulation| (m²/s)")

    def update(k):
        i = idx[k]
        data = [read_vtk(f[i]) for f in frames]
        for lc, (p, c, gm) in zip(lcs, data):
            lc.set_segments(np.stack([p[c[:, 0]][:, [0, 2]], p[c[:, 1]][:, [0, 2]]], axis=1))
            lc.set_array(np.abs(gm))
        (p0, _, _), (p1, _, _) = data
        dmax = float(np.abs(p0 - p1).max()) if p0.shape == p1.shape else float("nan")
        if not diffs or diffs[-1][0] != i:  # FuncAnimation calls frame 0 twice
            diffs.append((i, len(data[0][1]), dmax))
        clock.set_text(f"BAR rotor, OLAF free vortex wake · t = {i * 0.1:4.1f} s · "
                       f"{len(data[0][1]):,} segments")
        same = "identical in all 8 digits OLAF writes" if dmax == 0 else f"differ by at most {dmax:.1e} m"
        note.set_text(f"Wake points, Kokkos H100 vs original: {same} (VTK output, every frame)")
        return lcs

    anim = FuncAnimation(fig, update, frames=len(idx), blit=False)
    os.makedirs(FIG, exist_ok=True)
    out = os.path.join(FIG, "wake_bar180.gif")
    anim.save(out, writer=PillowWriter(fps=12), dpi=90)
    plt.close(fig)
    print("wrote", os.path.relpath(out, HERE), f"({len(idx)} frames)")
    write_csv("wake_frames.csv", ["step", "segments", "max_point_diff_m"], diffs)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/build")
    ap.add_argument("--only", default="speed,cpu,precision,load,anim")
    a = ap.parse_args()
    BUILD = a.build
    jobs = {"speed": fig_speed, "cpu": fig_speed_cpu, "precision": fig_precision,
            "load": fig_load, "anim": fig_anim}
    for k in a.only.split(","):
        jobs[k](a.build)

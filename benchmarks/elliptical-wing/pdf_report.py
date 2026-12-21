"""Typeset the benchmark note from the measured tables and original plots."""

import json

import numpy as np
from reportlab.lib.colors import HexColor
from reportlab.lib.utils import ImageReader, simpleSplit
from reportlab.pdfgen.canvas import Canvas

from run import read_csv
from selection import best_modes, zero_core_errors

W, H, L = 612, 792, 44
R = W - L
INK = "#152335"
MUTED = "#455668"
BLUE = "#175876"


def tip_metrics(spans, best, n, span):
    """Tip panel width in mm and share of squared error at nodes within 1% of either tip."""
    rows = [
        r
        for r in spans
        if (r["case"], r["grid"], r["mode"]) == ("coupled", f"p{n}", best["coupled", f"timed-p{n}"])
    ]
    xi = np.array([float(r["xi"]) for r in rows])
    if len(rows) != n + 1 or not np.all(np.diff(xi) > 0):
        raise ValueError(f"Invalid OpenFAST span coordinates for {n} panels")
    delta = np.array([float(r["gamma"]) - float(r["gamma_analytic"]) for r in rows])
    # Split each trapezoid between its two nodes, as in analyze.span_stats.
    dx = np.diff(xi)
    squared = delta**2 * (np.r_[0, dx] + np.r_[dx, 0]) / 2
    return 1000 * span * dx[0] / 2, 100 * squared[np.abs(xi) >= 0.98].sum() / squared.sum()


def make(home, pdf):
    folder = home / "report"
    usage = json.loads((folder / "migration_tokens.json").read_text())["modules"]
    theory = json.loads((home / "reference/theory.json").read_text())

    def read(name):
        return read_csv(folder / (name + ".csv"))

    def lookup(name, mode, grid="precision", case="driver"):
        return next(r for r in tables[name] if (r["case"], r["mode"], r["grid"]) == (case, mode, grid))

    tables = {"precision": read("precision"), "performance": read_csv(home / "perf/summary.csv")}
    best = best_modes(tables["performance"])
    c = Canvas(str(pdf), pagesize=(W, H))
    c.setTitle("Elliptical Wing | AeroDyn and OpenFAST")
    c.setAuthor("OpenFAST-kokkos benchmark 01")

    def label(x, y, s, size=10, font="Helvetica", color=INK, right=False):
        c.setFont(font, size)
        c.setFillColor(HexColor(color))
        (c.drawRightString if right else c.drawString)(x, H - y, s)

    def line(y, color="#C8D1DB"):
        c.setStrokeColor(HexColor(color))
        c.setLineWidth(0.55)
        c.line(L, H - y, R, H - y)

    def page(n, title):
        label(L, 31, "Elliptical Wing", 10, "Helvetica-Bold", BLUE)
        line(40)
        label(L, 76, title, 25, "Times-Bold")
        line(750)
        label(R, 767, f"{n}   /   3", 8, "Helvetica-Bold", BLUE, True)

    def paragraph(y, s, size=11, leading=14, font="Times-Roman", color=INK):
        for t in simpleSplit(s, font, size, R - L):
            label(L, y, t, size, font, color)
            y += leading
        return y

    def table(y, cols, heads, rows):
        line(y, BLUE)
        for i, row in enumerate([heads] + rows):
            for k, (pos, val) in enumerate(zip(cols, row)):
                label(
                    pos,
                    y + 14,
                    val,
                    8.7,
                    "Helvetica-Bold" if i == 0 else "Helvetica",
                    BLUE if i == 0 else INK,
                    k > 0,
                )
            y += 21
            line(y)
        return y

    def plot(name, y, width):
        src = ImageReader(str(folder / "figures" / (name + ".png")))
        w, h = src.getSize()
        height = h * width / w
        c.drawImage(src, (W - width) / 2, H - y - height, width, height)
        return y + height

    cases = [("driver", "AeroDyn"), ("coupled", "OpenFAST")]
    ds = [lookup("precision", best[k, "stock"], case=k) for k, _ in cases]
    page(1, "Lift and circulation in a prescribed wake")
    paragraph(
        101,
        "Fortran and Kokkos agree on whole-wing lift to eight decimal places in both cases. The predicted lift is about 0.22% below the ideal lifting-line solution.",
        12,
        15,
    )
    rows = []
    for (key, title), v in zip(cases, ds):
        r = lookup("precision", "pin", case=key)
        rows.append(
            [
                title,
                f"{float(r['wing_cl']):.8f}",
                f"{float(v['wing_cl']):.8f}",
                f"{100*float(v['wing_rel_err']):.4f}%",
                f"{float(v['max_abs_dcl']):.2e}",
                f"{float(v['max_abs_dgamma']):.2e}",
            ]
        )
    table(
        145,
        [L, 192, 278, 370, 464, R],
        ["Stock case", "Fortran CL", "Kokkos CL", "Theory error", "Max |delta Cl|", "Max |delta G|"],
        rows,
    )
    paragraph(
        226,
        f"CL is the whole-wing lift coefficient from the projected hub force at the last output. Theory gives {theory['cl']:.8f}. The last two columns compare Kokkos with Fortran over every node and time, for section lift Cl and circulation G in m²/s.",
        10.3,
        12.5,
    )
    end = plot("lifting_line", 253, 485)
    paragraph(
        end + 15,
        "Figure 1.  Panels (a) and (b) compare Fortran and Kokkos at the 40 original AeroDyn stations. Panels (c) and (d) show Kokkos errors in whole-wing lift and spanwise circulation relative to lifting-line theory.",
        10.8,
        13.5,
    )
    spans = read("span")
    width40, _ = tip_metrics(spans, best, 40, theory["span"])
    width80, share80 = tip_metrics(spans, best, 80, theory["span"])
    original = {
        n: 100
        * float(lookup("precision", best["coupled", f"timed-p{n}"], f"p{n}", "coupled")["gamma_rel_l2"])
        for n in (40, 80)
    }
    control = zero_core_errors(read("sensitivity"), best, (80,))
    label(L, 614, "Why the OpenFAST error rises in (d)", 13, "Times-Bold")
    paragraph(
        631,
        f"From 40 to 80 panels, the tip panel narrows from {width40:.2f} to {width80:.2f} mm. The fixed 1 mm wing and wake cores smooth the induced "
        f"velocity over a larger fraction of each tip panel. Fortran and Kokkos show the same rise from {original[40]:.4f}% to {original[80]:.4f}% (orange). "
        f"At 80 panels, nodes in the outer 1% of the span at each end account for {share80:.1f}% of the squared error. Setting both radii to "
        f"zero cuts the error to {control[80]:.4f}%. This control (green crosses) nearly overlaps the AeroDyn curve (blue circles).",
        10.6,
        12.8,
    )
    label(L, 688, "How to read the two lift measures", 13, "Times-Bold")
    paragraph(
        704,
        f"The 5 m wing has a 1 m centre chord, an aspect ratio of {theory['aspect_ratio']:.4f} and an incidence of {theory['alpha_deg']:.4f} degrees. "
        f"Prandtl's theory gives CL = 2 pi alpha / (1 + 2 / AR) and a peak circulation of {theory['peak_gamma']:.6f} m²/s. "
        f"Weighting section Cl by chord gives {float(ds[0]['final_cl_weighted']):.6f} for AeroDyn, {100*float(ds[0]['cl_rel_err']):.4f}% from theory. "
        "The table and (c) use projected lift divided by dynamic pressure and wing area. The narrow tips contribute little to total lift, whose error keeps falling as the mesh is refined.",
        10.5,
        12.5,
    )
    c.showPage()

    page(2, "Velocity across the wake")
    paragraph(
        101,
        "The sections below sample the same instant, 900 s, at five downstream locations. Each panel spans 8 m along the wing vertically and 5 m in height horizontally. The original case holds the wake fixed against roll-up.",
        11.5,
        14.5,
    )
    end = plot("wake", 133, 485)
    paragraph(
        end + 19,
        "Figure 2.  The top and bottom rows use the same velocity scale, clipped at ±0.08 m/s to resolve the tip structure. The right panels show the startup transient and the largest difference in section lift between Kokkos and Fortran at each time.",
        10.8,
        13.5,
    )
    end = plot("wake_difference", end + 55, 457)
    vk = [r for r in read("vtk") if r["mode"] == best["driver", "stock"]]
    paragraph(
        end + 20,
        f"Figure 3.  Markers identify all {sum(int(r['changed_w']) for r in vk):,} points with different vertical velocities among {sum(int(r['points']) for r in vk):,} grid samples, at VTK export precision. The maximum vertical difference is {max(float(r['max_abs_vertical']) for r in vk):.1e} m/s. Blank locations agree at that precision.",
        10.8,
        13.5,
    )
    label(L, 676, "Output precision matters", 14, "Times-Bold")
    paragraph(
        696,
        "AeroDyn’s packed binary format can hide small differences. We used 17-digit text for AeroDyn and uncompressed binary output for OpenFAST, whose text writer rounds values to single precision.",
        11,
        14,
    )
    c.showPage()

    page(3, "Run time and mesh refinement")

    def timed(case, grid):
        return lookup("performance", best[case, grid], grid, case)

    def speed(case, n):
        return float(timed(case, f"timed-p{n}")["speedup"])

    paragraph(
        101,
        f"At 160 panels, Kokkos cuts median run time by {100*(1-1/speed('driver',160)):.1f}% in AeroDyn and {100*(1-1/speed('coupled',160)):.1f}% in OpenFAST. The original 40-node cases show smaller gains.",
        12,
        15,
    )
    rows = []
    for g in ["stock", "timed-p160"]:
        for k, title in cases:
            ref = lookup("performance", "pin", g, k)
            port = timed(k, g)
            rows.append(
                [
                    title + ("  /  original" if g == "stock" else "  /  160 panels"),
                    f"{float(ref['median_ms']):.2f}",
                    f"{float(port['median_ms']):.2f}",
                    f"{float(port['speedup']):.3f}×",
                    ref["trials"],
                ]
            )
    table(141, [L, 268, 374, 468, R], ["Case", "Fortran (ms)", "Kokkos (ms)", "Speedup", "Trials each"], rows)
    end = plot("cost", 259, 524)
    paragraph(
        end + 16,
        "Figure 4.  Bars and lines show median wall time, including startup and file output. Each Kokkos result uses the configuration with the lower median for that case and grid. Whiskers and bands show the interquartile range.",
        10.6,
        13,
    )
    label(L, 502, "How panel count affects speedup", 14, "Times-Bold")
    paragraph(
        521,
        f"As the mesh grows from 20 to 160 panels, the measured CPU speedup rises from {speed('driver',20):.2f}× to {speed('driver',160):.2f}× in AeroDyn and from {speed('coupled',20):.2f}× to {speed('coupled',160):.2f}× in OpenFAST. With more panels, a GPU can spread launch overhead across more calculations. This could make GPU acceleration more effective on larger meshes.",
        11,
        14,
    )
    paragraph(
        570,
        "At 160 panels, the solver reached its 200-iteration limit with the original relaxation factor of 0.1. Both implementations used 0.05 for the mesh study and retained 0.1 for the original cases.",
        10.7,
        13,
    )
    label(L, 612, "Token usage for the two code migrations", 14, "Times-Bold")
    keys = ["uncached_input_tokens", "cached_input_tokens", "output_tokens", "total_tokens"]
    rows = [[name, *[f"{v[key]:,}" for key in keys]] for name, v in usage.items()]
    table(
        624,
        [L, 274, 377, 459, R],
        ["Migration task", "New input", "Cached input", "Output", "Total tokens"],
        rows,
    )
    new_totals = [v["uncached_input_tokens"] + v["output_tokens"] for v in usage.values()]
    paragraph(
        705,
        f"Totals include repeated reads of cached context. Excluding cache reads, AeroAcoustics used {new_totals[0]:,} tokens and AeroDyn setup and linearization used {new_totals[1]:,}. Counts cover the migration sessions and their validation steps. Separate planning, later joint optimization and this benchmark are excluded.",
        10.7,
        13.5,
    )
    c.showPage()
    c.save()

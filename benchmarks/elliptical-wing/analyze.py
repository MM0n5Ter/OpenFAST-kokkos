#!/usr/bin/env python3
"""Audit outputs and calculate equivalence, lifting-line errors and timing statistics."""
import argparse
import json
import re
import shutil
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np

from prepare import BLADE, CASES, PANELS, RTEST, UPSTREAM
from run import LABELS, MODES, read_csv, sha, write_csv

sys.path.insert(0, str(UPSTREAM / "reg_tests/lib"))
from fast_io import load_binary_output  # noqa: E402

SPAN = 5.0
AREA = np.pi * SPAN / 4
AR = SPAN**2 / AREA
U = np.hypot(1.0, 0.1)
ALPHA = np.arctan2(0.1, 1.0)
CL = 2 * np.pi * ALPHA / (1 + 2 / AR)
GAMMA0 = 0.5 * U * CL
GEOMETRIES = ["precision", *[f"p{n}" for n in PANELS], "diagnostic"]


def output(directory, binary=False):
    files = list(directory.glob("*.outb" if binary else "*.out"))
    if len(files) != 1:
        raise ValueError(f"Expected one output at {directory}")
    f = files[0]
    if binary:
        data, info, _ = load_binary_output(str(f))
        labels = [str(v).strip() for v in info["attribute_names"]]
        units = [str(v).strip() for v in info["attribute_units"]]
    else:
        lines = f.read_text().splitlines()
        labels, units = lines[6].split(), lines[7].split()
        data = np.loadtxt(lines[8:], ndmin=2)
    if (
        len(labels) != data.shape[1]
        or len(units) != len(labels)
        or not np.isfinite(data).all()
        or data.shape[0] < 2
        or labels[0] != "Time"
        or not np.all(np.diff(data[:, 0]) > 0)
    ):
        raise ValueError(f"Incomplete/non-finite trajectory in {f}")
    return (labels, units), data


def compare(reference, result):
    (names, units), a = reference
    schema, b = result
    if schema != (names, units) or a.shape != b.shape or not np.array_equal(a[:, 0], b[:, 0]):
        raise ValueError("Mismatched time, columns, units or shape")
    d = np.abs(b - a)
    scale = np.max(np.abs(a), axis=0)
    relative = np.divide(d, scale, out=np.zeros_like(d), where=scale != 0)
    relative[:, scale == 0] = np.where(d[:, scale == 0] == 0, 0, np.inf)
    sd = np.std(a, axis=0)
    sd[np.ptp(a, axis=0) == 0] = 0.0
    rmse = np.sqrt(np.mean(d**2, axis=0))
    vrmse = np.divide(rmse, sd, out=np.full_like(sd, np.nan), where=sd > 0)
    vrmse[rmse == 0] = 0.0
    metrics = [
        dict(
            channel=n,
            unit=units[i],
            identical=int(not d[:, i].any()),
            max_abs=d[:, i].max(),
            max_rel=relative[:, i].max(),
            rmse=rmse[i],
            vrmse=vrmse[i] if np.isfinite(vrmse[i]) else "",
        )
        for i, n in enumerate(names)
    ]
    return metrics, relative.max(1)


def section(names, data, suffix, n):
    indices = [k for k, v in enumerate(names) if re.fullmatch(r"(?:A|A\d+)?B1N\d+" + suffix, v)]
    if len(indices) != n or [int(re.search(r"N(\d+)", names[i])[1]) for i in indices] != list(
        range(1, n + 1)
    ):
        raise ValueError(f"Expected {n} consecutive {suffix} stations. Found {len(indices)}")
    return data[:, indices]


def span_stats(path, cl, gam):
    y, chord = np.loadtxt(path / BLADE, usecols=(0, 5), skiprows=6).T
    xi = 2 * y / SPAN - 1
    gamma = GAMMA0 * np.sqrt(np.maximum(0, 1 - xi**2))

    def area(v):
        return np.sum((v[..., :-1] + v[..., 1:]) * np.diff(y) * 0.5, axis=-1)

    # Chord-weighted section lift, distinct from a force projection and from the centre section.
    avg = area(cl * chord) / area(chord)
    err = np.sqrt(area((gam - gamma) ** 2) / area(gamma**2))
    return xi, gamma, avg, err


def wing_lift(case, names, data):
    # For the coupled case a 270-degree blade azimuth rotates global +z to hub -y.
    axis, sign = ("z", 1) if case == "driver" else ("y", -1)
    if not (
        np.allclose(data[:, names.index("RtVAvgxh")], 1.0)
        and np.allclose(sign * data[:, names.index(f"RtVAvg{axis}h")], 0.1)
    ):
        raise ValueError("Unexpected wind direction for lift projection")
    fx = data[:, names.index("RtAeroFxh")]
    fz = sign * data[:, names.index(f"RtAeroF{axis}h")]
    return (fz - 0.1 * fx) / U / (0.5 * 1.225 * U**2 * AREA)


def diagnostics(path, case, grid, profiles, traces, spans, channels, summaries):
    ref = output(path / "runs/pin", case == "coupled")
    (names, _), a = ref
    n = len((path / "input" / BLADE).read_text().splitlines()) - 6
    expected = np.arange(10 if case == "driver" else 6) * 100
    if not np.array_equal(expected, a[:, 0]):
        raise ValueError(f"Unexpected time axis in {path}: {a[:, 0]}")
    raw_ref = np.loadtxt(RTEST / CASES[case][0] / "AnalyticalResults/Elliptic_Reference.csv", delimiter=",")
    for mode in MODES:
        folder = path / "runs" / mode
        key = dict(case=case, grid=grid, mode=mode)
        if (folder / "input.sha256").read_bytes() != (path / "runs/pin/input.sha256").read_bytes():
            raise ValueError(f"Input mismatch in {folder}")
        result = output(folder, case == "coupled")
        b = result[1]
        metrics, err_t = compare(ref, result)
        cl = section(names, b, "Cl", n)
        gam = section(names, b, "Gam", n)
        xi, gamma, avg, err = span_stats(folder, cl, gam)
        lift = wing_lift(case, names, b)
        dl = abs(lift - wing_lift(case, names, a))
        dc = np.abs(cl - section(names, a, "Cl", n))
        dg = np.abs(gam - section(names, a, "Gam", n))
        hits = ""
        if mode != "pin":
            it = np.loadtxt(folder / "iterations.txt", ndmin=2)
            hits = int((it[:, 1] >= it[:, 2]).sum())
            if not len(it) or (hits and grid != "diagnostic"):
                raise ValueError(f"Missing or capped circulation solve in {folder}")
            profile = (folder / "stdout.log").read_text()
            fields = dict(
                re.findall(r"\b(sync|upload|pack|cpH2D|kernel|D2H|hostadd|build|replay)=([\de.+-]+)", profile)
            )
            profiles.append(
                dict(
                    **key,
                    solves=len(it),
                    total_iters=int(it[:, 1].sum()),
                    max_iters=int(it[:, 1].max()),
                    cap_hits=hits,
                    **{
                        k + "_s": fields.get(k, "")
                        for k in [
                            "sync",
                            "upload",
                            "pack",
                            "cpH2D",
                            "kernel",
                            "D2H",
                            "hostadd",
                            "build",
                            "replay",
                        ]
                    },
                )
            )
        if grid == "precision":
            channels.extend(dict(**key, **row) for row in metrics)
        for i, t in enumerate(a[:, 0]):
            traces.append(
                dict(
                    **key,
                    time_s=t,
                    wing_cl=lift[i],
                    abs_dwing_cl=dl[i],
                    chord_weighted_cl=avg[i],
                    gamma_rel_l2=err[i],
                    max_abs_dcl=dc[i].max(),
                    max_abs_dgamma=dg[i].max(),
                    max_rel=err_t[i],
                )
            )
        for j in range(n):
            spans.append(
                dict(
                    **key,
                    xi=xi[j],
                    cl=cl[-1, j],
                    gamma=gam[-1, j],
                    gamma_analytic=gamma[j],
                    abs_dcl=dc[-1, j],
                    abs_dgamma=dg[-1, j],
                )
            )
        worst = max(metrics, key=lambda m: m["max_rel"])
        clmid = np.interp(0, xi, cl[-1])
        archive = np.interp(2 * raw_ref[:, 0] - 1, xi, gam[-1])
        summaries.append(
            dict(
                **key,
                panels=n - 1,
                rows=len(a),
                columns=len(names),
                equal_columns=sum(m["identical"] for m in metrics),
                max_rel=worst["max_rel"],
                worst_abs=worst["max_abs"],
                worst_unit=worst["unit"],
                worst_column=worst["channel"] if worst["max_rel"] else "",
                max_abs_dcl=dc.max(),
                max_abs_dgamma=dg.max(),
                wing_cl=lift[-1],
                wing_rel_err=abs(lift[-1] / CL - 1),
                max_abs_dwing_cl=dl.max(),
                final_cl_mid=clmid,
                final_cl_weighted=avg[-1],
                cl_rel_err=abs(avg[-1] / CL - 1),
                gamma_rel_l2=err[-1],
                gamma_archive_rmse=np.sqrt(np.mean((archive - raw_ref[:, 3]) ** 2)),
                cap_hits=hits,
            )
        )


def timing(raw):
    meta = json.loads((raw / "metadata.json").read_text())
    records = []
    seen = set()
    groups = defaultdict(list)
    results = []
    schema = {}
    hashes = {}
    if meta["backends"] != ["SERIAL"]:
        raise ValueError("The timing labels require Kokkos Serial")
    for row in read_csv(raw / "timings.csv"):
        case, grid, mode = row["case"], row["grid"], row["mode"]
        p = raw / case / grid / f"r{int(row['trial']):03}" / "runs" / mode
        if p in seen:
            raise ValueError(f"Duplicate timing for {p}")
        seen.add(p)
        digest = (p / "input.sha256").read_text()
        if hashes.setdefault((case, grid), digest) != digest:
            raise ValueError(f"Changed deck in {p}")
        seconds = float(row["wall_s"])
        if seconds <= 0 or not np.isfinite(seconds) or seconds != float((p / "time.txt").read_text()):
            raise ValueError(f"Invalid time in {p}")
        steps = 10 if case == "driver" else 5
        records.append(
            dict(
                **row,
                label=LABELS[mode],
                cpu=meta["cpu"],
                threads=meta["threads"]["OMP_NUM_THREADS"],
                gpu="none",
                steps=steps,
                wall_s_step=seconds / steps,
                binary_sha256=meta["pin" if mode == "pin" else "port"][case + "_sha256"],
                input_sha256=sha(p / "input.sha256"),
            )
        )
        groups[case, grid, mode].append(seconds)
        data = output(p, True)
        base = schema.setdefault((case, grid, mode), data)
        if data[0] != base[0] or not np.array_equal(data[1], base[1]):
            raise ValueError(f"Non-reproducible .outb in {p}")
    if seen != {p.parent for p in raw.glob("*/*/r[0-9]*/runs/*/rc")}:
        raise ValueError("Trial list differs from the recorded timed runs")
    for case in CASES:
        for grid in ["stock", *(f"timed-p{n}" for n in PANELS)]:
            counts = [len(groups[case, grid, m]) for m in MODES]
            if min(counts) < 3 or len(set(counts)) != 1:
                raise ValueError(f"Unbalanced trial counts for {case}/{grid}")
    for (case, grid, mode), times in groups.items():
        low, median, high = np.percentile(times, [25, 50, 75])
        comp, _ = compare(schema[case, grid, "pin"], schema[case, grid, mode])
        steps = 10 if case == "driver" else 5
        results.append(
            dict(
                case=case,
                grid=grid,
                mode=mode,
                trials=len(times),
                median_ms=median * 1000,
                q25_ms=low * 1000,
                q75_ms=high * 1000,
                wall_ms_per_step=1000 * median / steps,
                speedup=np.median(groups[case, grid, "pin"]) / median,
                binary_equal_columns=sum(m["identical"] for m in comp),
                binary_columns=len(comp),
                binary_max_rel=max(m["max_rel"] for m in comp),
            )
        )
    return records, results


def sensitivity(raw, report):
    """Compare the original fixed cores with the paired zero-core runs."""
    rows = []
    for n in PANELS:
        original = raw / "coupled" / f"p{n}"
        probe = raw / "coupled" / f"zero-core-{n}"
        for path, radius in ((original, 0.001), (probe, 0.0)):
            for f in (original / "input").iterdir():
                if f.name != "Elliptic_OLAF.dat" and sha(f) != sha(path / "input" / f.name):
                    raise ValueError("Control deck mismatch")
            stats = []
            diagnostics(path, "coupled", f"p{n}", [], [], [], [], stats)
            for row in stats:
                (names, _), a = output(path / "runs" / row["mode"], True)
                cl = section(names, a, "Cl", n + 1)
                rows.append(
                    dict(
                        panels=n,
                        mode=row["mode"],
                        core_m=radius,
                        max_final_cl=np.max(cl[-1]),
                        gamma_rel_l2=row["gamma_rel_l2"],
                        wing_rel_err=row["wing_rel_err"],
                        max_abs_dcl=row["max_abs_dcl"],
                    )
                )
    write_csv(report / "sensitivity.csv", rows)


def agreement(raw, summaries):
    rows = []
    for row in summaries:
        case, grid, mode = row["case"], row["grid"], row["mode"]
        if mode == "pin":
            continue
        folder = raw / case / grid / "runs"
        suffix = "*.out" if case == "driver" else "*.outb"
        (pin,) = (folder / "pin").glob(suffix)
        (port,) = (folder / mode).glob(suffix)
        rows.append(
            dict(
                case=case,
                grid=grid,
                mode=mode,
                channels=row["columns"],
                identical_channels=row["equal_columns"],
                file_bitwise=int(sha(pin) == sha(port)),
                worst=row["worst_column"],
                max_rel=row["max_rel"],
            )
        )
    return rows


def analyze(raw, home):
    report, perf, reference = home / "report", home / "perf", home / "reference"
    for folder in (report, perf, reference):
        folder.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(RTEST / "LICENSE", reference / "LICENSE")
    for name in ("Elliptic_Reference.csv", "Elliptic_NumReference40.csv"):
        sources = [RTEST / source / "AnalyticalResults" / name for source, _, _ in CASES.values()]
        if sha(sources[0]) != sha(sources[1]):
            raise ValueError(f"Different r-test references for {name}")
        shutil.copyfile(sources[0], reference / name)
    summaries, profiles, traces, spans, channels = [], [], [], [], []
    for case in CASES:
        for g in GEOMETRIES:
            diagnostics(raw / case / g, case, g, profiles, traces, spans, channels, summaries)
    checks = []
    for case in CASES:
        stock = raw / case / "stock/r000/runs"
        baseline = output(RTEST / CASES[case][0], True)
        for mode in MODES:
            m, _ = compare(baseline, output(stock / mode, True))
            worst = max(m, key=lambda x: x["max_rel"])
            checks.append(
                dict(
                    worst_column=worst["channel"],
                    worst_abs=worst["max_abs"],
                    worst_unit=worst["unit"],
                    case=case,
                    mode=mode,
                    identical=sum(x["identical"] for x in m),
                    columns=len(m),
                    max_rel=max(x["max_rel"] for x in m),
                    max_abs_dcl=max(x["max_abs"] for x in m if x["channel"].endswith("Cl")),
                )
            )
    write_csv(report / "rtest.csv", checks)
    for name, rows in [
        ("precision", summaries),
        ("checks", agreement(raw, summaries)),
        ("trajectory", traces),
        ("span", spans),
        ("channels", channels),
    ]:
        write_csv(report / (name + ".csv"), rows)
    records, summary = timing(raw)
    write_csv(perf / "perf.csv", records)
    write_csv(perf / "summary.csv", summary)
    write_csv(perf / "profile.csv", profiles)
    sensitivity(raw, report)
    (reference / "theory.json").write_text(
        json.dumps(
            dict(
                span=SPAN,
                area=AREA,
                aspect_ratio=AR,
                alpha_deg=np.degrees(ALPHA),
                speed=U,
                cl=CL,
                peak_gamma=GAMMA0,
            ),
            indent=2,
        )
        + "\n"
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("home", type=Path)
    opts = parser.parse_args()
    analyze(opts.raw, opts.home)

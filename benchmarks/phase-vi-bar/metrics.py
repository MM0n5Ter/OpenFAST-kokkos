#!/usr/bin/env python3
"""Reduce raw run.py output to audit tables. Never compare unmatched samples."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE/"phase-vi"))
from extract import CASE, FIELDS, sample

LOADS = ["power_kw", "torque_knm", "flap_knm"]
BAR = ["bar-45", "bar-90", "bar-135", "bar-180"]
TUNNEL = HERE/"reference/phase-vi/measured.csv"


def write(path, rows):
    path.parent.mkdir(exist_ok=True, parents=True)
    with path.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f))


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def compare(model, ref):
    diff = np.abs(model - ref)
    peak = np.max(np.abs(ref), axis=0)
    # Compute variance around a shifted mean to detect exact constants.
    sigma = np.std(ref - ref[0], axis=0)
    same = np.all(model.view(np.uint64) == ref.view(np.uint64), axis=0)
    rmse = np.sqrt(np.mean(diff**2, axis=0))
    relative = np.divide(diff, peak, out=np.zeros_like(diff), where=peak != 0)
    relative[(peak == 0) & (diff != 0)] = np.inf
    norm = np.divide(rmse, sigma, out=np.zeros_like(rmse), where=sigma != 0)
    norm[(sigma == 0) & (rmse != 0)] = np.nan
    return same, diff.max(axis=0), rmse, relative, norm


def channel_rows(idents, names, a, b):
    same, max_abs, rms, rel, nrmse = compare(a, b)
    return [dict(**idents, channel=name, samples=len(a), bitwise=int(same[i]),
                 max_abs=max_abs[i], max_rel=rel[:, i].max(), rmse=rms[i],
                 nrmse=nrmse[i] if np.isfinite(nrmse[i]) else "")
            for i, name in enumerate(names)], rel


def outputs(run, name):
    if name.startswith("bar"):
        path = run/"ad_driver.out"
        with path.open() as f:
            header = [next(f).split() for _ in range(8)]
        names, units = header[6:8]
        vals = np.loadtxt(path, skiprows=8)
        n = int(name.split("-")[1])*4//3
        if vals.shape != (n, 543) or len(names) != 543 or len(units) != 543:
            raise ValueError(f"Incomplete BAR output in {path}")
        np.testing.assert_allclose(vals[:, 0], np.arange(n)*0.1, atol=1e-12, rtol=0)
        if "OLAF wake is at full extent" not in (run/"stdout.log").read_text():
            raise ValueError(f"Wake never filled in {run}")
    else:
        from fast_io import load_output
        path = run/CASE/(CASE+".outb")
        vals, hdr, _ = load_output(str(path))
        names, units = hdr["attribute_names"], hdr["attribute_units"]
    if names[0] != "Time" or not np.isfinite(vals).all():
        raise ValueError(f"Invalid data in {path}")
    return list(zip(names, units)), np.asarray(vals, dtype=np.float64), digest(path)


def profile(run):
    entries = [l for l in (run/"stdout.log").read_text().splitlines() if "[ofk_iv]" in l and "t[s]" in l]
    if not entries:
        raise ValueError(f"Missing diagnostic counters in {run}")
    # The prefix also contains D2H in MB. Read only fields after the time marker.
    entries = [line.split("t[s]", 1)[1] for line in entries]
    data = {}
    for key in ["sync", "upload", "pack", "cpH2D", "kernel", "D2H", "hostadd", "build", "treeH2D"]:
        data[key+"_s"] = sum(float(re.search(rf"\b{key}=([\d.]+)", row)[1]) for row in entries)
    data["device_builds"] = sum(int(re.search(r"\(device (\d+)\)", l)[1]) for l in entries)
    return data


def reduce(work, out, compact=False):
    table, steps, checks, costs, scalars, timers, runs = [], [], [], [], [], [], {}
    for record in sorted((work/"runs").glob("*/*/run.json")):
        r = json.loads(record.read_text())
        run = record.parent
        name, label = r["case"], r["label"]
        if (run/"rc").read_text().strip() != "0" or "terminated normally" not in (run/"stdout.log").read_text():
            raise ValueError(run)
        for line in (run/"input.sha256").read_text().splitlines():
            key, path = line.split("  ", 1)
            actual = run.parent/path
            if r["profile"] and path.startswith("bar-180/"):
                actual = run/Path(path).name
            if key != digest(work/"input"/path) or key != digest(actual):
                raise ValueError(f"Deck changed in {run}")
        if r["hardware"] == "serial":
            r["node"] = "local"
        if r["profile"]:
            # Additional fences should affect cost only.
            base = run.parent/"bar-180/ad_driver.out"
            a, b = [np.loadtxt(path, skiprows=8) for path in (base, run/"ad_driver.out")]
            np.testing.assert_array_equal(a, b, err_msg=f"Profiling changed outputs for {label}")
            timers.append(dict(label=label, node=r["node"], wall_s=r["wall_s"], **profile(run)))
            continue
        if name == "bar-frames":
            off = run.parent/"bar-90/ad_driver.out"
            a, b = [np.loadtxt(path, skiprows=8) for path in (off, run/"ad_driver.out")]
            np.testing.assert_array_equal(a, b, err_msg=f"VTK changed outputs for {label}")
            continue
        runs[label, name] = (run, r)
    if not runs:
        raise ValueError("No completed runs")
    loads = {}
    for (label, name), (run, r) in runs.items():
        pin = "pin-" + ("omp1" if label.endswith("h100") else label.split("-")[-1])
        baseline, original = runs[pin, name]
        for key in ("node", "job", "cpu", "pin", "port", "rtest", "steps"):
            if r[key] != original[key]:
                raise ValueError(f"Different {key} in {run} vs {baseline}")
        checksum = digest(run/"input.sha256")
        if checksum != digest(baseline/"input.sha256"):
            raise ValueError(f"Deck mismatch in {run}")
        if name in ("holds", "ramp"):
            data = sample(run)
            loads[label, name] = data
            if not compact or name == "holds":
                write(out/"series"/f"{label}-{name}.csv", [dict(zip(FIELDS, row)) for row in data])
        header, values, fingerprint = outputs(run, name)
        costs.append({**{k: r.get(k, "") for k in ("label", "case", "cpu", "threads", "gpu", "node", "job",
                      "full_segments", "duration_s", "steps", "wall_s", "loop_s", "binary_sha256")},
                      "ms_per_step": 1000*r["wall_s"]/r["steps"], "pin": pin,
                      "speedup": original["wall_s"]/r["wall_s"], "input_sha256": checksum,
                      "output_sha256": fingerprint})
        if label == pin:
            continue
        baseheader, base, basehash = outputs(baseline, name)
        if header != baseheader or values.shape != base.shape or not np.array_equal(values[:, 0], base[:, 0]):
            raise ValueError(f"Unmatched headers or timestamps in {run}")
        ids = dict(case=name, model=label, reference=pin)
        channels = [h[0] for h in header[1:]]
        rows, rel = channel_rows(ids, channels, values[:, 1:], base[:, 1:])
        worst = max(rows, key=lambda x: x["max_rel"])
        checks.append(dict(**ids, identical_channels=sum(x["bitwise"] for x in rows), channels=len(rows),
                           file_bitwise=int(fingerprint == basehash), worst=worst["channel"], max_rel=worst["max_rel"]))
        if name in BAR:
            power = channels.index("RtAeroPwr")
            for i, t in enumerate(values[:, 0]):
                steps.append(dict(**ids, time_s=t, max_rel=rel[i].max(), power_rel=rel[i, power]))
        keep = {"RtAeroPwr", "RtAeroFxh", "RtAeroMxh", "RotPwr", "RotTorq", "RootMOoP1"}
        table.extend(row for row in rows if not compact or row["channel"] in keep or row is worst)
    tunnel = read(TUNNEL)
    winds = [float(x["wind_ms"]) for x in tunnel]
    observed = np.array([[float(x[key]) for key in LOADS] for x in tunnel])
    for (label, name), values in loads.items():
        if name != "holds":
            continue
        np.testing.assert_array_equal(values[:, 1], winds)
        for ref in ["DOE", next(x["pin"] for x in costs if x["label"] == label)]:
            if label == ref:
                continue
            ids = dict(case="three-turn-mean", model=label, reference=ref)
            b = observed if ref == "DOE" else loads[ref, name][:, 2:5]
            a = values[:, 2:5]
            table.extend(channel_rows(ids, LOADS, a, b)[0])
            for j, key in enumerate(LOADS):
                for i, speed in enumerate(winds):
                    denom = b[i, j]
                    scalars.append(dict(**ids, channel=key, wind_ms=speed, value=a[i, j],
                                        target=denom, signed_relative=(a[i, j]-denom)/denom if denom else ""))
    for filename, data in [("precision", table), ("checks", checks), ("time", steps),
                           ("loads", scalars), ("perf", costs), ("profile", timers)]:
        if data:
            write(out/(filename+".csv"), data)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--compact", action="store_true", help="retain all-channel maxima plus selected channels")
    p.add_argument("--pin", type=Path, default=HERE.parents[1]/"deps/openfast")
    args = p.parse_args()
    sys.path.insert(0, str(args.pin/"reg_tests/lib"))
    reduce(args.work, args.output, args.compact)

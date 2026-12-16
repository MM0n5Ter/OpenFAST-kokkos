#!/usr/bin/env python3
"""Offline check of the archived benchmark including the tunnel data and figures."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import numpy as np

from collect import collect
from metrics import BAR, HERE, TUNNEL, compare, read, profile
from pack import restore, unpack
from run import digest, manifest
from render import wake


def match(expected, actual):
    if len(expected) != len(actual):
        raise ValueError(f"Different row counts {len(expected)} and {len(actual)}")
    for original, replay in zip(expected, actual):
        if original.keys() != replay.keys():
            raise ValueError("Column mismatch")
        for key, field in original.items():
            if field != replay[key]:
                np.testing.assert_allclose(float(field), float(replay[key]), rtol=1e-10, atol=1e-28,
                                           err_msg=f"Value changed in {key}")


def validate_report(home):
    perf = read(home/"perf/perf.csv")
    costs = {(r["label"], r["case"]): r for r in perf}
    if not costs or len(costs) != len(perf):
        raise ValueError("Missing or duplicate timing records")
    for device in ["serial", "omp1", "omp8", "h100"]:
        for mode in ("strict", "fast"):
            for case in (BAR if device == "omp8" else BAR + ["ramp", "holds"]):
                if (f"port-{mode}-{device}", case) not in costs:
                    raise ValueError(f"Missing {device} {mode} {case}")
    for (label, case), r in costs.items():
        ref = costs[r["pin"], case]
        if any(r[k] != ref[k] for k in ("node", "job", "cpu", "input_sha256", "steps")):
            raise ValueError(f"Unmatched reference for {label} {case}")
        np.testing.assert_allclose(float(r["speedup"]), float(ref["wall_s"])/float(r["wall_s"]))
        np.testing.assert_allclose(float(r["ms_per_step"]), 1000*float(r["wall_s"])/int(r["steps"]))
    for row in read(home/"perf/cross-check/perf.csv"):
        if costs[row["label"], row["case"]]["input_sha256"] != row["input_sha256"]:
            raise ValueError("Different inputs in the second CPU allocation")
    checks = {(r["model"], r["case"]): r for r in read(home/"report/checks.csv")}
    detail = {}
    for channel in read(home/"report/precision.csv"):
        if channel["case"] != "three-turn-mean":
            detail.setdefault((channel["model"], channel["case"]), []).append(channel)
    steps = read(home/"report/time.csv")
    for label, case in costs:
        if label.startswith("pin"):
            continue
        check = checks[label, case]
        if not np.isfinite(float(check["max_rel"])) or int(check["channels"]) != (542 if case in BAR else 28):
            raise ValueError(check)
        rows = detail[label, case]
        if (len(rows) != int(check["channels"]) or
                sum(int(r["bitwise"]) for r in rows) != int(check["identical_channels"]) or
                max(float(r["max_rel"]) for r in rows) != float(check["max_rel"])):
            raise ValueError(f"Channel summary changed for {label} {case}")
        if case in BAR:
            trace = [r for r in steps if (r["model"], r["case"]) == (label, case)]
            np.testing.assert_allclose([float(r["time_s"]) for r in trace],
                                       np.arange(int(costs[label, case]["steps"]))/10)
            np.testing.assert_equal(max(float(r["max_rel"]) for r in trace), float(check["max_rel"]))
    for row in read(home/"report/loads.csv"):
        target = float(row["target"])
        np.testing.assert_allclose(float(row["signed_relative"]), (float(row["value"])-target)/target)
    print(f"Verified {len(costs)} timed trajectories and {len(checks)} matched comparisons.")


def validate_records(home, raw):
    for evidence in (home/"runs").glob("*/records.tar.xz"):
        restore(evidence, raw/"runs"/evidence.parent.name)
    costs = {(r["label"], r["case"]): r for r in read(home/"perf/perf.csv")}
    labels = {label for label, _ in costs}
    if labels != {p.name for p in (raw/"runs").iterdir()}:
        raise ValueError("Timing records and archived configurations differ")
    refs = set()
    timers = {r["label"]: r for r in read(home/"perf/profile.csv")}
    for label in labels:
        normal = BAR if label.endswith("omp8") else BAR+["ramp", "holds"]
        expected = normal + ([] if label.endswith("omp8") else ["bar-frames"])
        if label.startswith("port-"):
            expected.append("profile")
        for case in expected:
            run = raw/"runs"/label/case
            job = json.loads((run/"run.json").read_text())
            refs.add((job["pin"], job["port"], job["rtest"]))
            log = (run/"stdout.log").read_text()
            mode = label.split("-")[1]
            if ((run/"rc").read_text().strip() != "0" or "terminated normally" not in log
                    or "Precision: double" not in log
                    or (label.startswith("port-") and f"[ofk] OFK_MODE={mode}" not in log)):
                raise ValueError(f"Unexpected solver status in {run}")
            checksums = (run/"input.sha256").read_text()
            if checksums != manifest(raw/"input", job["case"]):
                raise ValueError(f"Different inputs for {label}/{case}")
            if case == "profile":
                for key, seconds in profile(run).items():
                    np.testing.assert_allclose(float(timers[label][key]), seconds)
                    if key.endswith("_s") and not 0 <= seconds <= job["wall_s"]:
                        raise ValueError(f"Check units for {label} {key}")
            if case in normal:
                row = costs[label, case]
                keys = ["label", "case", "node", "cpu", "gpu", "threads", "job", "steps",
                        "duration_s", "loop_s", "wall_s", "binary_sha256"]
                if (any(row[k] != str(job[k]) for k in keys)
                        or digest(run/"input.sha256") != row["input_sha256"]):
                    raise ValueError(f"Different run metadata for {label}/{case}")
    if len(refs) != 1:
        raise ValueError("Source revisions differ between builds")
    series = {name: read(home/"report/series"/(name+"-holds.csv")) for name in labels
              if (name, "holds") in costs}
    series["DOE"] = read(TUNNEL)
    for row in read(home/"report/loads.csv"):
        index = int(float(row["wind_ms"])) - 5
        for model, field in [("model", "value"), ("reference", "target")]:
            point = series[row[model]][index]
            if float(point["wind_ms"]) != index+5 or float(point[row["channel"]]) != float(row[field]):
                raise ValueError(f"Unmatched sample in {row}")
    print(f"Verified solver status, modes, inputs and provenance for {len(labels)} configurations.")


def main():
    pin = HERE.parents[1]/"deps/openfast"
    # A change on a zero-reference, constant or signed-zero channel must remain visible.
    a = np.array([[0., 2., -0.], [1., 2., 0.]])
    b = np.array([[0., 1., 0.], [0., 1., 0.]])
    same, _, _, error, normalized = compare(a, b)
    np.testing.assert_array_equal(same, [False, False, False])
    np.testing.assert_equal(error[1], [np.inf, 1., 0.])
    np.testing.assert_equal(normalized, [np.nan, np.nan, 0.])
    validate_report(HERE)
    with TemporaryDirectory() as temp:
        root = Path(temp)
        ref = HERE/"reference/phase-vi"
        for name in ["extract.py", "wt_loads_statistics.xls.gz"]:
            (root/name).write_bytes((ref/name).read_bytes())
        subprocess.run([sys.executable, root/"extract.py"], check=True)
        for name in ["measured.csv", "campaigns.csv"]:
            if (root/name).read_bytes() != (ref/name).read_bytes():
                raise ValueError(f"Reprocessing the DOE source changed {name}")
        unpack(HERE, root/"original")
        subprocess.run([sys.executable, HERE/"run.py", root/"fresh", "--pin", pin, "--prepare-only"], check=True)
        for original in (root/"original/input").rglob("*"):
            if original.is_file():
                name = original.relative_to(root/"original")
                if original.read_bytes() != (root/"fresh"/name).read_bytes():
                    raise ValueError(f"Deck regeneration changed {name}")
        subprocess.run([sys.executable, HERE/"metrics.py", root/"original", root/"tables"], check=True)
        collect([root/"tables"], root)
        (root/"report/figures").mkdir()
        wake(root/"original/runs", root/"report")
        for file in ("perf/perf.csv", "perf/profile.csv", "report/precision.csv", "report/checks.csv",
                     "report/time.csv", "report/loads.csv", "report/wake.csv"):
            archived = [r for r in read(HERE/file) if r.get("model", r.get("label", "serial")).endswith("serial")]
            match(archived, read(root/file))
        for series in (root/"report/series").glob("*.csv"):
            match(read(HERE/"report/series"/series.name), read(series))
        validate_records(HERE, root/"original")
        print("Verified DOE tables, regenerated inputs, archived Serial outputs and VTK frames.")


if __name__ == "__main__":
    main()

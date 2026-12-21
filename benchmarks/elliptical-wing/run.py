#!/usr/bin/env python3
"""Run pinned and migrated OLAF on identical inputs. Store raw evidence separately."""
import argparse
import csv
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

import numpy as np

from prepare import CASES, ROOT, RTEST, UPSTREAM, decks, prepare_all

LABELS = {"pin": "pin-serial", "strict": "port-strict-serial", "fast": "port-fast-serial"}
MODES = tuple(LABELS)
THREADS = dict(
    OMP_NUM_THREADS="1",
    OPENBLAS_NUM_THREADS="1",
    MKL_NUM_THREADS="1",
    VECLIB_MAXIMUM_THREADS="1",
    OMP_DYNAMIC="FALSE",
    KOKKOS_NUM_THREADS="1",
)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def command(*args):
    return subprocess.check_output(args, text=True).strip()


def read_csv(path):
    with path.open(newline="") as f:
        return list(csv.DictReader(f))


def write_csv(path, rows):
    if not rows:
        raise ValueError(f"No data for {path}")
    with path.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0].keys(), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def provenance(pin, port):
    versions = {}
    for label, path in [("repo", ROOT), ("openfast", UPSTREAM), ("r-test", RTEST)]:
        versions[label] = command("git", "-C", path, "rev-parse", "HEAD")
    for name, parent, child in [
        ("openfast", ROOT, "deps/openfast"),
        ("r-test", UPSTREAM, "reg_tests/r-test"),
    ]:
        if versions[name] != command("git", "-C", parent, "rev-parse", "HEAD:" + child):
            raise ValueError(f"{name} is not the pinned commit")
        if command("git", "-C", parent / child, "status", "--porcelain", "--untracked-files=no"):
            raise ValueError(f"{name} has local modifications")
    cpu = (
        command("sysctl", "-n", "machdep.cpu.brand_string")
        if sys.platform == "darwin"
        else platform.processor() or platform.machine()
    )
    versions.update(
        cpu=cpu,
        os=platform.platform(),
        python=platform.python_version(),
        numpy=np.__version__,
        threads=THREADS,
    )
    for name, tree in (("pin", pin), ("port", port)):
        cache = dict(re.findall(r"^([\w]+):\w+=(.*)$", (tree / "CMakeCache.txt").read_text(), re.M))
        if cache.get("DOUBLE_PRECISION") != "ON" or cache["CMAKE_BUILD_TYPE"] != "Release":
            raise ValueError("Use double-precision Release builds")
        if (cache.get("OPENFAST_KOKKOS") == "ON") != (name == "port"):
            raise ValueError(f"Wrong build for {name}")
        versions[name] = {
            k: cache.get(k, "")
            for k in (
                "CMAKE_BUILD_TYPE",
                "CMAKE_Fortran_FLAGS",
                "DOUBLE_PRECISION",
                "OPENMP",
                "OPENFAST_KOKKOS",
                "CMAKE_Fortran_FLAGS_RELEASE",
                "CMAKE_CXX_FLAGS_RELEASE",
                "OFK_FAST_FMA",
            )
        }
        for lang in ["Fortran", "CXX"]:
            versions[name][lang] = command(cache["CMAKE_" + lang + "_COMPILER"], "--version").splitlines()[0]
        for case, (_, exe, _) in CASES.items():
            versions[name][case + "_sha256"] = sha(tree / exe)
        if name == "port":
            config = (
                Path(cache["Kokkos_DIR"]).parent.parent.parent / "include/KokkosCore_config.h"
            ).read_text()
            versions["kokkos_version"] = re.search(r"#define KOKKOS_VERSION (\d+)", config)[1]
            versions["backends"] = re.findall(
                r"^#define KOKKOS_ENABLE_(SERIAL|OPENMP|CUDA|HIP|SYCL)\b", config, re.M
            )
    for k in ("Fortran", "CMAKE_Fortran_FLAGS", "CMAKE_Fortran_FLAGS_RELEASE", "OPENMP"):
        if versions["pin"][k] != versions["port"][k]:
            raise ValueError(f"Build mismatch: {k}")
    return versions


def execute(folder, case, mode, tree, instrument=False):
    source = folder / "input"
    directory = folder / "runs" / mode
    shutil.copytree(source, directory)
    digest = "".join(f"{sha(f)}  {f.name}\n" for f in sorted(source.iterdir()))
    for f in source.iterdir():
        if sha(f) != sha(directory / f.name):
            raise ValueError(f"Input mismatch {f}")
    (directory / "input.sha256").write_text(digest)
    _, exe, main = CASES[case]
    argv = [str(tree / exe), main]
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OFK_", "KOKKOS_"))}
    custom = THREADS.copy()
    if mode != "pin":
        custom["OFK_MODE"] = mode
        if instrument:
            custom.update(OFK_CS_ITERS="iterations.txt", OFK_CS_PROFILE="1", OFK_IV_PROFILE="1")
    (directory / "cmd.txt").write_text(json.dumps(dict(argv=argv, environment=custom), indent=2))
    with (directory / "stdout.log").open("wb") as log:
        start = time.perf_counter_ns()
        proc = subprocess.run(
            argv, cwd=directory, env={**env, **custom}, stdout=log, stderr=subprocess.STDOUT
        )
        elapsed = (time.perf_counter_ns() - start) / 1e9
    (directory / "time.txt").write_text(f"{elapsed:.9f}\n")
    (directory / "rc").write_text(str(proc.returncode) + "\n")
    text = (directory / "stdout.log").read_text(errors="replace")
    if proc.returncode or "terminated normally" not in text.lower():
        raise RuntimeError(f"{directory}\n{text[-1200:]}")
    if mode != "pin" and (f"[ofk] OFK_MODE={mode}" not in text or "[ofk_cs]" not in text):
        raise RuntimeError(f"No verified Kokkos path in {directory}")
    return elapsed


def run(args):
    out = args.out.resolve()
    pin, port = args.pin.resolve(), args.port.resolve()
    meta = provenance(pin, port)
    prepare_all(out)
    (out / "metadata.json").write_text(json.dumps(meta, indent=2) + "\n")
    samples = []
    for case, grid, panels, kind in decks():
        target = out / case / grid
        print(case, grid, flush=True)
        if kind != "stock":
            for mode in MODES:
                execute(target, case, mode, pin if mode == "pin" else port, True)
            continue
        # Rotate timing order and exclude the warmup triplet.
        for i in range(-1, args.repeats if panels is None else 6):
            path = target / ("warmup" if i < 0 else f"r{i:03}")
            path.mkdir()
            (path / "input").symlink_to("../input", target_is_directory=True)
            order = MODES[i % 3 :] + MODES[: i % 3]
            if (i // 3) % 2:
                order = order[::-1]
            for pos, mode in enumerate(order):
                sec = execute(path, case, mode, pin if mode == "pin" else port)
                if i >= 0:
                    samples.append(
                        dict(case=case, grid=target.name, trial=i, order=pos, mode=mode, wall_s=sec)
                    )
    write_csv(out / "timings.csv", samples)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--pin", type=Path, default=ROOT / "build/pin")
    p.add_argument("--port", type=Path, default=ROOT / "build/port")
    p.add_argument("--out", type=Path, default=ROOT / "out/elliptical-wing")
    p.add_argument("--repeats", type=int, default=24)
    args = p.parse_args()
    if args.repeats < 3:
        p.error("Use at least three repetitions")
    run(args)

#!/usr/bin/env python3
"""Measure two standalone UA drivers on identical prescribed motion, including their normal I/O."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
from statistics import median
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter

import numpy as np


def set_option(deck, name, value):
    updated, count = re.subn(rf"^\s*\S+([ \t]+{name}\b)", lambda m: f"{value}{m[1]}",
                             deck, flags=re.MULTILINE)
    if count != 1:
        raise ValueError(f"Expected one {name} in standalone-driver fixture, got {count}")
    return updated


def timed_case(model, args, work, fixtures, read_output):
    source_deck = (fixtures / "UA2.dvr").read_text()
    foil = fixtures / "DU21_A17.dat"
    if model == 7:
        foil = fixtures.parents[1] / "aerodyn/ad_VerticalAxis_OLAF/Polars.dat"
    deck = set_option(source_deck, "AirFoil", f'"{foil.name}"')
    deck = set_option(deck, "UAMod", model)
    deck = set_option(deck, "NCycles", args.cycles)
    deck = set_option(deck, "Amplitude", args.amplitude)
    env = {**os.environ, "OMP_NUM_THREADS": str(args.threads), "OPENBLAS_NUM_THREADS": "1", "OFK_MODE": "strict"}
    durations = {"pin": [], "port": []}
    for side in durations:
        (work / side).mkdir(exist_ok=True)
        shutil.copyfile(foil, work / side / foil.name)
        if model == 7:
            coords = foil.with_name("NACA_0018_Coords.txt")
            shutil.copyfile(coords, work / side / coords.name)
        (work / side / "run.dvr").write_text(deck)
    for run in range(args.repeats + 1):
        # Unrecorded warm-up pair, then alternate the first executable in each pair.
        order = ("port", "pin") if run % 2 else ("pin", "port")
        for side in order:
            wd = work / side
            start = perf_counter()
            result = subprocess.run([str(getattr(args, side)), "run.dvr"], cwd=wd, env=env,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            elapsed = perf_counter() - start
            if result.returncode or b"normally" not in result.stdout.lower():
                raise RuntimeError(f"{side}: model {model} failed\n{result.stdout.decode(errors='replace')}")
            if run:
                durations[side].append(elapsed)
    expected, names, _ = read_output(str(work / "pin/run.outb"))
    actual, actual_names, _ = read_output(str(work / "port/run.outb"))
    if expected.shape != actual.shape or expected.shape[0] != args.cycles * 60:
        raise ValueError(f"Unexpected output shape for model {model}: {expected.shape}, {actual.shape}")
    if any(names[key] != actual_names[key] for key in ("attribute_names", "attribute_units")):
        raise ValueError(f"Output channel contract changed for model {model}")
    if not (np.isfinite(expected).all() and np.isfinite(actual).all()):
        raise ValueError(f"Nonfinite outputs for model {model}")
    diff = float(np.max(np.abs(actual - expected)))
    return {"model": model, "samples": expected.shape[0], "channels": expected.shape[1],
            "max_abs_decoded_outb_diff": diff, "timings_s": durations,
            "median_port_over_pin": median(durations["port"]) / median(durations["pin"])}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pin", required=True, type=Path, help="Frozen standalone driver executable")
    parser.add_argument("--port", required=True, type=Path, help="Kokkos-enabled standalone driver executable")
    parser.add_argument("--cycles", type=int, default=200, help="60 steps per 1 Hz cycle")
    parser.add_argument("--require-identical", action="store_true",
                        help="Fail if any decoded .outb channel differs between these two drivers")
    parser.add_argument("--threads", type=int, default=1, help="OpenMP threads for both drivers")
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--amplitude", type=float, default=2.0, help="Pitch oscillation amplitude in degrees")
    parser.add_argument("--models", nargs="+", type=int, default=[2, 3, 4, 5, 6, 7])
    parser.add_argument("--gate", choices=("P2", "P4"), help="Check the project wall-time limit for every requested model")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    if min(args.repeats, args.cycles, args.threads) < 1:
        parser.error("repeats, cycles and threads must be positive")
    args.pin = args.pin.resolve(strict=True)
    args.port = args.port.resolve(strict=True)
    if args.pin.samefile(args.port):
        parser.error("Use separate frozen and production drivers")
    source = Path(__file__).resolve().parents[2] / "deps/openfast"
    sys.path.insert(0, str(source / "reg_tests/lib"))
    from pass_fail import readFASTOut
    fixtures = source / "reg_tests/r-test/modules/unsteadyaero/ua_redfreq"
    summary = {"host": platform.platform(), "machine": platform.machine(),
               "fixture": "ua_redfreq reduced-frequency motion, 1 Hz, 60 steps/cycle",
               "cycles": args.cycles, "amplitude_deg": args.amplitude, "repeats": args.repeats, "omp_threads": args.threads,
               "measurement": "wall-clock whole standalone process including startup, lookup, computation and file I/O",
               "executables": {side: hashlib.sha256(getattr(args, side).read_bytes()).hexdigest()
                               for side in ("pin", "port")}, "cases": []}
    for model in args.models:
        with TemporaryDirectory(prefix="ua-timing-") as directory:
            case = timed_case(model, args, Path(directory), fixtures, readFASTOut)
        summary["cases"].append(case)
        print(f"UA {model}  port/pin = {case['median_port_over_pin']:.3f}  "
              f"max decoded channel diff = {case['max_abs_decoded_outb_diff']:.3g}", flush=True)
    if args.gate:
        limit = 1 / 0.95 if args.gate == "P2" else 1.10
        failed = [c["model"] for c in summary["cases"] if c["median_port_over_pin"] > limit]
        summary["performance_gate"] = {"name": args.gate, "max_port_over_pin": limit, "failed_models": failed}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(summary, indent=2) + "\n")
    if args.require_identical and any(case["max_abs_decoded_outb_diff"] != 0 for case in summary["cases"]):
        raise SystemExit("The two drivers produced different decoded channels; see the JSON report")
    if args.gate and failed:
        raise SystemExit(f"{args.gate} exceeded the wall-time limit for UA models {failed}")


if __name__ == "__main__":
    main()

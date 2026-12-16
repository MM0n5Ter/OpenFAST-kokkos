#!/usr/bin/env python3
"""Extract matched, unit-checked rotor loads from an OpenFAST Phase VI run."""
import argparse
import csv
import math
from pathlib import Path
import sys

import numpy as np

from prepare import CASE, HOLD_S, STEP_S

RPM = 71.9
PITCH_DEG = 4.815
TIP_TWIST_DEG = -1.815
AVERAGE_TURNS = 3
FIELDS = ("time_s", "wind_ms", "power_kw", "torque_knm", "flap_knm",
          "oop_knm", "ip_knm", "blade_flap1_knm", "blade_flap2_knm")
UNITS = {"Time": "s", "Wind1VelX": "m/s", "RotPwr": "kW", "RotTorq": "kN-m",
         "RootMOoP1": "kN-m", "RootMIP1": "kN-m", "RootMFlp1": "kN-m", "RootMFlp2": "kN-m"}


def read_run(run):
    # FAST_Subs.f90 rounds the text copy to SiKi. Use the uncompressed
    # binary file to retain the full precision of the double build.
    sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "deps/openfast/reg_tests/lib"))
    from fast_io import load_output

    path = run / CASE / (CASE + ".outb")
    with path.open("rb") as f:
        if int.from_bytes(f.read(2), sys.byteorder) != 3:
            raise ValueError(f"Expected uncompressed OpenFAST file ID 3 in {path}")
    data, info, _ = load_output(str(path))
    names, units = info["attribute_names"], info["attribute_units"]
    if len(names) != len(units) or len(names) != data.shape[1] or len(set(names)) != len(names):
        raise ValueError("Unexpected OpenFAST header or data shape")
    quantities = dict(zip(names, units))
    for name, unit in UNITS.items():
        if quantities.get(name) != unit:
            raise ValueError(f"Expected {name} in {unit}, found {quantities.get(name)!r}")
    if not np.isfinite(data).all():
        raise ValueError("Non-finite OpenFAST output")
    return {name: data[:, names.index(name)] for name in UNITS}


def project(out, angle_deg):
    # ElastoDyn.f90, CoordSys%j2: rotate coned blade moments into chord axes.
    angle = math.radians(angle_deg)
    return math.sin(angle) * out["RootMIP1"] + math.cos(angle) * out["RootMOoP1"]


def sample(run):
    out = read_run(run)
    t = out["Time"]
    # Check the physical identities separately from cross-build errors.
    np.testing.assert_allclose(project(out, PITCH_DEG), out["RootMFlp1"], rtol=1e-12, atol=1e-12)
    np.testing.assert_allclose(out["RotTorq"] * (RPM * math.pi / 30), out["RotPwr"],
                               rtol=1e-12, atol=1e-12)
    # The B1RFB gauge is referenced to the tip chord, not the blade pitch axis.
    flap = project(out, PITCH_DEG + TIP_TWIST_DEG)
    values = np.column_stack([out["RotPwr"], out["RotTorq"], flap, out["RootMOoP1"],
                              out["RootMIP1"], out["RootMFlp1"], out["RootMFlp2"]])
    wind = out["Wind1VelX"]
    if t[0] == 5:
        np.testing.assert_allclose(t, np.linspace(5, 25, 201), rtol=0, atol=1e-12)
        np.testing.assert_allclose(wind, t, rtol=0, atol=1e-12)
        return np.column_stack([t, wind, values])

    # The hold schedule is recorded in the input deck. Verify the entire trace
    # before integrating complete turns, including a fractional first interval.
    profile = np.loadtxt(run / "UAE_VI/Wind/PwrCrv.wnd", comments="!", usecols=(0, 1))
    starts, ends = profile[:-1:2], profile[1:-1:2]
    np.testing.assert_allclose(starts[:, 0], STEP_S * np.arange(len(starts)))
    np.testing.assert_allclose(ends[:, 0], starts[:, 0] + HOLD_S)
    np.testing.assert_array_equal(ends[:, 1], starts[:, 1])
    np.testing.assert_allclose(t, np.arange(round(ends[-1, 0] / 0.04) + 1) * 0.04,
                               rtol=0, atol=1e-12)
    np.testing.assert_allclose(wind, np.interp(t, profile[:, 0], profile[:, 1]), rtol=0, atol=1e-12)
    result = []
    duration = AVERAGE_TURNS * 60 / RPM
    if duration > HOLD_S:
        raise ValueError("Averaging interval extends outside a constant-speed hold")
    for end, speed in ends:
        start = end - duration
        times = np.r_[start, t[(t > start) & (t < end)], end]
        y = np.column_stack([np.interp(times, t, channel) for channel in values.T])
        mean = np.sum((y[1:] + y[:-1]) * np.diff(times)[:, None] / 2, axis=0) / duration
        result.append([end, speed, *mean])
    return np.array(result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path, help="one self-contained run directory")
    parser.add_argument("csv", type=Path, help="destination for the extracted series")
    args = parser.parse_args()
    rows = sample(args.run)
    args.csv.parent.mkdir(parents=True, exist_ok=True)
    with args.csv.open("w", newline="") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(FIELDS)
        writer.writerows(rows)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Describe UA2/UA3 outputs with the pinned upstream reader and tolerances."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

import numpy as np


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    sys.path.insert(0, str(args.source / "reg_tests/lib"))
    from pass_fail import passing_channels, readFASTOut

    reference = args.source / "reg_tests/r-test/modules/unsteadyaero/ua_redfreq"
    actual = args.build / "reg_tests/modules/unsteadyaero/ua_redfreq"
    # Use the exact magnitude-based tolerance settings in the configured pin.
    settings = {}
    for line in (args.build / "CMakeCache.txt").read_text().splitlines():
        if line.startswith(("CTEST_RTEST_RTOL:", "CTEST_RTEST_ATOL:")):
            name, value = line.split("=", 1)
            settings[name.split(":", 1)[0]] = float(value)
    rtol = settings["CTEST_RTEST_RTOL"]
    atol = settings["CTEST_RTEST_ATOL"]
    cases = []
    for name in ("UA2", "UA3"):
        observed, info, _ = readFASTOut(str(actual / f"{name}.outb"))
        expected, reference_info, _ = readFASTOut(str(reference / f"{name}.outb"))
        if observed.size == 0 or observed.shape != expected.shape:
            raise ValueError(f"{name}: empty or differently shaped outputs")
        for field in ("attribute_names", "attribute_units"):
            if info[field] != reference_info[field]:
                raise ValueError(f"{name}: {field} changed")
        if not np.isfinite(observed).all() or not np.isfinite(expected).all():
            raise ValueError(f"{name}: non-finite output")
        passed = passing_channels(observed.T, expected.T, rtol, atol)
        if not bool(passed.all()):
            raise ValueError(f"{name}: upstream channel tolerance failed")
        channels = {}
        for index, channel in enumerate(info["attribute_names"]):
            channels[channel] = {
                "unit": info["attribute_units"][index],
                "min": float(observed[:, index].min()),
                "max": float(observed[:, index].max()),
                "max_abs_difference_from_upstream": float(np.abs(observed[:, index] - expected[:, index]).max()),
            }
        cases.append({"case": name, "status": "PASS", "samples": int(observed.shape[0]),
                      "channels": channels, "all_values_finite": True})
    report = {"reader": "pinned reg_tests/lib/pass_fail.py", "rtol_magnitude": rtol,
              "atol_magnitude": atol, "output_precision_note": ".outb is quantized; L0 compares full-precision states separately",
              "cases": cases}
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print("UA2/UA3 numerical data and channel metadata: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

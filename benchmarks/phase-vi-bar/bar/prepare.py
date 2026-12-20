#!/usr/bin/env python3
"""Prepare the BAR OLAF sweep in a fresh directory from the project's r-test pin."""
import argparse
import json
from pathlib import Path
import re
import shutil


def replace_field(text, key, value):
    """Change the value preceding the exact OpenFAST label, preserving comments."""
    pattern = rf"^([ \t]*)\S+([ \t]+{re.escape(key)}[ \t]+)"
    text, changes = re.subn(pattern, lambda m: f"{m[1]}{value}{m[2]}", text, flags=re.M)
    if changes != 1:
        raise ValueError(f"Expected one {key} field, found {changes}")
    return text


def make_cases(rtest, output):
    source = rtest / "modules/aerodyn"
    base = source / "ad_BAR_OLAF"
    driver = (base / "ad_driver.dvr").read_text()
    olaf = (base / "OLAF.dat").read_text()
    # Remove the r-test's early-time horizontal grid. OLAF writes this independently
    # of the wake VTK switch and reading an inactive grid row changes parser state.
    olaf = replace_field(olaf, "nGridOut", 0)
    olaf, removed = re.subn(r'^[ \t]*"horiHD"[^\n]*\n', "", olaf, flags=re.M)
    if removed != 1:
        raise ValueError("Expected the pinned ad_BAR_OLAF output grid")
    driver = replace_field(driver, "OutFmt", '"ES24.16E3"')
    driver = replace_field(driver, "OutFileFmt", 1)
    output.mkdir(exist_ok=True, parents=True)
    shutil.copytree(source / "BAR_Baseline", output / "BAR_Baseline")
    cases = {}
    for scale, frames in [(1, False), (2, False), (3, False), (4, False), (2, True)]:
        near, far = 35 * scale, 10 * scale
        end = 6 * scale
        name = "bar-frames" if frames else f"bar-{near+far}"
        case = output / name
        case.mkdir()
        (case / "CMD").write_text("aerodyn_driver ad_driver.dvr\n")
        for filename in ("OpenFAST_BAR_00_AeroDyn.dat", "OpenFAST_BAR_00_InflowFile.dat"):
            shutil.copyfile(base / filename, case / filename)
        (case / "ad_driver.dvr").write_text(replace_field(driver, "TMax", f"{end}.0"))
        wake = olaf
        for key, value in {
            "nNWPanels": near, "nFWPanels": far, "nFWPanelsFree": far,
            "WrVTk": int(frames), "nVTKBlades": 3 if frames else 0,
            "VTKCoord": 1, "VTK_fps": 0.25 if frames else 0,
        }.items():
            wake = replace_field(wake, key, value)
        (case / "OLAF.dat").write_text(wake)
        # FVW_Subs.f90 CountSegments with iDepthStart=1, three blades, 30
        # nodes, no last near-wake shed row, no far-wake shedding or mirror.
        # nNWMax includes one extra lifting-line row. Each far row has two legs.
        cases[name] = {
            "near_panels": near, "far_panels": far, "wake_rows": near + far,
            "full_segments": 3 * (59 * (near + 1) + 2 * far),
            "duration_s": end, "dt_s": 0.1, "steps": 10 * end,
            "vtk": frames, "velocity_method": 2,
        }
    (output / "bar-cases.json").write_text(json.dumps(cases, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rtest", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="Directory for new decks and shared BAR_Baseline")
    args = parser.parse_args()
    make_cases(args.rtest, args.output)

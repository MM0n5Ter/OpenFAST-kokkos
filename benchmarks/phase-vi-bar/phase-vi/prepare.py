#!/usr/bin/env python3
"""Prepare the Phase VI upwind r-test, or a stepped-wind comparison deck."""
import argparse
import math
from pathlib import Path
import re
import shutil

CASE = "UAE_Upwind_Rigid_WRamp_PwrCurve"
RTEST = Path(__file__).resolve().parents[3] / "deps/openfast/reg_tests/r-test"
HOLD_S = 4
STEP_S = 5


def set_value(text, field, value):
    pattern = rf"^([ \t]*)\S+([ \t]+{re.escape(field)}\b)"
    text, count = re.subn(pattern, rf"\g<1>{value}\g<2>", text, flags=re.MULTILINE)
    if count != 1:
        raise ValueError(f"Expected one {field} in the upwind deck, found {count}")
    return text


def stepped_wind(speeds):
    """Join four-second holds by one-second linear transitions."""
    lines = ["! Time(s) Speed(m/s) Dir VertSpeed HorizShear VertShear LinVShear Gust"]
    for i, speed in enumerate(speeds):
        for t in (i * STEP_S, i * STEP_S + HOLD_S):
            lines.append(f"{t} {speed:g} 0 0 0 0 0 0")
    lines.append(f"9999.9 {speeds[-1]:g} 0 0 0 0 0 0")
    return "\n".join(lines) + "\n"


def prepare(destination, rtest, speeds=None):
    source = rtest / "glue-codes/openfast"
    deck = destination / "input"
    if deck.exists() and any(deck.iterdir()):
        raise FileExistsError(f"Choose a fresh destination, found files in {deck}")
    if speeds is not None and (not speeds or any(not math.isfinite(x) or x <= 0 for x in speeds)
                               or any(b <= a for a, b in zip(speeds, speeds[1:]))):
        raise ValueError("Expected strictly increasing positive wind speeds")
    case = deck / CASE
    shared = deck / "UAE_VI"
    case.mkdir(parents=True, exist_ok=True)
    (shared / "Wind").mkdir(parents=True)
    for path in sorted((source / CASE).glob("*.dat")):
        shutil.copyfile(path, case / path.name)
    for path in sorted((source / "UAE_VI").glob("*.dat")):
        shutil.copyfile(path, shared / path.name)
    shutil.copytree(source / "UAE_VI/Airfoils", shared / "Airfoils")
    wind = shared / "Wind/PwrCrv.wnd"
    primary = case / f"{CASE}.fst"
    text = (source / CASE / primary.name).read_text()
    text = set_value(text, "OutFileFmt", 5)
    text = set_value(text, "OutFmt", '"ES25.16E3"')
    if speeds is None:
        shutil.copyfile(source / "UAE_VI/Wind/PwrCrv.wnd", wind)
    else:
        wind.write_text(stepped_wind(speeds))
        text = set_value(text, "TMax", STEP_S * (len(speeds) - 1) + HOLD_S)
        text = set_value(text, "TStart", 0)
        text = set_value(text, "DT_Out", "0.04")
    primary.write_text(text)

    # The original root output is out-of-plane. The flap gauge rotates with
    # blade pitch, so request the blade-frame moment directly for both blades.
    ed = case / f"{CASE}_ElastoDyn.dat"
    content = ed.read_text()
    marker = '"RootMOoP1"'
    if content.count(marker) != 1:
        raise ValueError("Expected RootMOoP1 in the pinned ElastoDyn outputs")
    ed.write_text(content.replace(marker, '"RootMFlp1"\n"RootMFlp2"\n' + marker))
    (deck / "CMD").write_text(f"openfast {CASE}/{primary.name}\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="case directory to receive the input/ tree")
    parser.add_argument("--rtest", type=Path, default=RTEST, help="path to the pinned r-test checkout")
    profiles = parser.add_mutually_exclusive_group()
    profiles.add_argument("--plateaus", action="store_true", help="hold each integer speed from 5 to 25 m/s")
    profiles.add_argument("--speeds", type=float, nargs="+", help="hold these increasing speeds in m/s")
    args = parser.parse_args()
    prepare(args.destination, args.rtest, list(range(5, 26)) if args.plateaus else args.speeds)


if __name__ == "__main__":
    main()

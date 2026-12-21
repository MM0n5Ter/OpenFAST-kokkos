"""Prepare the two pinned OLAF cases in isolated directories."""

import argparse
import re
import shutil
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
UPSTREAM = ROOT / "deps/openfast"
RTEST = UPSTREAM / "reg_tests/r-test"
CASES = {
    "driver": (
        "modules/aerodyn/ad_EllipticalWingInf_OLAF",
        "modules/aerodyn/aerodyn_driver",
        "ad_driver.dvr",
    ),
    "coupled": (
        "glue-codes/openfast/EllipticalWing_OLAF",
        "glue-codes/openfast/openfast",
        "EllipticalWing_OLAF.fst",
    ),
}
BLADE = "Elliptic_AeroDyn_blade_40_cos.dat"
PANELS = (20, 40, 80, 160)


def set_field(path, name, value):
    text, n = re.subn(
        r"(?im)^([ \t]*)\S+([ \t]+" + re.escape(name) + r"\b)",
        lambda m: m[1] + str(value) + m[2],
        path.read_text(),
    )
    if n != 1:
        raise ValueError(f"Expected one {name} in {path}, found {n}")
    path.write_text(text)


def refine(blade, panels):
    # Keep the original twist and section attributes (the drivers use different frames).
    lines = blade.read_text().splitlines()
    row = lines[6].split()
    if len(lines[6:]) != 40 or not all(
        r.split()[1:5] + r.split()[6:] == row[1:5] + row[6:] for r in lines[6:]
    ):
        raise ValueError("Unexpected blade geometry")
    body = []
    for theta in np.linspace(0, np.pi, panels + 1):
        row[0] = f"{2.5 * (1 - np.cos(theta)):.14e}"
        row[5] = f"{max(1.e-5, np.sin(theta)):.14e}"
        body.append("  ".join(row))
    blade.write_text("\n".join(lines[:6] + body) + "\n")
    set_field(blade, "NumBlNds", panels + 1)


def prepare(directory, case, panels=None, kind="precision"):
    source, exe, main = CASES[case]
    directory.mkdir(parents=True)
    for f in (RTEST / source).iterdir():
        if f.suffix in (".dat", ".dvr", ".wnd", ".fst"):
            shutil.copyfile(f, directory / f.name)
    if panels is not None:
        refine(directory / BLADE, panels)
    if kind != "stock" and case == "driver":
        set_field(directory / main, "OutFileFmt", 1)
        set_field(directory / main, "OutFmt", '"ES25.16E3"')
    if kind == "wake":
        # Separate diagnostics; the grids and VTK I/O never enter a timing sample.
        olaf = directory / "Elliptic_OLAF.dat"
        for k, v in [("WrVTk", 1), ("nVTKBlades", 1), ("VTK_fps", '"all"'), ("nGridOut", 1)]:
            set_field(olaf, k, v)
        lines = olaf.read_text().splitlines()
        index = next(i for i, s in enumerate(lines) if s.startswith("GridName"))
        lines.insert(index + 2, "cross 1 900 900 100 0.5 16.5 5 -1.5 6.5 201 98.5 103.5 126")
        olaf.write_text("\n".join(lines) + "\n")
    (directory / "CMD").write_text(f"{Path(exe).name} {main}\n")
    if panels is not None and kind != "diagnostic":
        set_field(directory / "Elliptic_OLAF.dat", "CircSolvRelaxation", "0.05")
    if kind == "zero-core":
        for field in ("WakeRegFactor", "WingRegFactor"):
            set_field(directory / "Elliptic_OLAF.dat", field, "0.0")


def decks():
    """Use the same deck names and order for preparation, execution and offline checks."""
    for case in CASES:
        yield case, "precision", None, "precision"
        yield case, "diagnostic", 160, "diagnostic"
        for n in PANELS:
            yield case, f"p{n}", n, "precision"
        if case == "driver":
            yield case, "wake", None, "wake"
        yield case, "stock", None, "stock"
        for n in PANELS:
            yield case, f"timed-p{n}", n, "stock"
    for n in PANELS:
        yield "coupled", f"zero-core-{n}", n, "zero-core"


def prepare_all(root):
    root.mkdir(parents=True, exist_ok=False)
    for case, grid, panels, kind in decks():
        prepare(root / case / grid / "input", case, panels, kind)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="New directory for the input decks")
    prepare_all(parser.parse_args().destination)

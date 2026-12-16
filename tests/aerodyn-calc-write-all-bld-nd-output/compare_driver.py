"""Compare high-precision AeroDyn driver output for four nodal paths."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess

CASES = ("ad_BAR_SineMotion_UA4_DBEMT3", "ad_MHK_RM1_Fixed", "ad_B1n2_OLAF", "ad_MultipleHAWT")


def stage(source, dest):
    ignored = shutil.ignore_patterns("*.out", "*.outb", "*.log", "*.html", "vtk", "vtk_fvw")
    for folder, names in [("glue-codes/openfast", ("5MW_Baseline", "AWT27")),
                          ("modules/aerodyn", ("BAR_Baseline", *CASES))]:
        for name in names:
            shutil.copytree(source / folder / name, dest / folder / name, ignore=ignored)


def enable_mhk(folder):
    if folder.name == "ad_MHK_RM1_Fixed":
        inp = folder / "MHK_RM1_Fixed_AeroDyn.dat"
        # The stock nodal list is empty, so explicitly exercise buoyancy.
        text, n = re.subn(r'(?m)^([^\n]*OutList_Nodal[^\n]*\n)', r'\1"Fbxi"\n"Mbya"\n"VRel"\n', inp.read_text())
        if n != 1:
            raise ValueError(f"Missing nodal list in {inp}")
        inp.write_text(text)


def run(build, folder):
    deck = folder / "ad_driver.dvr"
    data, fmt = re.subn(rb'(?m)^([ \t]*)"[^"\r\n]+"(?=[ \t]+OutFmt\b)', rb'\g<1>"ES26.17E3"', deck.read_bytes())
    data, kind = re.subn(rb'(?m)^([ \t]*)2(?=[ \t]+OutFileFmt\b)', rb'\g<1>1', data)
    if fmt != 1 or kind != 1:
        raise ValueError(f"Unexpected output format in {deck}")
    deck.write_bytes(data)
    enable_mhk(folder)
    exe = build / "modules/aerodyn/aerodyn_driver.exe"
    env = dict(os.environ, OPENBLAS_NUM_THREADS="1", OMP_NUM_THREADS="4", OMP_DYNAMIC="FALSE")
    with (folder / "driver.log").open("wb") as stream:
        subprocess.run([exe if exe.exists() else exe.with_suffix(""), deck.name], cwd=folder, env=env,
                       stdout=stream, stderr=subprocess.STDOUT, check=True)
    result = {}
    for path in folder.glob("ad_driver*.out"):
        lines = path.read_bytes().splitlines()
        header = next(i for i, row in enumerate(lines) if row.split()[:1] == [b"Time"])
        rows = lines[header:]
        if len(rows) < 3 or b"AB1N" not in rows[0] or any(b"*" in row for row in rows[2:]):
            raise ValueError(f"Missing nodal values or output overflow in {path}")
        result[path.name] = rows
    if len(result) != (2 if folder.name == "ad_MultipleHAWT" else 1):
        raise ValueError(f"Missing driver output in {folder}")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("rtest", "pin", "overlay", "destination"):
        parser.add_argument(name, type=lambda p: Path(p).resolve())
    parser.add_argument("--control", type=lambda p: Path(p).resolve(),
                        help="Same overlay driver linked against the original nodal object")
    args = parser.parse_args()
    expected = {}
    args.destination.mkdir(parents=True)
    variants = [("pin", args.pin), ("overlay", args.overlay)]
    if args.control:
        variants.append(("control", args.control))
    olaf = None
    for label, build in variants:
        dest = args.destination / label
        stage(args.rtest, dest)
        for case in CASES:
            actual = run(build, dest / "modules/aerodyn" / case)
            if label == "pin":
                expected[case] = actual
            elif case == "ad_B1n2_OLAF" and args.control:
                if label == "overlay":
                    olaf = actual
                elif actual != olaf:
                    raise ValueError("OLAF changed relative to the original nodal object in the same driver")
                if expected[case] != actual:
                    print(label, "OLAF differs from the pin. Checking against the same-driver control.")
            elif expected[case] != actual:
                raise ValueError(f"{case} differs from the pin in {label}")
            print(label, case, {key: len(rows)-2 for key, rows in actual.items()}, flush=True)


if __name__ == "__main__":
    main()

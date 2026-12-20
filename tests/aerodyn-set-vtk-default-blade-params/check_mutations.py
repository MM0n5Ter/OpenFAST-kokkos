"""Check that the Serial R8 L0 catches changes to the C++ section builder."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
p = argparse.ArgumentParser(description=__doc__)
p.add_argument("build", type=Path)
p.add_argument("destination", type=Path)
p.add_argument("--repo", type=Path, default=here.parents[1])
args = p.parse_args()
source = (args.repo/"src/modules/kokkos/src"/here.name/"vtk_blade.cpp").read_text()
cases = [
    ("axes", "std::atan2(y, x)", "std::atan2(x, y)"),
    ("tie", "radius <= cylinder", "radius < cylinder"),
    ("index", "radius <= cylinder", "i < 3"),
    ("chord", "if (chords)", "if (false)"),
    ("index1", "chords[i]", "chords[0]"),
    ("round", "point[0] - root[0]", "float(point[0]) - float(root[0])"),
    ("write", "j < points", "j < points - 1"),
    ("pitch", "xc[j] - pitch", "float(xc[j]) - pitch"),
]


def check(case):
    label, old, new = case
    if old not in source:
        raise ValueError(old)
    dest = args.destination/label
    dest.mkdir(parents=True)
    temp = dest/"mutant.cpp"
    temp.write_text(source.replace(old, new, 1))
    cmd = [sys.executable, here/"run_l0.py", args.build, dest/"run",
           "--repo", args.repo, "--candidate", temp]
    result = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    (dest/"result.log").write_text(result.stdout)
    if result.returncode == 0 or "ERROR STOP coordinate bits" not in result.stdout:
        raise RuntimeError(f"see {dest}/result.log")
    print(label, next(s for s in result.stdout.splitlines() if s.startswith("V") and s[1:3].isdigit() and "filled" not in s))


with ThreadPoolExecutor(max_workers=3) as pool:
    list(pool.map(check, cases))

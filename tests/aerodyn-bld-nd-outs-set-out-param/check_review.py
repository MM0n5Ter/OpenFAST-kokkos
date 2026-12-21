"""Inspect GNU CPU artifacts offline. No simulation is launched."""
import argparse
from collections import defaultdict
import csv
from pathlib import Path
import re
from statistics import median
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"aerodyn-set-vtk-default-blade-params"))
from check_api import definitions, compare, exports


def nodal(path):
    found = [(kind, name) for kind, name in definitions(path) if name.startswith("__aerodyn_allbldndouts_io_MOD_")]
    if len(found) != 4:
        raise ValueError(f"unexpected nodal symbol count for {path}")
    return found


def inspect(root, review, builds):
    for config in ("r4", "r8", "omp"):
        for mode in ("on","off"):
            compare(nodal, root/config/"candidate.o", root/f"{mode}-{config}/candidate.o")
    for label, config in (("r4","r4"),("off-a5","r8"),("fomp","omp"),("dll","r8")):
        pin = builds/("openfast-pin-"+config)/"modules/aerodyn/libaerodynlib.a"
        compare(nodal, pin, review/label/"libaerodynlib.a")
    for dll in ("modules/aerodyn/libaerodyn_inflow_c_binding.dll","modules/openfast-library/libopenfastlib.dll"):
        compare(exports, builds/"openfast-pin-r8"/dll, review/"dll"/dll)
    compare(definitions, builds/"openfast-pin-r8/modules/aerodyn/libaerodynlib.a", review/"off-a5/libaerodynlib.a")


def coverage(path):
    edges = defaultdict(list)
    lines = {}
    line = None
    for row in path.read_text().splitlines():
        hit = re.match(r"\s*([\d*#=-]+):\s*(\d+):",row)
        if hit:
            line = int(hit[2])
            if 1437 <= line <= 1660 and hit[1] != "-":
                lines[line] = int(hit[1].rstrip("*")) if hit[1][0].isdigit() else 0
        elif line in lines and row.startswith("branch"):
            taken = re.search(r"taken (\d+)",row)
            edges[line].append(int(taken[1]) if taken else 0)
    if not lines or not all(lines.values()):
        raise ValueError("missing executable lines")
    for guard in (1548,1576,1589,1601,1619,1628,1634,1640,1641):
        if len(edges[guard]) != 2 or min(edges[guard]) <= 0:
            raise ValueError(f"uncovered guard {guard}")
    print("helper lines",len(lines),"calls",lines[1437],"edges taken",
          sum(bool(v) for e in edges.values() for v in e),"of",sum(map(len,edges.values())))
    print("partially taken", [line for line,e in edges.items() if 0 in e])


def timing(path):
    with path.open() as f:
        rows = list(csv.DictReader(f))
    if len(rows)!=10:
        raise ValueError("incomplete timing")
    base, port = [median(float(r[k]) for r in rows) for k in ("pin_ns","on_ns")]
    print("median ns",base,port,"ratio",port/base)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("root","review","builds"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    coverage(args.review/"coverage/oracle.f90.gcov")
    timing(args.review/"time/time.csv")
    inspect(args.root,args.review,args.builds)

"""Read saved CPU artifacts without launching simulations or rerunning timings."""
import csv
from pathlib import Path
import re
from statistics import median
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/"aerodyn-bld-nd-outs-set-out-param"))
from check_system import check


def branches(path, function, calls):
    pattern = rf"^function \S*{function}\S* called {calls} returned 100% blocks executed 100%$"
    pieces = re.split(r"(?=^function )", path.read_text(), flags=re.M)
    body, = [piece for piece in pieces if re.match(pattern, piece, re.M)]
    edges = re.findall(r"^branch .*", body, re.M)
    if any(not re.search(r"taken [1-9]", edge) for edge in edges):
        raise ValueError((path, function, edges))
    return len(edges)


def coverage(root, out):
    rows = []
    for config in ("r4", "r8", "omp"):
        folder = root/("array-"+config)
        log = (folder/"run.log").read_text().split()
        if log != ("1 1 5 2 1 5 3 1 5 4 1 5 5 -2 2 PASS array cases=5").split():
            raise ValueError(folder)
        pin = folder/"AeroDyn_IO_ref.f90.gcov"
        on = folder/"AeroDyn_IO.f90.gcov"
        cpp = folder/"cant_angle.cpp.gcov"
        branches(pin, "dfdxoflagrangeinterpolant", 25)
        branches(cpp, "derivative", 25)
        branches(cpp, "ofk_cant_slopes_r4" if config=="r4" else "ofk_cant_slopes_r8", 5)
        counts = [branches(pin, "setcantangle", 5), branches(on, "setcantangle", 5),
                  branches(cpp, "slopesI", 5)]
        if min(counts) == 0:
            raise ValueError(folder)
        rows.append([config, 5, *counts])
    print(rows)
    with (out/"array-coverage.csv").open("x", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["config", "pairs", "pin_edges_hit", "on_fortran_edges_hit", "cpp_edges_hit"])
        writer.writerows(rows)


def timings(root, out):
    for filename, target, key, groups, count in (
        ("setup.csv", "setup-times.csv", "nodes", ["3", "17", "51", "101", "1001"], 10),
        ("pairs.csv", "driver-pairs.csv", "case", ["helix", "multiple"], 20),
    ):
        path = root/"timing"/filename
        with path.open() as f:
            records = list(csv.DictReader(f))
        if len(records) != len(groups)*count:
            raise ValueError(path)
        for name in groups:
            rows = [r for r in records if r[key]==name]
            if [int(r.get("batch") or r["pair"]) for r in rows] != list(range(1, count+1)):
                raise ValueError(name)
            pin, on = [[float(r[side+("_ms" if key=="case" else "_ns")]) for r in rows]
                       for side in ("pin", "on")]
            if min(pin+on)<=0:
                raise ValueError(name)
            ratios = [b/a for a,b in zip(pin,on)]
            if key=="case" and ratios != [float(r["ratio"]) for r in rows]:
                raise ValueError("incorrect ratio")
            print(name, median(pin), median(on), median(ratios), sum(x>1.10 for x in ratios))
        with (out/target).open("x", newline="") as f:
            f.write(path.read_text())


def system(primary, root, out):
    run = root/"system"
    for path in (run/"det").glob("*/*/angles.bin"):
        if path.read_bytes() != (root/"pin-r8/angles.bin").read_bytes():
            raise ValueError(path)
    check(primary/"build-bemt-full-resume", HERE.parents[1]/"build-nodes/system",
          run, out/"cpu-r6.csv", "angles.bin")
    with (out/"cpu-r7.csv").open("x", newline="") as f:
        f.write((run/"det/hashes.csv").read_text())


if __name__ == "__main__":
    primary, root, out = (Path(v).resolve() for v in sys.argv[1:4])
    for job in sys.argv[4:]:
        if job=="system":
            system(primary, root, out)
        else:
            {"coverage": coverage, "timings": timings}[job](root, out)

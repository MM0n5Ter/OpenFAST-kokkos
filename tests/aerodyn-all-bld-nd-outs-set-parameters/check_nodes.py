"""Audit saved CPU results without launching a simulation."""
import argparse
import csv
from hashlib import sha256
from pathlib import Path
import re
from statistics import median
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE),str(HERE.parent/"aerodyn-bld-nd-outs-set-out-param")]
from run_nodes import cases
from check_review import compare, exports, nodal
from review_cpu import saved


def coverage(path, symbol):
    data = path.read_text().splitlines()
    first = next(i for i,line in enumerate(data) if line.startswith("function ") and symbol+" called " in line)
    lines,edges = {},{}
    for row in data[first+1:]:
        if row.startswith("function "):
            break
        hit = re.match(r"\s*([0-9*#=-]+):\s*(\d+):",row)
        if hit:
            line = int(hit[2])
            if hit[1]!="-":
                lines[line] = int(hit[1].rstrip("*")) if hit[1][0].isdigit() else 0
        branch = re.match(r"branch\s+(\d+) (?:taken (\d+)|never executed)",row)
        if branch:
            edges[line,int(branch[1])] = int(branch[2] or 0)
    if not lines or not edges:
        raise ValueError(symbol)
    print(data[first], "lines",sum(v>0 for v in lines.values()),len(lines),
          "edges",sum(v>0 for v in edges.values()),len(edges),"uncovered",sorted({k[0] for k,v in edges.items() if not v}))
    if symbol.startswith("ofk_") and (not all(lines.values()) or not all(edges.values())):
        raise ValueError(symbol)


def audit(root, prior, base, out):
    configs = ("r4","r8","omp")
    records = list(cases())
    expected = b"".join(r[2] for r in records)
    if not expected:
        raise ValueError("empty oracle")
    rows = []
    for config in configs:
        pin = root/("pin-"+config)
        for mode in ("pin","on","off"):
            folder = root/f"{mode}-{config}"
            data = (folder/"nodes.bin").read_bytes()
            if data!=expected or (folder/"cases.bin").read_bytes()!=(pin/"cases.bin").read_bytes():
                raise ValueError(folder)
            rows.append([mode,config,len(records),len(data),sha256(data).hexdigest()])
            if mode!="pin":
                compare(nodal,prior/folder.name/"candidate.o",folder/"candidate.o")
                mod = Path("aerodyn_allbldndouts_io.mod")
                if (prior/folder.name/mod).read_bytes()!=(folder/mod).read_bytes():
                    raise ValueError(f"previous module differs in {folder}")
    for dll in ("modules/aerodyn/libaerodyn_inflow_c_binding.dll","modules/openfast-library/libopenfastlib.dll"):
        compare(exports,base/"pin"/dll,root/"drivers/r8"/dll)
    for mode in ("strict","fast"):
        for case in ("ad_B1n2_OLAF","ad_MultipleHAWT","ad_MHK_RM1_Fixed"):
            if saved(root/"drivers"/mode/case)!=saved(prior/"drivers"/mode/case):
                raise ValueError(f"{mode} changed {case}")
    for fn in ("oracle.f90","AeroDyn_AllBldNdOuts_IO.f90"):
        coverage(root/"coverage"/(fn+".gcov"),"_MOD_allbldndouts_setparameters")
    for name in ("ofk_nodal_all_nodes","ofk_nodal_check_nodes"):
        coverage(root/"coverage/nodal_output.cpp.gcov",name)
    with (root/"time/time.csv").open() as src:
        batches = list(csv.DictReader(src))
    if len(batches)!=10:
        raise ValueError("incomplete setup timing")
    print("setup median ns",*[median(float(r[k]) for r in batches) for k in ("pin_ns","on_ns")])
    with out.open("x",newline="") as stream:
        writer = csv.writer(stream,lineterminator="\n")
        writer.writerow(["mode","config","pairs","bytes","sha256"])
        writer.writerows(rows)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("root","prior","base","out"):
        parser.add_argument(key,type=Path)
    audit(**vars(parser.parse_args()))

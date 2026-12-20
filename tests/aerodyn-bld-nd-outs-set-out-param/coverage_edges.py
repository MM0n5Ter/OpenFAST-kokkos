"""Add zero-length message probes to a fresh instrumented pin, preserving the public campaign."""
from pathlib import Path
from contextlib import redirect_stdout
import argparse
import subprocess
import sys
import re

sys.path.insert(0,str(Path(__file__).resolve().parent))
from run_selection import audit, build_parts, MODULE, ints, predict, verify


def edges(path):
    result = {}
    line = 0
    for row in path.read_text().splitlines():
        m = re.match(r"\s*[\d*#=-]+:\s*(\d+):",row)
        if m:
            line = int(m[1])
        branch = re.match(r"branch\s+(\d+) (?:taken (\d+)|never executed)",row)
        if branch and 1437 <= line <= 1660:
            result[line,int(branch[1])] = int(branch[2] or 0)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("build","l0","output"):
        parser.add_argument(key,type=Path)
    args = parser.parse_args()
    pin,fc,flags,libs = build_parts(args.build.resolve())
    prev, dest = args.l0.resolve()/"on-r8", args.output.resolve()
    original = args.l0.resolve()/"review/coverage"
    dest.mkdir(parents=True)
    with (dest/"table.txt").open("x") as report, redirect_stdout(report):
        names,ids,units = audit(pin/f"modules/aerodyn/src/{MODULE}.f90")
    table = dict(zip(names,zip(ids,units)))
    records = [(name,*predict(table,req,False,width=0)) for name,req in
               [("empty_ok",["Alpha"]),("empty_severe",["-FBN"]),("empty_fatal",["BAD","MM"])]]
    (dest/"cases.bin").write_bytes(ints(len(records))+b"".join(row[1] for row in records))
    if (prev/"oracle.f90").read_bytes()!=(original/"oracle.f90").read_bytes():
        raise ValueError("reference changed")
    (dest/"oracle.f90").write_bytes((prev/"oracle.f90").read_bytes())
    def run(*cmd):
        subprocess.run(cmd,cwd=dest,check=True)
    run(fc,*flags,"-O0","-g","--coverage","-c","oracle.f90","-o","oracle.o")
    run(fc,*flags,"-Wl,--stack,33554432","--coverage",prev/"caller.o","oracle.o",prev/"candidate.o",
        prev/"nodal.o",prev/"lookup.o","-lstdc++",*libs,"-o","edges.exe")
    run(dest/"edges.exe")
    verify(dest,records)
    run("gcov","-b","-c","oracle.gcno")
    base,extra = [edges(folder/"oracle.f90.gcov") for folder in (original,dest)]
    if len(base)!=46 or base.keys()!=extra.keys():
        raise ValueError("inconsistent gcov maps")
    print("added",sorted(k for k in base if not base[k] and extra[k]))
    print("uncovered",sorted(k for k in base if not base[k]+extra[k]))


if __name__=="__main__":
    main()

"""Export evidence from existing BEMT output radius runs without invoking solvers."""
import csv
from hashlib import sha256
from pathlib import Path
import re
from statistics import median
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE.parent/d) for d in
                ("aerodyn-bld-nd-outs-set-out-param","aerodyn-set-cant-angle")]
from check_system import check
sys.path.insert(0,str(HERE))
from capture_bemt import records, payload
from run_cant import check_api


def write(path, columns, rows):
    with path.open("x", newline="") as f:
        writer = csv.writer(f,lineterminator="\n")
        writer.writerow(columns.split())
        writer.writerows(rows)


def off(path):
    text = sp.check_output(["cpp","-P","-traditional-cpp",path],text=True)
    return [s.strip() for s in text.splitlines() if s.strip() and not s.lstrip().startswith("!")]


def routine(lines):
    start = next(i for i,s in enumerate(lines) if s.startswith("if (p%NumBlades == 0) then"))
    return lines[start:lines.index("omega = Calc_Omega(u)",start)+1]


def direct(primary, root, out):
    src = "modules/aerodyn/src/AeroDyn_IO.f90"
    actual = off(ROOT/"src"/src)
    if actual!=off(root/"before.f90") or routine(actual)!=routine(off(primary/"deps/openfast"/src)):
        raise ValueError("changed OFF code")
    rows = []
    for cfg in ("r4","r8","omp"):
        reference = (root/("pin-"+cfg)/"radius.bin").read_bytes()
        if len(reference)!=406*3*(4 if cfg=="r4" else 8):
            raise ValueError("unexpected length")
        for mode in ("pin","on","off"):
            dest = root/(mode+"-"+cfg)
            if mode=="off" and root.name=="build-bemt-radius-simd":
                dest = ROOT/"build-bemt-radius"/dest.name
            data = (dest/"radius.bin").read_bytes()
            if not data or data!=reference:
                raise ValueError(dest)
            if mode!="pin":
                old = ROOT/"build-rotor-scalars"/dest.name
                check_api(old,dest)
                if (old/"aerodyn_io.mod").read_bytes()!=(dest/"aerodyn_io.mod").read_bytes():
                    raise ValueError("module changed")
            rows.append([cfg,mode,406,len(data),sha256(data).hexdigest()])
    cov = root/"coverage-r8"
    if (cov/"radius.bin").read_bytes()!=(root/"pin-r8/radius.bin").read_bytes():
        raise ValueError("gcov stream")
    if not re.search(r"radius 3.*AllOuts",(root/"control-r8/run.log").read_text()):
        raise ValueError("missed control")
    write(out/"results.csv","config mode pairs bytes sha256",rows)


def coverage(root, out):
    def read(folder, file, symbol):
        text = (root/folder/(file+".gcov")).read_text()
        blocks = re.split("(?=^function )",text,flags=re.M)
        body, = [b for b in blocks if b.startswith("function ") and symbol in b.splitlines()[0]]
        if file.endswith(".f90"):
            start = body.rindex("\n",0,body.index("if (p%NumBlades == 0) then"))
            body = body[start:body.index("\n",body.index("omega = Calc_Omega(u)"))]
        lines, edges = {}, {}
        for line in body.splitlines():
            m = re.match(r"^\s*([0-9#*]+):\s*([0-9]+):",line)
            if m:
                number = int(m[2])
                lines[number] = "#" not in m[1]
            elif line.startswith("branch "):
                key = (number, int(line.split()[1]))
                if key in edges:
                    raise ValueError(key)
                edges[key] = bool(re.search("taken [1-9]",line))
        return lines,edges
    rows = []
    routines = [(file,"_MOD_calc_writeoutput") for file in ("AeroDyn_IO_ref.f90","AeroDyn_IO.f90")]
    routines += [("calc_write_output.cpp",name) for name in ("bemt_radiusId","ofk_output_bemt_radius_r8")]
    for file,symbol in routines:
        lines,edges = read("coverage-r8",file,symbol)
        if not lines or not all(lines.values()) or not all(edges.values()):
            raise ValueError((symbol,lines,edges))
        rows.append([file,symbol,sum(lines.values()),len(lines),sum(edges.values()),len(edges)])
    write(out/"coverage.csv","file symbol lines_hit lines_total edges_hit edges_total",rows)


def capture(primary,root,out):
    rows = []
    for cfg in ("r4","r8","omp"):
        dest = root/("capture-"+cfg)
        reference = payload(primary/"build-vtk-r5"/cfg/"mhk/pin/ad_driver.outb")
        for label in ("pin_trace","on_trace","on"):
            if payload(dest/label/"ad_driver.outb")!=reference:
                raise ValueError(dest/label)
        data = (dest/"pin_trace/trace.bin").read_bytes()
        calls = list(records(data,cfg))
        if len(calls)!=3 or data!=(dest/"on_trace/trace.bin").read_bytes():
            raise ValueError(dest)
        for i,(n,b,t,r,record) in enumerate(calls,1):
            rows.append([cfg,i,n,b,t,r,sha256(record).hexdigest()])
    write(out/"r5.csv","config call nodes blades sample maximum sha256",rows)


def system(primary, root, out):
    run = root/"system"
    check(primary/"build-bemt-full-resume",ROOT/"build-rotor-scalars/system",run,out/"cpu-r6.csv","radius.bin")
    for path in (run/"det").glob("*/*/radius.bin"):
        if path.read_bytes()!=(root/"pin-r8/radius.bin").read_bytes():
            raise ValueError(path)
    with (out/"cpu-r7.csv").open("x",newline="") as stream:
        stream.write((run/"det/hashes.csv").read_text())


def timing(primary,root,out):
    path = root/"timing/pairs.csv"
    with path.open() as stream:
        rows = list(csv.DictReader(stream))
    if [(r["case"],int(r["pair"])) for r in rows]!=[("mhk",i) for i in range(1,21)]:
        raise ValueError(path)
    reference = payload(primary/"build-vtk-r5/omp/mhk/pin/ad_driver.outb")
    for pair in range(21):
        for side in range(2):
            binary = root/"timing"/f"mhk-{pair}-{side}"/"ad_driver.outb"
            if payload(binary)!=reference:
                raise ValueError(binary)
    a,b = [[float(r[k]) for r in rows] for k in ("pin_ms","on_ms")]
    ratios = [y/x for x,y in zip(a,b)]
    if ratios!=[float(r["ratio"]) for r in rows]:
        raise ValueError("recorded ratio")
    print("mhk",median(a),median(b),median(ratios),sum(x>1.1 for x in ratios))
    with (out/"driver-pairs.csv").open("x",newline="") as stream:
        stream.write(path.read_text())


def kernel(root,out):
    path = root/"kernel/kernel.csv"
    with path.open() as stream:
        rows = list(csv.DictReader(stream))
    if len(rows)!=72:
        raise ValueError(path)
    for n in (3,17,32,51,101,1001):
        subset = [r for r in rows if int(r["nodes"])==n]
        if [int(r["pair"]) for r in subset]!=list(range(1,13)):
            raise ValueError(n)
        a,b = [[float(r[k]) for r in subset] for k in ("pin_ns","on_ns")]
        print(n,median(a),median(b),median(y/x for x,y in zip(a,b)))
    with (out/"kernel.csv").open("x",newline="") as stream:
        stream.write(path.read_text())


if __name__=="__main__":
    primary,root,out = (Path(s).resolve() for s in sys.argv[1:4])
    for job in sys.argv[4:]:
        if job in ("kernel","coverage"):
            {"kernel":kernel,"coverage":coverage}[job](root,out)
        else:
            {"capture":capture,"direct":direct,"system":system,"timing":timing}[job](primary,root,out)

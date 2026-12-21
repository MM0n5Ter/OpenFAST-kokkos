"""Export evidence from existing hub wind and blade power runs without invoking solvers."""
import csv
from hashlib import sha256
from pathlib import Path
import re
from statistics import median
import struct
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE.parent/d) for d in
                ("aerodyn-bld-nd-outs-set-out-param","aerodyn-set-cant-angle")]
from check_system import check
sys.path.insert(0,str(HERE))
from time_cant import outputs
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
    start = next(i for i,s in enumerate(lines) if s.startswith("m%AllOuts( RtArea  ) = pi * rmax**2"))
    return lines[start:lines.index("m%AllOuts( BAeroMzi(k) ) = m%HubLoad%moment(3,1)",start)+1]


def direct(primary, root, out):
    src = "modules/aerodyn/src/AeroDyn_IO.f90"
    actual = off(ROOT/"src"/src)
    if actual!=off(root/"before.f90") or routine(actual)!=routine(off(primary/"deps/openfast"/src)):
        raise ValueError("changed OFF code")
    rows = []
    for cfg in ("r4","r8","omp"):
        reference = (root/("pin-"+cfg)/"power.bin").read_bytes()
        if len(reference)!=408*7*(4 if cfg=="r4" else 8):
            raise ValueError("unexpected length")
        for mode in ("pin","on","off"):
            dest = root/(mode+"-"+cfg)
            data = (dest/"power.bin").read_bytes()
            if not data or data!=reference:
                raise ValueError(dest)
            if mode!="pin":
                old = ROOT/"build-rotor-loads"/dest.name
                check_api(old,dest)
                if (old/"aerodyn_io.mod").read_bytes()!=(dest/"aerodyn_io.mod").read_bytes():
                    raise ValueError("module changed")
            rows.append([cfg,mode,408,len(data),sha256(data).hexdigest()])
    for mode in ("inlinecov","releasecov"):
        if (root/(mode+"-r8")/"power.bin").read_bytes()!=(root/"pin-r8/power.bin").read_bytes():
            raise ValueError(mode)
    if not re.search(r"power 1.*AllOuts",(root/"control-r8/run.log").read_text()):
        raise ValueError("missed control")
    write(out/"results.csv","config mode pairs bytes sha256",rows)


def coverage(root, out):
    def read(folder, file, symbol):
        text = (root/folder/(file+".gcov")).read_text()
        blocks = re.split("(?=^function )",text,flags=re.M)
        body, = [b for b in blocks if b.startswith("function ") and symbol in b.splitlines()[0]]
        if file.endswith(".f90"):
            start = body.rindex("\n",0,body.index("m%AllOuts( RtArea  ) = pi * rmax**2"))
            body = body[start:body.index("\n",body.index("m%AllOuts( BAeroMzi(k) ) = m%HubLoad%moment(3,1)"))]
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
    routines = [(file,"calc_writeoutput_ad.") for file in ("AeroDyn_IO_ref.f90","AeroDyn_IO.f90")]
    routines += [("calc_write_output.cpp",name) for name in ("hub_componentId","ofk_output_hub_wind_r8","ofk_output_blade_power_r8")]
    for mode in ("inlinecov","releasecov"):
        for file,symbol in routines:
            lines,edges = read(mode+"-r8",file,symbol)
            missed = [key for key,covered in edges.items() if not covered]
            if missed:
                print(mode,file,"uncovered edges",missed)
            if not lines or not all(lines.values()) or missed and "_ref" not in file:
                raise ValueError((symbol,lines,edges))
            rows.append([mode,file,symbol,sum(lines.values()),len(lines),sum(edges.values()),len(edges)])
    write(out/"coverage.csv","mode file symbol lines_hit lines_total edges_hit edges_total",rows)


def capture(root,out):
    rows = []
    for cfg in ("r4","r8","omp"):
        dest = root/("capture-"+cfg)
        ref = outputs(ROOT/"build-cant"/("replay-"+cfg)/"pin")
        if len(ref)!=1 or any(outputs(dest/label)!=ref for label in ("pin_trace","on_trace","on")):
            raise ValueError(dest)
        data = (dest/"pin_trace/trace.bin").read_bytes()
        kind = "f" if cfg=="r4" else "d"
        fmt = struct.Struct("<9d6"+kind+3*("i5"+kind))
        if len(data)!=3*fmt.size or data!=(dest/"on_trace/trace.bin").read_bytes():
            raise ValueError(dest)
        for i in range(3):
            record = data[i*fmt.size:(i+1)*fmt.size]
            values = fmt.unpack(record)
            if values[15::6]!=(1,2,3):
                raise ValueError("blade order")
            rows.append([cfg,1+i,*values[12:15],*values[20::6],sha256(record).hexdigest()])
    write(out/"r5.csv","config call vx vy vz p1 p2 p3 sha256",rows)


def kernels(root,out):
    path = root/"timing/kernel.csv"
    with path.open() as stream:
        data = list(csv.DictReader(stream))
    if len(data)!=32:
        raise ValueError(path)
    for name in ("wind","power"):
        rows = [r for r in data if r["kernel"]==name]
        if [int(r["pair"]) for r in rows]!=list(range(1,17)):
            raise ValueError(name)
        a,b = [[float(r[k]) for r in rows] for k in ("pin_ns","on_ns")]
        print(name,median(a),median(b),median(y/x for x,y in zip(a,b)))
    with (out/"kernel.csv").open("x",newline="") as stream:
        stream.write(path.read_text())


def system(primary, root, out):
    run = root/"system"
    check(primary/"build-bemt-full-resume",ROOT/"build-rotor-loads/system",run,out/"cpu-r6.csv","power.bin")
    for path in (run/"det").glob("*/*/power.bin"):
        if path.read_bytes()!=(root/"pin-r8/power.bin").read_bytes():
            raise ValueError(path)
    with (out/"cpu-r7.csv").open("x",newline="") as stream:
        stream.write((run/"det/hashes.csv").read_text())


def timing(root, out):
    path = root/"timing/pairs.csv"
    with path.open() as stream:
        data = list(csv.DictReader(stream))
    if len(data)!=40:
        raise ValueError(path)
    for name in ("helix","multiple"):
        rows = [r for r in data if r["case"]==name]
        if [int(r["pair"]) for r in rows]!=list(range(1,21)):
            raise ValueError(name)
        a,b = [[float(r[k]) for r in rows] for k in ("pin_ms","on_ms")]
        ratios = [y/x for x,y in zip(a,b)]
        if ratios!=[float(r["ratio"]) for r in rows]:
            raise ValueError("recorded ratio")
        print(name,median(a),median(b),median(ratios),sum(x>1.1 for x in ratios))
    with (out/"driver-pairs.csv").open("x",newline="") as stream:
        stream.write(path.read_text())


if __name__=="__main__":
    primary,root,out = (Path(s).resolve() for s in sys.argv[1:4])
    for job in sys.argv[4:]:
        if job in ("timing","coverage","capture","kernels"):
            {"timing":timing,"coverage":coverage,"capture":capture,"kernels":kernels}[job](root,out)
        else:
            {"direct":direct,"system":system}[job](primary,root,out)

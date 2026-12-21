"""Export evidence from existing rotor scalar runs without invoking solvers."""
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
    start = next(i for i,s in enumerate(lines) if s.startswith("PURE REAL(ReKi) FUNCTION Calc_Omega"))
    return lines[start:lines.index("END FUNCTION Calc_Chi0",start)+1]


def direct(primary, root, out):
    src = "modules/aerodyn/src/AeroDyn_IO.f90"
    actual = off(ROOT/"src"/src)
    if actual!=off(root/"before.f90") or routine(actual)!=routine(off(primary/"deps/openfast"/src)):
        raise ValueError("changed OFF code")
    rows = []
    for cfg in ("r4","r8","omp"):
        reference = (root/("pin-"+cfg)/"scalars.bin").read_bytes()
        if len(reference)!=40000*(4 if cfg=="r4" else 8):
            raise ValueError("unexpected length")
        for mode in ("pin","on","off"):
            dest = root/(mode+"-"+cfg)
            data = (dest/"scalars.bin").read_bytes()
            if not data or data!=reference:
                raise ValueError(dest)
            if mode!="pin":
                old = ROOT/"build-radius"/dest.name
                check_api(old,dest)
                if mode=="off" and (old/"aerodyn_io.mod").read_bytes()!=(dest/"aerodyn_io.mod").read_bytes():
                    raise ValueError("module changed")
            rows.append([cfg,mode,20000,len(data),sha256(data).hexdigest()])
    cov = root/"coverage-r8"
    if (cov/"scalars.bin").read_bytes()!=(root/"pin-r8/scalars.bin").read_bytes():
        raise ValueError("gcov stream")
    if not re.search(r"mismatches_speed_skew_narrowed,20000,0,0",(root/"control-r8/run.log").read_text()):
        raise ValueError("missed control")
    write(out/"results.csv","config mode pairs bytes sha256",rows)


def coverage(root, out):
    def read(folder, file, symbol):
        text = (root/folder/(file+".gcov")).read_text()
        blocks = re.split("(?=^function )",text,flags=re.M)
        body, = [b for b in blocks if b.startswith("function ") and symbol in b.splitlines()[0]]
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
    routines = [(file,"_MOD_calc_"+name) for file in ("AeroDyn_IO_ref.f90","AeroDyn_IO.f90")
                for name in ("omega","chi0")]
    routines += [("calc_write_output.cpp",name) for name in
                 ("rotor_speedId","rotor_skewId","ofk_output_speed_r8","ofk_output_skew_r8")]
    for file,symbol in routines:
        lines,edges = read("coverage-r8",file,symbol)
        if not lines or not all(lines.values()) or not all(edges.values()):
            raise ValueError((symbol,lines,edges))
        rows.append([file,symbol,sum(lines.values()),len(lines),sum(edges.values()),len(edges)])
    write(out/"coverage.csv","file symbol lines_hit lines_total edges_hit edges_total",rows)


def capture(root, out,deck="capture"):
    rows = []
    for cfg in ("r4","r8","omp"):
        dest = root/(deck+"-"+cfg)
        reference = outputs(ROOT/"build-cant"/("replay-"+cfg)/"pin")
        if deck=="yaw":
            reference = outputs(dest/"pin_trace")
        if len(reference)!=1 or any(outputs(dest/label)!=reference for label in ("pin_trace","on_trace","on")):
            raise ValueError(cfg)
        data = (dest/"pin_trace/trace.bin").read_bytes()
        length = 72+10*(4 if cfg=="r4" else 8)
        if len(data)!=3*length or data!=(dest/"on_trace/trace.bin").read_bytes():
            raise ValueError("record mismatch")
        for i in range(3):
            record = data[i*length:(i+1)*length]
            values = struct.unpack("<9d10"+("f" if cfg=="r4" else "d"),record)
            rows.append([cfg,i+1,values[12],values[17],values[18],sha256(record).hexdigest()])
    write(out/("yaw.csv" if deck=="yaw" else "r5.csv"),"config call omega skew_rad skew_deg sha256",rows)


def probe(root,out):
    rows = []
    for cfg in ("r4","r8","omp"):
        lines = (root/cfg/"measurements.txt").read_text().splitlines()
        if lines[0]!="mismatches_speed_skew_narrowed,0,0,"+("7920" if cfg=="r4" else "0"):
            raise ValueError(cfg)
        data = list(csv.DictReader(lines[1:]))
        for name in ("speed","skew"):
            subset = [r for r in data if r["helper"].strip()==name]
            if [int(r["pair"]) for r in subset]!=list(range(1,17)):
                raise ValueError(name)
            ratios = []
            for r in subset:
                a,b = float(r["pin_ns"]),float(r["probe_ns"])
                ratios.append(b/a)
                rows.append([cfg,name,r["pair"],a,b,b/a])
            print(cfg,name,median(ratios))
    write(out/"probe.csv","config helper pair pin_ns probe_ns ratio",rows)


def system(primary, root, out):
    run = root/"system"
    check(primary/"build-bemt-full-resume",ROOT/"build-radius/system",run,out/"cpu-r6.csv","scalars.bin")
    for path in (run/"det").glob("*/*/scalars.bin"):
        if path.read_bytes()!=(root/"pin-r8/scalars.bin").read_bytes():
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
        if job=="yaw":
            capture(root,out,job)
        elif job in ("capture","timing","coverage","probe"):
            {"probe":probe,"capture":capture,"timing":timing,"coverage":coverage}[job](root,out)
        else:
            {"direct":direct,"system":system}[job](primary,root,out)

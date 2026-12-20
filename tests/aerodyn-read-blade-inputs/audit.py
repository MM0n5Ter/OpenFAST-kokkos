"""Export evidence from existing blade-input runs without invoking solvers."""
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


def write(path, columns, rows):
    with path.open("x", newline="") as f:
        writer = csv.writer(f,lineterminator="\n")
        writer.writerow(columns.split())
        writer.writerows(rows)


def off(path):
    text = sp.check_output(["cpp","-P","-traditional-cpp",path],text=True)
    return [s.strip() for s in text.splitlines() if s.strip() and not s.lstrip().startswith("!")]


def routine(lines):
    start = next(i for i,s in enumerate(lines) if s.startswith("SUBROUTINE ReadBladeInputs ("))
    return lines[start:lines.index("END SUBROUTINE ReadBladeInputs",start)+1]


def direct(primary, root, out):
    src = "modules/aerodyn/src/AeroDyn_IO.f90"
    actual = off(ROOT/"src"/src)
    if actual!=off(root/"before.f90") or routine(actual)!=routine(off(primary/"deps/openfast"/src)):
        raise ValueError("changed OFF code")
    rows = []
    for cfg in ("r4","r8","omp"):
        reference = (root/("pin-"+cfg)/"blade.bin").read_bytes()
        if len(reference)!=408*(8196+12)+9596*3*(4 if cfg=="r4" else 8):
            raise ValueError("unexpected length")
        for mode in ("pin","on","off"):
            dest = root/(mode+"-"+cfg)
            data = (dest/"blade.bin").read_bytes()
            if not data or data!=reference:
                raise ValueError(dest)
            if mode!="pin":
                old = ROOT/"build-tower"/dest.name
                if (old/"aerodyn_io.mod").read_bytes()!=(dest/"aerodyn_io.mod").read_bytes():
                    raise ValueError("module changed")
            rows.append([cfg,mode,408,9596,len(data),sha256(data).hexdigest()])
    cov = root/"coverage-r8"
    if (cov/"blade.bin").read_bytes()!=(root/"pin-r8/blade.bin").read_bytes():
        raise ValueError("gcov stream")
    if not re.search(r"FAIL pair\s+1\b",(root/"control-r8/run.log").read_text()):
        raise ValueError("missed control")
    for file, symbol in [("AeroDyn_IO_ref.f90","readbladeinputs"),("AeroDyn_IO.f90","readbladeinputs"),
                         ("cant_angle.cpp","convert_anglesId"),("cant_angle.cpp","ofk_blade_angles_r8")]:
        blocks = re.split("(?=^function )",(cov/(file+".gcov")).read_text(),flags=re.M)
        body, = [block for block in blocks if block.startswith("function ") and symbol in block.splitlines()[0]]
        lines = re.findall(r"^\s*([0-9#*]+):\s*[0-9]+:",body,re.M)
        edges = re.findall(r"^branch .*",body,re.M)
        print(file,symbol,"lines",sum("#" not in l for l in lines),len(lines),
              "edges",sum(bool(re.search("taken [1-9]",l)) for l in edges),len(edges))
    write(out/"results.csv","config mode pairs valid_rows bytes sha256",rows)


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
    for file,symbol in (("AeroDyn_IO_ref.f90","readbladeinputs"),("AeroDyn_IO.f90","readbladeinputs"),
                        ("cant_angle.cpp","convert_anglesId")):
        row = [file]
        for first,second in zip(read("coverage-r8",file,symbol),read("edges-r8",file,symbol)):
            if first.keys()!=second.keys():
                raise ValueError(file)
            missed = [k for k in first if not (first[k] or second[k])]
            print(file,len(first)-len(missed),len(first),"missing",missed)
            row.extend([len(first)-len(missed),len(first)])
        rows.append(row)
    if "PASS edge cases=8" not in (root/"edges-r8/run.log").read_text():
        raise ValueError("incomplete edge checks")
    write(out/"coverage.csv","file lines_hit lines_total edges_hit edges_total",rows)


def capture(root, out):
    rows = []
    for cfg in ("r4","r8","omp"):
        dest = root/("capture-"+cfg)
        reference = outputs(ROOT/"build-cant"/("replay-"+cfg)/"pin")
        if len(reference)!=1 or any(outputs(dest/label)!=reference for label in ("pin_trace","on_trace","on")):
            raise ValueError(cfg)
        data = (dest/"pin_trace/trace.bin").read_bytes()
        length = 20+256*(4 if cfg=="r4" else 8)
        if len(data)!=3*length or data!=(dest/"on_trace/trace.bin").read_bytes():
            raise ValueError("record mismatch")
        for i in range(3):
            record = data[i*length:(i+1)*length]
            n,projection,column = struct.unpack_from("<iii",record)
            flag,status = struct.unpack_from("<ii",record,length-8)
            if n!=51 or column>0 or flag!=1 or status:
                raise ValueError("unexpected blade")
            rows.append([cfg,i+1,n,projection,column,flag,status,sha256(record).hexdigest()])
    write(out/"r5.csv","config call nodes projection angle_column recalculate status sha256",rows)


def system(primary, root, out):
    run = root/"system"
    check(primary/"build-bemt-full-resume",ROOT/"build-tower/system",run,out/"cpu-r6.csv","blade.bin")
    for path in (run/"det").glob("*/*/blade.bin"):
        if path.read_bytes()!=(root/"pin-r8/blade.bin").read_bytes():
            raise ValueError(path)
    with (out/"cpu-r7.csv").open("x",newline="") as stream:
        stream.write((run/"det/hashes.csv").read_text())


def timing(root, out):
    for src,target,key,groups,count,unit in (
        ("setup.csv","setup-times.csv","nodes",["51"],10,"_ns"),
        ("pairs.csv","driver-pairs.csv","case",["helix","multiple"],20,"_ms"),
    ):
        path = root/"timing"/src
        with path.open() as stream:
            data = list(csv.DictReader(stream))
        if len(data)!=count*len(groups):
            raise ValueError(path)
        for name in groups:
            rows = [r for r in data if r[key]==name]
            if [int(r.get("batch") or r["pair"]) for r in rows]!=list(range(1,count+1)):
                raise ValueError(name)
            a,b = [[float(r[k+unit]) for r in rows] for k in ("pin","on")]
            ratios = [y/x for x,y in zip(a,b)]
            if key=="case" and ratios!=[float(r["ratio"]) for r in rows]:
                raise ValueError("recorded ratio")
            print(name,median(a),median(b),median(ratios),sum(x>1.1 for x in ratios))
        with (out/target).open("x",newline="") as stream:
            stream.write(path.read_text())


if __name__=="__main__":
    primary,root,out = (Path(s).resolve() for s in sys.argv[1:4])
    for job in sys.argv[4:]:
        if job in ("capture","timing","coverage"):
            {"capture":capture,"timing":timing,"coverage":coverage}[job](root,out)
        else:
            {"direct":direct,"system":system}[job](primary,root,out)

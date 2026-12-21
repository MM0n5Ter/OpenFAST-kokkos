"""Export evidence from existing node clearance runs without invoking solvers."""
import csv
import struct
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
from capture_clearance import records, payload, outputs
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
    start=lines.index("if (allocated(m%TwrClrnc)) then")
    return lines[start:lines.index("m%AllOuts( RtSpeed ) = omega*RPS2RPM",start)]


def direct(primary, root, out):
    src = "modules/aerodyn/src/AeroDyn_IO.f90"
    actual = off(ROOT/"src"/src)
    if actual!=off(root/"before.f90") or routine(actual)!=routine(off(primary/"deps/openfast"/src)):
        raise ValueError("changed OFF code")
    rows = []
    for cfg in ("r4","r8","omp"):
        reference = (root/("pin-"+cfg)/"clearance.bin").read_bytes()
        if len(reference)!=408*27*(4 if cfg=="r4" else 8):
            raise ValueError("unexpected length")
        kind="f" if cfg=="r4" else "d"
        samples=list(struct.iter_unpack("<27"+kind,reference))
        if struct.pack("<2"+kind,*samples[0][3:5])!=struct.pack("<2"+kind,0.,-0.):
            raise ValueError("signed tie")
        if samples[6][:2]!=(9,1) or samples[7][:2]!=(1,9) or samples[8][:2]!=(1,1):
            raise ValueError("clearance order")
        for mode in ("pin","on","off"):
            dest = root/(mode+"-"+cfg)
            data = (dest/"clearance.bin").read_bytes()
            if not data or data!=reference:
                raise ValueError(dest)
            if mode!="pin":
                old = ROOT/"build-output-angles"/dest.name
                check_api(old,dest)
                if (old/"aerodyn_io.mod").read_bytes()!=(dest/"aerodyn_io.mod").read_bytes():
                    raise ValueError("module changed")
            rows.append([cfg,mode,408,len(data),sha256(data).hexdigest()])
    for mode in ("inlinecov","releasecov"):
        if (root/(mode+"-r8")/"clearance.bin").read_bytes()!=(root/"pin-r8/clearance.bin").read_bytes():
            raise ValueError(mode)
    if not re.search(r"clearance 1.*AllOuts",(root/"control-r8/run.log").read_text()):
        raise ValueError("missed control")
    write(out/"results.csv","config mode pairs bytes sha256",rows)


def coverage(root, out):
    def read(folder, file, symbol):
        text = (root/folder/(file+".gcov")).read_text()
        blocks = re.split("(?=^function )",text,flags=re.M)
        body, = [b for b in blocks if b.startswith("function ") and symbol in b.splitlines()[0]]
        if file.endswith(".f90"):
            start=body.index("! blade node clearance to tower")
            body=body[start:body.rindex("\n",0,body.index("m%AllOuts( RtSpeed )",start))]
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
    routines += [("calc_write_output.cpp",name) for name in ("node_clearanceId","ofk_output_clearance_r8")]
    for mode in ("inlinecov","releasecov"):
        for file,symbol in routines:
            lines,edges = read(mode+"-r8",file,symbol)
            missed = [key for key,covered in edges.items() if not covered]
            if missed:
                print(mode,file,"uncovered edges",missed)
            if not lines or not all(lines.values()) or missed:
                raise ValueError((symbol,lines,edges))
            rows.append([mode,file,symbol,sum(lines.values()),len(lines),sum(edges.values()),len(edges)])
    write(out/"coverage.csv","mode file symbol lines_hit lines_total edges_hit edges_total",rows)


def capture(primary,root,out):
    rows=[]
    for cfg in ("r4","r8","omp"):
        dest=root/("capture-"+cfg)
        case="mhk"
        pin=dest/"pin_trace"/case
        ref=primary/"build-vtk-r5"/cfg/"mhk/pin"
        expected=payload(ref/"ad_driver.outb")
        def files(folder):
            return {p.name:p.read_bytes() for p in (folder/"vtk").glob("*") if p.is_file()}
        vtk=files(ref)
        if len(vtk)!=17:
            raise ValueError(ref)
        for label in ("pin_trace","on_trace","on"):
            folder=dest/label/case
            if payload(folder/"ad_driver.outb")!=expected or files(folder)!=vtk:
                raise ValueError(folder)
        helix=outputs(ROOT/"build-cant"/("replay-"+cfg)/"pin")
        if len(helix)!=1 or any(outputs(dest/label/"helix")!=helix for label in ("pin_trace","on_trace","on")):
            raise ValueError("HelicalWake payload")
        for deck,wake in (("mhk",0),("helix",1)):
            data=(dest/"pin_trace"/deck/"trace.bin").read_bytes()
            if data!=(dest/"on_trace"/deck/"trace.bin").read_bytes():
                raise ValueError(dest)
            calls=list(records(data,cfg))
            blades=3 if wake else 2
            nodes=(1,7,11,20,29,36,41,45,50) if wake else (1,5,9,13,17,21,25,27,30)
            expected=[(1-wake,b,51 if wake else 32,9,*nodes) for b in range(1,blades+1)]
            if [r[:13] for r in calls]!=expected*3:
                raise ValueError([r[:13] for r in calls])
            if not wake:
                for r in calls:
                    if tuple(r[12+j] for j in nodes)!=r[-9:]:
                        raise ValueError("tower gather")
            rows.append([cfg,deck,len(calls),9*len(calls),sha256(data).hexdigest()])
    write(out/"r5.csv","config deck records observed_channels sha256",rows)


def system(primary, root, out):
    run = root/"system"
    check(primary/"build-bemt-full-resume",ROOT/"build-output-angles/system",run,out/"cpu-r6.csv","clearance.bin")
    for path in (run/"det").glob("*/*/clearance.bin"):
        if path.read_bytes()!=(root/"pin-r8/clearance.bin").read_bytes():
            raise ValueError(path)
    with (out/"cpu-r7.csv").open("x",newline="") as stream:
        stream.write((run/"det/hashes.csv").read_text())


def timing(primary,root,out):
    for deck,folder,name in (("mhk","timing","driver-pairs.csv"),("helix","timing-helix","helix-pairs.csv")):
        export_timing(primary,root/folder,deck,out/name)


def export_timing(primary,folder,deck,target):
    path=folder/"pairs.csv"
    with path.open() as stream:
        rows = list(csv.DictReader(stream))
    if [(r["case"],int(r["pair"])) for r in rows]!=[(deck,i) for i in range(1,21)]:
        raise ValueError(path)
    reference = (payload(primary/"build-vtk-r5/omp/mhk/pin/ad_driver.outb") if deck=="mhk"
                 else outputs(ROOT/"build-cant/replay-omp/pin"))
    for pair in range(21):
        for side in range(2):
            run=folder/f"{deck}-{pair}-{side}"
            if (payload(run/"ad_driver.outb") if deck=="mhk" else outputs(run))!=reference:
                raise ValueError(run)
    a,b = [[float(r[k]) for r in rows] for k in ("pin_ms","on_ms")]
    ratios = [y/x for x,y in zip(a,b)]
    if ratios!=[float(r["ratio"]) for r in rows]:
        raise ValueError("recorded ratio")
    print(deck,median(a),median(b),median(ratios),sum(x>1.1 for x in ratios))
    with target.open("x",newline="") as stream:
        stream.write(path.read_text())


if __name__=="__main__":
    primary,root,out = (Path(s).resolve() for s in sys.argv[1:4])
    for job in sys.argv[4:]:
        if job=="coverage":
            coverage(root,out)
        else:
            {"direct":direct,"system":system,"timing":timing,"capture":capture}[job](primary,root,out)

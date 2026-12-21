"""Export evidence from existing buoyancy and nacelle drag runs without invoking solvers."""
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
from capture_buoyancy import records, payload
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
    def section(before,last):
        start = lines.index(before)+1
        return lines[start:lines.index(last,start)+1]
    return (section("m%AllOuts( TwNFdy( beta) ) = m%Y_Twr(j)", "m%AllOuts( NcMzi ) = tmp(3)") +
            section("m%AllOuts( BNSgCav(   beta,k) ) = m%SigmaCavit(j,k)", "m%AllOuts( BNMbs(beta,k) ) = tmp(3)"))


def direct(primary, root, out):
    src = "modules/aerodyn/src/AeroDyn_IO.f90"
    actual = off(ROOT/"src"/src)
    if actual!=off(root/"before.f90") or routine(actual)!=routine(off(primary/"deps/openfast"/src)):
        raise ValueError("changed OFF code")
    rows = []
    for cfg in ("r4","r8","omp"):
        reference = (root/("pin-"+cfg)/"buoyancy.bin").read_bytes()
        if len(reference)!=408*13*(4 if cfg=="r4" else 8):
            raise ValueError("unexpected length")
        for mode in ("pin","on","off"):
            dest = root/(mode+"-"+cfg)
            data = (dest/"buoyancy.bin").read_bytes()
            if not data or data!=reference:
                raise ValueError(dest)
            if mode!="pin":
                old = ROOT/"build-hub-wind-power"/dest.name
                check_api(old,dest)
                if (old/"aerodyn_io.mod").read_bytes()!=(dest/"aerodyn_io.mod").read_bytes():
                    raise ValueError("module changed")
            rows.append([cfg,mode,408,len(data),sha256(data).hexdigest()])
    for mode in ("inlinecov","releasecov"):
        if (root/(mode+"-r8")/"buoyancy.bin").read_bytes()!=(root/"pin-r8/buoyancy.bin").read_bytes():
            raise ValueError(mode)
    if not re.search(r"buoyancy 1.*AllOuts",(root/"control-r8/run.log").read_text()):
        raise ValueError("missed control")
    write(out/"results.csv","config mode pairs bytes sha256",rows)


def coverage(root, out):
    def read(folder, file, symbol):
        text = (root/folder/(file+".gcov")).read_text()
        blocks = re.split("(?=^function )",text,flags=re.M)
        body, = [b for b in blocks if b.startswith("function ") and symbol in b.splitlines()[0]]
        if file.endswith(".f90"):
            def section(before,last):
                start = body.index("if ( p%MHK /= MHK_None ) then",body.index(before))
                return body[body.rindex("\n",0,start):body.index("\n",body.index(last,start))]
            body = section("TwNFdy( beta)", "NcMzi ) = tmp(3)") + section("BNSgCav(   beta,k)", "BNMbs(beta,k) ) = tmp(3)")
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
    routines += [("calc_write_output.cpp",name) for name in ("rotate_loadsId","ofk_output_loads_r8")]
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


def capture(primary,root,out):
    rows=[]
    for cfg in ("r4","r8","omp"):
        dest=root/("capture-"+cfg)
        for case in ("mhk","drag"):
            pin=dest/"pin_trace"/case
            ref=primary/"build-vtk-r5"/cfg/"mhk/pin" if case=="mhk" else pin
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
            data=(pin/"trace.bin").read_bytes()
            if data!=(dest/"on_trace"/case/"trace.bin").read_bytes():
                raise ValueError(dest)
            calls=list(records(data,cfg))
            order=[(1,j,0) for j in (1,4,7,10,11,13)]+[(2,1,0),(3,1,0)]
            if case=="drag":
                order.append((4,1,0))
            order.extend((5,j,k) for k in (1,2) for j in (1,5,9,13,17,21,25,27,30))
            if [r[:3] for r,_ in calls]!=order*3:
                raise ValueError("sample order")
            for tag,name in enumerate(("tower","hub","nacelle","drag","blade"),1):
                group=[(r,b) for r,b in calls if r[0]==tag]
                if not group:
                    continue
                if tag==4 and not all(any(r[12:15]) and any(r[15:18]) for r,_ in group):
                    raise ValueError("empty drag input")
                rows.append([cfg,case,name,len(group),6*len(group),sha256(b"".join(b for _,b in group)).hexdigest()])
    write(out/"r5.csv","config deck frame records components sha256",rows)


def system(primary, root, out):
    run = root/"system"
    check(primary/"build-bemt-full-resume",ROOT/"build-hub-wind-power/system",run,out/"cpu-r6.csv","buoyancy.bin")
    for path in (run/"det").glob("*/*/buoyancy.bin"):
        if path.read_bytes()!=(root/"pin-r8/buoyancy.bin").read_bytes():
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


if __name__=="__main__":
    primary,root,out = (Path(s).resolve() for s in sys.argv[1:4])
    for job in sys.argv[4:]:
        if job=="coverage":
            coverage(root,out)
        else:
            {"direct":direct,"system":system,"timing":timing,"capture":capture}[job](primary,root,out)

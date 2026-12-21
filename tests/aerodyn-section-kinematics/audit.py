"""Export evidence from existing section kinematics runs without invoking solvers."""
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
from capture_kinematics import records, payload, outputs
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
    blocks=[lines[i:i+7] for i,line in enumerate(lines) if line.startswith("m%AllOuts( BNVIndx(beta,k) )")]
    if len(blocks)!=2 or any("BNPhi" not in b[-1] for b in blocks):
        raise ValueError("missing velocity/angle block")
    return blocks


def direct(primary, root, out):
    src = "modules/aerodyn/src/AeroDyn_IO.f90"
    actual = off(ROOT/"src"/src)
    if actual!=off(root/"before.f90") or routine(actual)!=routine(off(primary/"deps/openfast"/src)):
        raise ValueError("changed OFF code")
    rows = []
    for cfg in ("r4","r8","omp"):
        reference = (root/("pin-"+cfg)/"kinematics.bin").read_bytes()
        if len(reference)!=408*45*(4 if cfg=="r4" else 8):
            raise ValueError("unexpected length")
        angles=struct.unpack_from("<45"+("f" if cfg=="r4" else "d"),reference)[2::5]
        if not (angles[1]==angles[3]==180 and angles[2]==angles[4]==angles[5]==0 and
                -180<angles[0]<-179 and -180<angles[8]<-179 and 179<angles[6]<180 and 179<angles[7]<180):
            raise ValueError(angles)
        for mode in ("pin","on","off"):
            dest = root/(mode+"-"+cfg)
            data = (dest/"kinematics.bin").read_bytes()
            if not data or data!=reference:
                raise ValueError(dest)
            if mode!="pin":
                old = ROOT/"build-induced-velocity"/dest.name
                check_api(old,dest)
                if (old/"aerodyn_io.mod").read_bytes()!=(dest/"aerodyn_io.mod").read_bytes():
                    raise ValueError("module changed")
            rows.append([cfg,mode,408,len(data),sha256(data).hexdigest()])
    for mode in ("inlinecov","releasecov"):
        if (root/(mode+"-r8")/"kinematics.bin").read_bytes()!=(root/"pin-r8/kinematics.bin").read_bytes():
            raise ValueError(mode)
    if not re.search(r"kinematics 1.*AllOuts",(root/"control-r8/run.log").read_text()):
        raise ValueError("missed control")
    write(out/"results.csv","config mode pairs bytes sha256",rows)


def coverage(root, out):
    def read(folder, file, symbol):
        text = (root/folder/(file+".gcov")).read_text()
        blocks = re.split("(?=^function )",text,flags=re.M)
        body, = [b for b in blocks if b.startswith("function ") and symbol in b.splitlines()[0]]
        if file.endswith(".f90"):
            marker="call output_kinematics(" if "_ref" not in file else "m%AllOuts( BNVIndx(beta,k) )"
            start=body.index(marker)
            body=body[body.rindex("\n",0,start):body.rindex("\n",0,body.index("m%AllOuts( BNCpmin",start))]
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
    routines = [(file,name) for name in ("calc_writeoutput_bemt.","calc_writeoutput_fvw.") for file in ("AeroDyn_IO_ref.f90","AeroDyn_IO.f90")]
    routines += [("calc_write_output.cpp",name) for name in ("section_kinematicsId","ofk_output_kinematics_r8")]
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
        for deck,wake,blades,nodes in (("mhk",0,2,(1,5,9,13,17,21,25,27,30)),
                                      ("helix",1,3,(1,7,11,20,29,36,41,45,50))):
            data=(dest/"pin_trace"/deck/"trace.bin").read_bytes()
            if data!=(dest/"on_trace"/deck/"trace.bin").read_bytes():
                raise ValueError(dest)
            calls=list(records(data,cfg))
            order=[(wake,k,j) for k in range(1,blades+1) for j in nodes]
            if [r[:3] for r in calls]!=order*3:
                raise ValueError((deck,len(calls)))
            rows.append([cfg,deck,len(calls),5*len(calls),sha256(data).hexdigest()])
    write(out/"r5.csv","config deck records components sha256",rows)


def system(primary, root, out):
    run = root/"system"
    check(primary/"build-bemt-full-resume",ROOT/"build-induced-velocity/system",run,out/"cpu-r6.csv","kinematics.bin")
    for path in (run/"det").glob("*/*/kinematics.bin"):
        if path.read_bytes()!=(root/"pin-r8/kinematics.bin").read_bytes():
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

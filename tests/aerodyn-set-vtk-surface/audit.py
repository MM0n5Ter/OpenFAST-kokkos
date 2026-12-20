"""Check saved tower CPU results and export the unit evidence."""
import csv
from hashlib import sha256
from pathlib import Path
import re
from statistics import median
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE.parent/"aerodyn-bld-nd-outs-set-out-param"))
from check_system import check


def write_csv(path, header, rows):
    with path.open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(header.split())
        writer.writerows(rows)


def off(path):
    text = sp.check_output(["cpp", "-traditional-cpp", "-P", path], text=True)
    return [s.strip() for s in text.splitlines() if s.strip() and not s.lstrip().startswith("!")]


def direct(primary, root, out):
    source = "modules/aerodyn/src/AeroDyn_IO.f90"
    previous = off(root/"before.f90")
    pin = off(primary/"deps/openfast"/source)
    actual = off(ROOT/"src"/source)
    def routine(lines):
        start = next(i for i,s in enumerate(lines) if s.startswith("subroutine AD_SetVTKSurface("))
        return lines[start:lines.index("end subroutine AD_SetVTKSurface",start)+1]
    if actual!=previous or routine(actual)!=routine(pin):
        raise ValueError("OFF changed")
    rows, drivers = [], []
    for cfg in ("r4", "r8", "omp"):
        expected = (root/("pin-"+cfg)/"radii.bin").read_bytes()
        for mode in ("pin", "on", "off"):
            dest = root/(mode+"-"+cfg)
            data = (dest/"radii.bin").read_bytes()
            if data!=expected or len(data)!=27489*4:
                raise ValueError(dest)
            if mode!="pin":
                prior = ROOT/("build-cant-simd" if mode=="on" else "build-cant")/f"pure-{mode}-{cfg}"
                if (dest/"aerodyn_io.mod").read_bytes()!=(prior/"aerodyn_io.mod").read_bytes():
                    raise ValueError(dest)
            rows.append([cfg,mode,405,27489,sha256(data).hexdigest()])
        capture = root/("capture-"+cfg)
        for name in ("mhk", "profiles"):
            record = (capture/"pin_trace"/name/"tower.bin").read_bytes()
            if record!=(capture/"on_trace"/name/"tower.bin").read_bytes():
                raise ValueError(name)
            if int.from_bytes(record[:4],"little")!=13 or len(record)!=4+13*(16 if cfg=="r4" else 28):
                raise ValueError("capture length")
            def files(folder):
                return {p.name:sha256(p.read_bytes()).hexdigest() for p in (folder/"vtk").iterdir() if p.is_file()}
            base = files(primary/"build-vtk-r5"/cfg/name/"pin")
            if len(base)!=17 or sum("TowerSurface" in s for s in base)!=2:
                raise ValueError(name)
            for label in ("pin_trace","on_trace","on"):
                folder = capture/label/name
                if files(folder)!=base or (folder/"driver.log").read_bytes().count(b"Profile coordinates missing")!=int(name=="mhk"):
                    raise ValueError(folder)
            manifest = "".join(k+" "+v+"\n" for k,v in sorted(base.items())).encode()
            drivers.append([cfg,name,13,17,2,sha256(record).hexdigest(),sha256(manifest).hexdigest()])
    cov = root/"coverage-r8"
    if (cov/"radii.bin").read_bytes()!=(root/"pin-r8/radii.bin").read_bytes():
        raise ValueError("gcov stream")
    for file, symbol in [("AeroDyn_IO_ref.f90", "ad_setvtksurface"), ("AeroDyn_IO.f90","ad_setvtksurface"),
                         ("vtk_blade.cpp","fill_towerId"),("vtk_blade.cpp","ofk_vtk_tower_r8")]:
        blocks = re.split("(?=^function )",(cov/(file+".gcov")).read_text(),flags=re.M)
        body, = [b for b in blocks if b.startswith("function ") and symbol in b.splitlines()[0]]
        lines = re.findall(r"^\s*([0-9#*]+):\s*[0-9]+:",body,re.M)
        edges = re.findall(r"^branch .*",body,re.M)
        print(file,symbol,"lines",sum("#" not in l for l in lines),len(lines),
              "edges",sum(bool(re.search("taken [1-9]",l)) for l in edges),len(edges))
    write_csv(out/"results.csv", "config mode pairs radii sha256",rows)
    write_csv(out/"r5.csv", "config case radii files tower_files capture_sha256 manifest_sha256",drivers)


def system(primary, root, out):
    run = root/"system"
    check(primary/"build-bemt-full-resume",ROOT/"build-cant-simd/system",run,out/"cpu-r6.csv","radii.bin")
    for path in (run/"det").glob("*/*/radii.bin"):
        if path.read_bytes()!=(root/"pin-r8/radii.bin").read_bytes():
            raise ValueError(path)
    with (out/"cpu-r7.csv").open("x",newline="") as stream:
        stream.write((run/"det/hashes.csv").read_text())


def timing(root, out):
    for src, target, key, expected, count in (
        ("setup.csv","setup-times.csv","nodes",["3","13","51","101","1001"],10),
        ("pairs.csv","driver-pairs.csv","case",["mhk"],20),
    ):
        path = root/"timing"/src
        with path.open() as stream:
            rows = list(csv.DictReader(stream))
        if len(rows)!=len(expected)*count:
            raise ValueError(path)
        for name in expected:
            records = [r for r in rows if r[key]==name]
            if [int(r.get("batch") or r["pair"]) for r in records]!=list(range(1,count+1)):
                raise ValueError(name)
            unit = "_ns" if key=="nodes" else "_ms"
            pin, on = [[float(r[side+unit]) for r in records] for side in ("pin","on")]
            if min(pin+on)<=0:
                raise ValueError(name)
            ratios = [b/a for a,b in zip(pin,on)]
            if key=="case" and ratios!=[float(r["ratio"]) for r in records]:
                raise ValueError(name)
            print(name,median(pin),median(on),median(ratios),sum(x>1.1 for x in ratios))
        with (out/target).open("x",newline="") as stream:
            stream.write(path.read_text())


if __name__=="__main__":
    primary, root, out = (Path(s).resolve() for s in sys.argv[1:4])
    for job in sys.argv[4:]:
        if job=="timing":
            timing(root,out)
        else:
            {"direct":direct, "system":system}[job](primary,root,out)

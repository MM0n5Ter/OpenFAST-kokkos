"""Compare R6 results with saved pin and previous same-mode CPU outputs."""
import argparse
import csv
from hashlib import sha256
import json
import math
from pathlib import Path
import re
import struct
import sys
import xml.etree.ElementTree as ET

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"bemt"))
from compare_driver_outputs import read_payload


def outputs(name, pin):
    if name=="aerodyn_utest":
        return []
    if name.endswith("_py"):
        folder = Path("reg_tests/glue-codes/python")/name[:-3]
    elif name.startswith(("ad_","py_ad_")):
        folder = Path("reg_tests/modules/aerodyn")/name
    else:
        folder = Path("reg_tests/glue-codes/openfast")/name
    if name=="py_ad_B1n2_OLAF":
        return [folder/"py_ad_driver.out"]
    if name=="ad_Sphere_OLAF":
        return sorted(p.relative_to(pin) for p in (pin/folder/"vtk_fvw").glob("*.vtk"))
    if name=="ad_QuadRotor_OLAF":
        return [folder/f"ad_driver.T{i}.outb" for i in range(1,6)]
    return [folder/("ad_driver.outb" if name.startswith("ad_") else folder.name+".outb")]


def payload(path):
    if path.suffix==".outb":
        head, data = read_payload(path)
        file_id, = struct.unpack_from("<h",head)
        width = struct.unpack_from("<h",head,2)[0] if file_id==4 else 10
        channels, samples = struct.unpack_from("<ii",head,4 if file_id==4 else 2)
        if min(channels,samples)<=0:
            raise ValueError(f"empty output {path}")
        return data[:2*width*(channels+1)], (head,data)
    value = path.read_bytes()
    if path.suffix==".out":
        value = value.split(b"\n",1)[1]
    if not value:
        raise ValueError(path)
    return None, value


def verify_det(root, dump="pairs.bin"):
    with (root/"hashes.csv").open() as f:
        results = list(csv.DictReader(f))
    expected = [(mode,i,t) for mode in ("strict","fast") for i,t in enumerate((1,1,4))]
    if [(r["mode"],int(r["run"]),int(r["threads"])) for r in results]!=expected:
        raise ValueError("unexpected R7 runs")
    modes = {}
    for row in results:
        mode = row["mode"]
        folder = root/mode/row["run"]
        lines = (folder/"ad_driver.out").read_bytes().splitlines(keepends=True)
        start = next(i for i,x in enumerate(lines) if x.split()[:1]==[b"Time"])
        raw = b"".join(lines[start:])
        data = ((folder/dump).read_bytes(), b"".join(read_payload(folder/"ad_driver.outb")), raw)
        for key, buf in zip(("l0","binary","text"), data):
            if not buf or sha256(buf).hexdigest()!=row[key+"_sha256"]:
                raise ValueError(folder)
        if data!=modes.setdefault(mode,data):
            raise ValueError(f"R7 mismatch in {folder}")
    a,b = [modes[m][2].splitlines() for m in ("strict","fast")]
    if a[:2]!=b[:2] or len(a)!=62 or len(b)!=62:
        raise ValueError("unexpected text layout")
    names = a[0].split()
    peak, changed = 0., 0
    for left,right in zip(a[2:],b[2:]):
        if len(left.split())!=len(names) or len(right.split())!=len(names):
            raise ValueError("incomplete channel set")
        for x,y in zip(left.split(),right.split()):
            delta = abs(float(x)-float(y))
            if not math.isfinite(delta):
                raise ValueError("nonfinite channel")
            peak = max(peak,delta)
            changed += int(delta!=0)
    print("R7 exact within modes. Cross-mode numeric differences",changed,"peak",peak)


def check(base, prior, run, output, dump="pairs.bin"):
    verify_det(run/"det",dump)
    baseline = {e.attrib["name"]:e.attrib.get("status")=="run" and e.find("failure") is None
                for e in ET.parse(base/"pin.xml").iter("testcase")}
    baseline.update({n:rc=="0" for n,rc in re.findall(r"^pin (\S+): exit=(\d+)",(base/"recheck.log").read_text(),re.M)})
    modes = ("strict","fast")
    status = [json.loads((run/m/"status.json").read_text()) for m in modes]
    if len(status[0])!=17 or status[0].keys()!=status[1].keys():
        raise ValueError("R6 inventory mismatch")
    results = []
    for name in sorted(status[0]):
        if not baseline[name] or any(s[name] != 0 for s in status):
            raise ValueError(f"check exit status for {name}")
        files = outputs(name, base/"pin")
        if not files and name!="aerodyn_utest":
            raise ValueError(f"missing outputs for {name}")
        counts = [0,0]
        for rel in files:
            headers, pin = payload(base/"pin"/rel)
            for i,mode in enumerate(modes):
                current, data = payload(run/mode/rel)
                if current!=headers:
                    raise ValueError(f"channel names or units differ for {mode} {rel}")
                previous = prior/mode if (prior/"strict").is_dir() or mode=="fast" else prior
                if data!=payload(previous/rel)[1]:
                    raise ValueError(f"output changed since previous {mode} build at {rel}")
                counts[i] += int(pin==data)
        print(name,len(files),*counts)
        verdicts = ["reused-pass" if (run/m/(name+".reused")).exists() else "pass" for m in modes]
        results.append([name,"pass",*verdicts,len(files),*counts])
    if sum(row[4] for row in results)!=25:
        raise ValueError("missing reference files")
    with output.open("x",newline="") as f:
        writer = csv.writer(f,lineterminator="\n")
        writer.writerow(["test","pin","strict","fast","files","strict_matches_pin","fast_matches_pin"])
        writer.writerows(results)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("base","prior","run","output"):
        parser.add_argument(key,type=Path)
    parser.add_argument("--dump",default="pairs.bin")
    check(**vars(parser.parse_args()))

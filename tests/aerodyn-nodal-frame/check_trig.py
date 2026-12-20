"""Check whether replacing just the final blade sine explains all cross-host deltas."""
import csv
import math
from pathlib import Path
import struct
import sys

root,out=map(Path,sys.argv[1:])
log=(root/"native.log").read_text().splitlines()
if sum(" native exact " in row for row in log)!=6:
    raise ValueError("missing native run")
windows=struct.unpack("<3d",(root/"win-trig.bin").read_bytes())
linux=[tuple(map(float.fromhex,line.split()[3:])) for line in log if line.startswith("psi cos sin")][-1]
if windows[:2]!=linux[:2] or math.nextafter(windows[2],linux[2])!=linux[2] or windows[2]==linux[2]:
    raise ValueError("unexpected trigonometry")
rows=[]
for cfg in ("r8","omp"):
    trace=root/("active-"+cfg)/"pin_trace/helix/trace.bin"
    for sample,r in enumerate(struct.iter_unpack("<ii37d",trace.read_bytes())):
        hub=r[2:11]
        if r[11]*2/3!=windows[0]:
            raise ValueError("azimuth")
        for index in (23,25):
            col=(index-18)//3
            y,z=hub[3*col+1:3*col+3]
            def project(values):
                _,c,s=values
                return -s*y+c*z if index==23 else c*y+s*z
            win,local=map(project,(windows,linux))
            key=f"{trace} {sample} {index} "
            line,=[l for l in log if l.startswith(key)]
            if (r[12+index]!=win or math.nextafter(win,local)!=local or win==local or
                tuple(map(float.fromhex,line[len(key):].split()[:2]))!=(win,local)):
                raise ValueError(line)
            rows.append([cfg,sample+1,index+1,win.hex(),local.hex()])
if len(rows)!=12 or sum(" next=" in l for l in log)!=len(rows):
    raise ValueError("unexpected difference count")
with (out/"cross-host.csv").open("x",newline="") as f:
    writer=csv.writer(f,lineterminator="\n")
    writer.writerow(["config","evaluation","element","windows_pin","linux_pin"])
    writer.writerows(rows)

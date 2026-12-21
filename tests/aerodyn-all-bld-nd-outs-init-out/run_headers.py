"""Test original or overlay header construction with saved twin modules and an independent byte model."""
import argparse
from hashlib import sha256
from pathlib import Path
import random
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output"),
                str(HERE.parent/"aerodyn-bld-nd-outs-set-out-param")]
from run_l0 import build_parts, build_nodal_cpp, MODULE
from selection_cases import fixed, ints

WARNING = ("AllBldNdOuts_InitOut:More than 999 blade nodes in use.  Output channel headers will not "
           "correctly reflect blade stations beyond 999. Modifications to the variable ChanLen in FAST are required.")
CHANNELS = [("cM","(-)",77), ("CmA","(-)",77), ("FbN","INVALID",0),
            (" VUndxi","(m/s)",4), ("ABCDEFGHIJKLMNOPQRST","01234567890123456789",1), ("","",0)]


def case(tag, nb, nodes, channels, nall=999, ordinary=2, aa=3, width=8196, lo=1, tail=2):
    size = nb*len(nodes)*len(channels)
    inputs = ints(nb,len(nodes),len(channels),nall,ordinary,aa,width,lo,tail,*nodes)
    for name,unit,index in channels:
        inputs += fixed(name)+fixed(unit)+ints(index,int(index!=0))
    severe = nall>999
    out = ints(3 if severe else 0)+fixed(WARNING if severe else "",width)
    prefix = ordinary+aa+1-lo
    hdr = [fixed("guard-name")]*prefix
    unt = [fixed("guard-unit")]*prefix
    # Decode the flat output slot independently of the Fortran loop nesting.
    for slot in range(size):
        group,node = divmod(slot,len(nodes))
        chan,blade = divmod(group,nb)
        val = nodes[node]
        digits = f"{val:03d}" if 0<=val<=999 else "***"
        name,unit,_ = channels[chan]
        hdr.append(fixed(f"AB{blade+1}N{digits}"+name))
        unt.append(fixed(unit))
    out += b"".join(hdr+[fixed("guard-name")]*tail+unt+[fixed("guard-unit")]*tail)
    return tag,inputs,out,size


def fixtures():
    yield case("H01_order",2,[9,1,9,100,999],CHANNELS[:4],lo=-1)
    yield case("H02_width",12,[1,10,99,100],CHANNELS[3:],ordinary=0,aa=0,tail=0)
    yield case("H03_overflow",1,[999,1000,1001],CHANNELS,1001)
    for width in (0,1,21,87,8196):
        yield case(f"H04_warning_{width}",1,[1],CHANNELS[:1],1000,width=width)
    yield case("H05_no_channels",2,[1],[],1000,ordinary=0,aa=0,tail=0)
    yield case("H05_no_nodes",2,[],CHANNELS)
    yield case("H05_no_blades",0,[1,2],CHANNELS)
    yield case("H06_direct",1,[0,-1,1000],CHANNELS[1:3],100)
    for seed in (1,7):
        rng = random.Random(seed)
        for j in range(200):
            nall = rng.choice([1,9,10,98,100,998,999,1000,1250])
            nodes = [rng.randint(1,nall) for _ in range(rng.randint(1,9))]
            channels = rng.choices(CHANNELS,k=rng.randint(1,7))
            yield case(f"H07_{seed}_{j}",rng.randint(1,4),nodes,channels,nall,
                       rng.randrange(8),rng.randrange(8),rng.choice([0,1,24,256,8196]),
                       rng.choice([-2,0,1]),rng.randrange(5))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("build","saved","out"):
        parser.add_argument(key,type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--controls",action="store_true")
    mode.add_argument("--overlay",choices=("on","off"))
    args = parser.parse_args()
    pin,fc,flags,libs = build_parts(args.build.resolve())
    prev,dest = args.saved.resolve(),args.out.resolve()
    dest.mkdir(parents=True)
    records = list(fixtures())
    raw = ints(len(records))+b"".join(r[1] for r in records)
    (dest/"cases.bin").write_bytes(raw)
    def run(*cmd):
        subprocess.run(cmd,cwd=dest,check=True)
    obj = prev/"candidate.o"
    extra = []
    if args.overlay:
        obj = dest/"candidate.o"
        source = HERE.parents[1]/f"src/modules/aerodyn/src/{MODULE}.f90"
        if args.overlay=="on":
            extra = build_nodal_cpp(dest)
        defines = ["-DOPENFAST_KOKKOS"] if extra else []
        run(fc,*flags,*defines,"-O3","-c",source,"-o",obj)
        refs = subprocess.check_output(["nm","-u",obj],text=True).split()
        if ("ofk_nodal_headers" in refs)!=bool(extra):
            raise ValueError("unexpected C binding")
    run(fc,"-I",dest,"-I",prev,*flags,"-O0","-fcheck=all","-c",HERE/"l0_headers.f90","-o","caller.o")
    def link(candidate,exe,caller="caller.o"):
        run(fc,*flags,"-Wl,--stack,33554432",caller,prev/"oracle.o",candidate,*extra,*libs,"-o",exe)
    link(obj,"headers.exe")
    run(dest/"headers.exe")
    data = (dest/"headers.bin").read_bytes()
    position = 0
    for tag,_,expected,_ in records:
        actual = data[position:position+len(expected)]
        if actual!=expected:
            i = next((j for j,(a,b) in enumerate(zip(actual,expected)) if a!=b),len(actual))
            raise ValueError(f"{tag} byte {i}: observed {actual[i:i+50]!r} expected {expected[i:i+50]!r}")
        position += len(expected)
    if not data or len(data)!=position:
        raise ValueError("invalid output length")
    print("verified",len(records),sum(r[3] for r in records),len(data),sha256(data).hexdigest(),flush=True)
    if args.overlay:
        # Reuse the fifth unit's caller for N10 alone. Its writer checks all 12
        # numerical slots against the order and units in the new header array.
        from selection_cases import cases, predict
        requests,options = next((req,opts) for tag,req,opts in cases({},False) if tag=="N10_headers")
        from audit_table import audit
        from contextlib import redirect_stdout
        with (dest/"table.txt").open("x") as report, redirect_stdout(report):
            names,ids,units = audit(pin/f"modules/aerodyn/src/{MODULE}.f90")
        inputs,expected = predict(dict(zip(names,zip(ids,units))),requests,False,**options)
        writer = dest/"writer"
        writer.mkdir()
        (writer/"cases.bin").write_bytes(ints(1)+inputs)
        link(obj,writer/"writer.exe",prev/"caller.o")
        subprocess.run([writer/"writer.exe"],cwd=writer,check=True)
        if (writer/"pairs.bin").read_bytes()!=expected:
            raise ValueError("N10 channel metadata mismatch")
        print("PASS N10 writer",flush=True)
    if not args.controls:
        return
    source = (pin/f"modules/aerodyn/src/{MODULE}.f90").read_text()
    start = source.index("SUBROUTINE AllBldNdOuts_InitOut(")
    end = source.index("END SUBROUTINE AllBldNdOuts_InitOut",start)
    body = source[start:end]
    mutations = {
        "offset": ("p%NumOuts + p%AA%numOuts + 1","p%NumOuts + 1"),
        "node": ("IdxNode = p%BldNd_BlOutNd(IdxNodeOut)","IdxNode = IdxNodeOut"),
        "threshold": ("p%NumBlNds > 999","p%NumBlNds >= 999"),
        "padding": ("'(I3.3)'","'(I3)'"),
        "disabled": ("InitOut%WriteOutputUnt(INDX) =", "if (p%BldNd_OutParam(IdxChan)%Indx /= 0) InitOut%WriteOutputUnt(INDX) ="),
        "order": ("DO IdxChan=1,p%BldNd_NumOuts\n\n         DO IdxBlade=1,p%BldNd_BladesOut",
                  "DO IdxBlade=1,p%BldNd_BladesOut\n         DO IdxChan=1,p%BldNd_NumOuts"),
    }
    for label,(old,new) in mutations.items():
        if body.count(old)!=1:
            raise ValueError(label)
        folder = dest/label
        folder.mkdir()
        (folder/"cases.bin").write_bytes(raw)
        (folder/"mut.f90").write_text(source[:start]+body.replace(old,new)+source[end:])
        subprocess.run([fc,*flags,"-O3","-c","mut.f90","-o","mut.o"],cwd=folder,check=True)
        link(folder/"mut.o",folder/"mut.exe")
        result = subprocess.run([folder/"mut.exe"],cwd=folder,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                                text=True,errors="replace")
        (folder/"failure.log").write_text(result.stdout)
        match = re.search(r"FAIL pair=(\d+) field=(\w+)",result.stdout)
        if not result.returncode or not match or "header mismatch" not in result.stdout:
            raise ValueError(f"unrelated failure or missed mutation {label}")
        print(label,records[int(match[1])-1][0],match[2],flush=True)


if __name__=="__main__":
    main()

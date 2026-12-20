"""CPU differential and independent stream check for public nodal setup."""
import argparse
from hashlib import sha256
from pathlib import Path
from random import Random
import re
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output"),
                str(HERE.parent/"aerodyn-bld-nd-outs-set-out-param")]
from run_l0 import build_parts, build_nodal_cpp, MODULE
from selection_cases import fixed, ints, PARENT

WARN = (" Number of blades to output data at all blade nodes (BldNd_BladesOut) must be no more "
        "than the total number of blades, 3.")
READ = "Error reading nodes from BldNd_BlOutNd."
EMPTY = "Error reading numeric nodes from BldNd_BlOutNd."
ALLOC = "Error allocating memory for the AeroDyn BldNd_BlOutNd array."


def case(tag, n, spec, nodes, blades=2, channels=1, width=256, error=""):
    raw = ints(n,blades,channels,width,int(error==ALLOC))+fixed(spec,1024)
    nb = min(3,max(blades,0))
    if not nb:
        nodes = []
    if any(x<1 or x>n for x in nodes):
        error = f"Invalid node listed in BldNd_BlOutNd. Nodes must be in the range [1,{n}]."
    nc = channels if nb else 0
    total = len(nodes)*nb*nc
    msg = PARENT+WARN if blades>3 else ""
    status = 2 if msg else 0
    if error:
        msg = (msg[:width].rstrip()+"\n" if msg else "")+PARENT+error
        status,nc,total = 4,77,88
    elif total:
        msg,status = "",0
    expected = ints(status)+fixed(msg,width)+ints(nb,len(nodes),nc,total,*nodes)
    if total and not error:
        expected += ints(4,1)+fixed("VUndxi")+fixed("(m/s)")
    return tag,raw,expected


def cases():
    yield case("S01_all",17,"aLl",list(range(1,18)))
    yield case("S01_zero",0,"ALL",[])
    yield case("S01_long",1001,"ALL",list(range(1,1002)),channels=0)
    yield case("S02_tip",21,"tIp",[21])
    yield case("S02_root",21,"Root",[1])
    yield case("S03_full",4,"4,1,4,2",[4,1,4,2])
    yield case("S03_extra",3,"2 1 3 99",[2,1,3])
    yield case("S03_quoted",8,'"7,1,7,3"',[7,1,7,3])
    yield case("S03_repeat",8,"3*2 8",[2,2,2,8])
    yield case("S04_short_bad",6,"2 3 bad",[2,3])
    yield case("S04_gap",6,"2,,3",[2])
    yield case("S04_short_sentinel",6,"1 -9999 3",[1])
    yield case("S04_full_sentinel",3,"1 -9999 3",[1,-9999,3])
    yield case("S04_slash",4,"2 /",[2,-9999,-9999,-9999])
    yield case("S04_first",6,"-9999 3",[],error=EMPTY)
    yield case("S05_low",7,"1 0 7",[1,0,7])
    yield case("S05_high",7,"8 1",[8,1])
    yield case("S05_negative",7,"-2 7",[-2,7])
    yield case("S05_full_low",3,"1 2 0",[1,2,0])
    yield case("S06_skipped",8,"bad",[],blades=-2)
    yield case("S06_off",8,"bad",[],blades=0)
    yield case("S06_clamp",8,"8 8",[8,8],blades=4)
    yield case("S06_warning",8,"8 8",[8,8],blades=4,channels=0)
    for width in (0,1,45,256,8196):
        yield case(f"S07_{width}",6,"1 7",[1,7],blades=4,width=width)
    yield case("S08_blank",6,"",[],error=READ)
    yield case("S08_text",6,"oops",[],error=EMPTY)
    yield case("S08_alloc",6,"ALL",[],error=ALLOC)
    for seed in (1,7):
        rng = Random(seed)
        for index in range(200):
            n = rng.randint(1,64)
            seq = [rng.randint(1,n) for _ in range(rng.randint(1,n))]
            if index%4==0:
                seq[rng.randrange(len(seq))] = rng.choice([0,n+1,-2])
            if index%7==0:
                seq[rng.randrange(len(seq))] = -9999
            spec = rng.choice([" ",",",", "]).join(map(str,seq))
            if index%3==0:
                spec = '"'+spec+'"'
            if len(seq)<n and -9999 in seq:
                seq = seq[:seq.index(-9999)]
            yield case(f"S09_{seed}_{index}",n,spec,seq,blades=rng.randint(1,3),
                       channels=rng.randint(0,1),error=EMPTY if not seq else "")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("build","saved","output"):
        parser.add_argument(key,type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--overlay",choices=("on","off"))
    mode.add_argument("--controls",action="store_true")
    args = parser.parse_args()
    pin,fc,flags,libs = build_parts(args.build.resolve())
    prev,dest = args.saved.resolve(),args.output.resolve()
    dest.mkdir(parents=True)
    records = list(cases())
    stream = ints(len(records))+b"".join(r[1] for r in records)
    (dest/"cases.bin").write_bytes(stream)
    def run(*cmd):
        sp.run(cmd,cwd=dest,check=True)
    obj = prev/"candidate.o"
    extra = []
    if args.overlay:
        obj = dest/"candidate.o"
        if args.overlay=="on":
            extra = build_nodal_cpp(dest)
        src = HERE.parents[1]/f"src/modules/aerodyn/src/{MODULE}.f90"
        run(fc,*flags,*(["-DOPENFAST_KOKKOS"] if extra else []),"-O3","-c",src,"-o",obj)
        refs = sp.check_output(["nm","-u",obj],text=True).split()
        for symbol in ("ofk_nodal_all_nodes","ofk_nodal_check_nodes"):
            if (symbol in refs)!=bool(extra):
                raise ValueError(symbol)
    run(fc,"-I",dest,"-I",prev,*flags,"-O0","-fcheck=all","-c",HERE/"l0_nodes.f90","-o","caller.o")
    def link(candidate,exe):
        run(fc,*flags,"-Wl,--stack,33554432","caller.o",prev/"oracle.o",candidate,*extra,*libs,"-o",exe)
    link(obj,"nodes.exe")
    run(dest/"nodes.exe")
    buf = (dest/"nodes.bin").read_bytes()
    pos = 0
    for tag,_,expected in records:
        actual = buf[pos:pos+len(expected)]
        if actual!=expected:
            i = next((i for i,(x,y) in enumerate(zip(actual,expected)) if x!=y),len(actual))
            raise ValueError(f"{tag} byte {i}: got {actual[i:i+60]!r}, expected {expected[i:i+60]!r}")
        pos += len(expected)
    if not buf or pos!=len(buf):
        raise ValueError("invalid stream size")
    print("verified",len(records),pos,sha256(buf).hexdigest(),flush=True)
    if not args.controls:
        return
    raw = (pin/f"modules/aerodyn/src/{MODULE}.f90").read_text()
    start = raw.index("SUBROUTINE AllBldNdOuts_SetParameters(")
    end = raw.index("END SUBROUTINE AllBldNdOuts_SetParameters",start)
    body = raw[start:end]
    for label,old,new in [
        ("base","p%BldNd_BlOutNd(i) = i","p%BldNd_BlOutNd(i) = i-1"),
        ("always","READ (LineStr, *,IOSTAT=IOS) p%BldNd_BlOutNd","READ (LineStr, *,IOSTAT=IOS) p%BldNd_BlOutNd\n         IOS=-1"),
        ("prefix","p%BldNd_NumNodesOut = I - 1","p%BldNd_NumNodesOut = I"),
        ("zero","p%BldNd_BlOutNd(I) <= 0","p%BldNd_BlOutNd(I) < 0"),
        ("upper","p%BldNd_BlOutNd(I) > p%NumBlNds","p%BldNd_BlOutNd(I) >= p%NumBlNds")]:
        if body.count(old)!=1:
            raise ValueError(label)
        folder = dest/label
        folder.mkdir()
        (folder/"cases.bin").write_bytes(stream)
        (folder/"mut.f90").write_text(raw[:start]+body.replace(old,new)+raw[end:])
        sp.run([fc,*flags,"-O3","-c","mut.f90","-o","mut.o"],cwd=folder,check=True)
        link(folder/"mut.o",folder/"mut.exe")
        result = sp.run([folder/"mut.exe"],cwd=folder,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors="replace")
        (folder/"failure.log").write_text(result.stdout)
        match = re.search(r"FAIL pair=(\d+) field=(\w+)",result.stdout)
        if not result.returncode or not match or "node mismatch" not in result.stdout:
            raise ValueError(label)
        print(label,records[int(match[1])-1][0],match[2],flush=True)


if __name__=="__main__":
    main()

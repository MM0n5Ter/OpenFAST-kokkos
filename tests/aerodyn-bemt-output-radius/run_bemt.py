"""Differential and live MHK checks for BEMT output radius."""
from pathlib import Path
import re
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0,str(HERE.parent/"aerodyn-read-blade-inputs"))
from run_blade import build_parts, check_api, IO

CPP = ROOT/"src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp"


sys.path.insert(0,str(HERE))
from fixture import generate


def run(primary,root,cfg,mode):
    build = primary.parent/("openfast-pin-"+cfg)
    saved = primary/"build-vtk-port"/(cfg+"-on")
    prior = ROOT/"build-rotor-scalars"
    pin,fc,flags,libs = build_parts(build)
    work = root/(mode+"-"+cfg)
    work.mkdir()
    objects = [saved/"setoutparam.o",ROOT/"build-blade-inputs"/("on-"+cfg)/"cant_angle.o",
               ROOT/"build-tower"/("on-"+cfg)/"tower.o"]
    if mode=="capture":
        from capture_bemt import record
        record(primary,build,pin,work,cfg,fc,flags,libs,[*objects,root/("on-"+cfg)/"calc_write_output.o"])
        return
    on = mode in ("on","control","coverage")
    if not on and mode not in ("pin","off"):
        raise ValueError(mode)
    coverage = mode=="coverage"
    caller = work/"l0_bemt_radius.f90"
    generate(caller)
    opts = ["-O0","--coverage"] if coverage else ["-O3"]
    oracle = saved/"oracle.o"

    def command(*args):
        sp.run(args,cwd=work,check=True)

    if coverage:
        command(fc,*flags,*opts,"-c",saved/"AeroDyn_IO_ref.f90","-o","oracle.o")
        oracle = work/"oracle.o"
    extra = []
    if mode!="pin":
        command(fc,*flags,*opts,*(["-DOPENFAST_KOKKOS"] if on else []),
                "-c",ROOT/"src"/IO,"-o","candidate.o")
        extra.append(work/"candidate.o")
        refs = sp.check_output(["nm","-u",work/"candidate.o"],text=True)
        suffix = "r4" if cfg=="r4" else "r8"
        for name in ("bemt_radius",):
            prefix = "ofk_output_"+name+"_"
            if re.findall(prefix+"r[48]",refs)!=([prefix+suffix] if on else []):
                raise ValueError("wrong binding")
    if on:
        source = CPP
        if mode=="control":
            source = work/"wrong.cpp"
            text = CPP.read_text()
            assert text.count("stride * blade")==1
            source.write_text(text.replace("stride * blade","nodes * blade"))
        command("g++","-std=c++20",*opts,"-ffp-contract=off","-fno-math-errno","-fno-trapping-math",
                "-c",source,"-o","calc_write_output.o")
        extra.extend([*objects,work/"calc_write_output.o"])
    exe = work/"radius.exe"
    command(fc,"-I",work,*flags,"-I",saved,"-O0","-fcheck=all","-Wl,--stack,33554432",
            caller,*extra,oracle,*libs,"-lstdc++",*(["--coverage"] if coverage else []),"-o",exe)
    result = sp.run([exe],cwd=work,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors="replace")
    (work/"run.log").write_text(result.stdout)
    print(result.stdout[-650:])
    if mode=="control":
        if not result.returncode or not re.search(r"radius 3.*AllOuts",result.stdout):
            raise ValueError("missed lost stride")
        return
    result.check_returncode()
    data = (work/"radius.bin").read_bytes()
    if len(data)!=406*3*(4 if cfg=="r4" else 8) or data!=(root/("pin-"+cfg)/"radius.bin").read_bytes():
        raise ValueError("stream mismatch")
    if coverage:
        command("gcov","-b","-c","oracle.o","candidate.o","calc_write_output.o")
    elif mode!="pin":
        check_api(prior/(mode+"-"+cfg),work)


if __name__=="__main__":
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),*sys.argv[3:])

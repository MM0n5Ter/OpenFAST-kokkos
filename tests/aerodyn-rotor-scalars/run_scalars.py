"""Differential and live FVW checks for rotor scalars."""
from pathlib import Path
import re
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0,str(HERE.parent/"aerodyn-read-blade-inputs"))
from run_blade import build_parts, capture, check_api, IO

CPP = ROOT/"src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp"


def instrument(source):
    text = source.read_text()
    speed = "      omega = Calc_Omega(u)"
    skew = "      m%AllOuts( RtSkew  ) = Calc_Chi0(m%V_diskAvg, m%V_dot_x) * R2D"
    for call,data in ((speed,"u%HubMotion%Orientation(:,:,1),u%HubMotion%RotationVel(:,1),omega"),
                      (skew,"m%V_diskAvg,m%V_dot_x,Calc_Chi0(m%V_diskAvg,m%V_dot_x),m%AllOuts(RtSkew)")):
        if text.count(call)!=1:
            raise ValueError(source)
        text=text.replace(call,call+f"""
      block
         integer :: f
         open(newunit=f,file='trace.bin',form='unformatted',access='stream',position='append')
         write(f) {data}
         close(f)
      end block""")
    return text


def run(primary,root,cfg,mode):
    build = primary.parent/("openfast-pin-"+cfg)
    saved = primary/"build-vtk-port"/(cfg+"-on")
    prior = ROOT/"build-radius"
    pin,fc,flags,libs = build_parts(build)
    work = root/(mode+"-"+cfg)
    work.mkdir()
    objects = [saved/"setoutparam.o",ROOT/"build-blade-inputs"/("on-"+cfg)/"cant_angle.o",
               ROOT/"build-tower"/("on-"+cfg)/"tower.o"]
    if mode=="capture":
        capture(build,pin,work,cfg,fc,flags,libs,[*objects,root/("on-"+cfg)/"calc_write_output.o"],
                probe=instrument,expected_bytes=3*(72+10*(4 if cfg=="r4" else 8)))
        return
    on = mode in ("on","control","coverage")
    if not on and mode not in ("pin","off"):
        raise ValueError(mode)
    coverage = mode=="coverage"
    caller = HERE/"l0_scalars.f90"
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
        for name in ("speed","skew"):
            prefix = "ofk_output_"+name+"_"
            if re.findall(prefix+"r[48]",refs)!=([prefix+suffix] if on else []):
                raise ValueError("wrong binding")
    if on:
        source = CPP
        if mode=="control":
            source = work/"wrong.cpp"
            text = CPP.read_text()
            assert text.count("velocity[i] * orientation[3 * i]")==1
            source.write_text(text.replace("velocity[i] * orientation[3 * i]","velocity[i] * orientation[i]"))
        command("g++","-std=c++20",*opts,"-ffp-contract=off","-fno-math-errno","-fno-trapping-math",
                "-c",source,"-o","calc_write_output.o")
        extra.extend([*objects,work/"calc_write_output.o"])
    exe = work/"scalars.exe"
    command(fc,"-I",work,*flags,"-I",saved,"-O0","-fcheck=all","-Wl,--stack,33554432",
            caller,*extra,oracle,*libs,"-lstdc++",*(["--coverage"] if coverage else []),"-o",exe)
    result = sp.run([exe],cwd=work,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors="replace")
    (work/"run.log").write_text(result.stdout)
    print(result.stdout[-650:])
    if mode=="control":
        if not result.returncode or not re.search(r"narrowed,[1-9]",result.stdout):
            raise ValueError("missed orientation transpose")
        return
    result.check_returncode()
    data = (work/"scalars.bin").read_bytes()
    if len(data)!=40000*(4 if cfg=="r4" else 8) or data!=(root/("pin-"+cfg)/"scalars.bin").read_bytes():
        raise ValueError("stream mismatch")
    if coverage:
        command("gcov","-b","-c","oracle.o","candidate.o","calc_write_output.o")
    elif mode!="pin":
        check_api(prior/(mode+"-"+cfg),work)


if __name__=="__main__":
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),*sys.argv[3:])

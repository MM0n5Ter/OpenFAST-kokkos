"""GNU differential caller and HelicalWake trace for ReadBladeInputs."""
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE.parent/"aerodyn-set-cant-angle"))
from run_cant import build_parts, check_api, output_object
from time_cant import outputs

IO = Path("modules/aerodyn/src/AeroDyn_IO.f90")
CPP = ROOT/"src/modules/kokkos/src/aerodyn-set-cant-angle/cant_angle.cpp"


def instrument(source):
    text = source.read_text()
    start = text.index("SUBROUTINE ReadBladeInputs (")
    i = text.index("   END DO", text.index("CALL ConvertLineToCols(",start))+len("   END DO")
    j = text.index("   !  -------------- END OF FILE", i)
    before = """
   block
      integer :: f
      open(newunit=f,file='trace.bin',form='unformatted',access='stream',position='append')
      associate(b=>BladeKInputFileData)
         write(f) b%NumBlNds,AeroProjMod,Indx(4),D2R,b%BlTwist,b%BlCrvAng,b%BlCrvAC
      end associate
      close(f)
   end block
"""
    after = """
   block
      integer :: f
      open(newunit=f,file='trace.bin',form='unformatted',access='stream',position='append')
      write(f) BladeKInputFileData%BlTwist,BladeKInputFileData%BlCrvAng,calcCrvAngle,ErrStat
      close(f)
   end block
"""
    return text[:i]+before+text[i:j]+after+text[j:]


def capture(build, pin, work, cfg, fc, flags, libs, objects, probe=instrument, expected_bytes=None):
    mod = build/"modules/aerodyn"
    driver = mod/"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    deck = ROOT/"build-cant"/("replay-"+cfg)
    base = outputs(deck/"pin")
    if len(base)!=1:
        raise ValueError(deck)
    for label, source in (("pin_trace",pin/IO),("on_trace",ROOT/"src"/IO),("on",None)):
        folder = work/label
        shutil.copytree(deck/"input",folder)
        overlay = label!="pin_trace"
        if source:
            (folder/"trace.f90").write_text(probe(source))
            defines = ["-DOPENFAST_KOKKOS"] if overlay else []
            sp.run([fc,*flags,*defines,"-O3","-c","trace.f90"],cwd=folder,check=True)
            obj = folder/"trace.o"
        else:
            obj = work.parent/("on-"+cfg)/"candidate.o"
        exe = folder/"driver.exe"
        sp.run([fc,*flags,"-Wl,--stack,33554432",driver,obj,*(objects if overlay else []),
                mod/"libaerodyn_driver_subs.a",mod/"libadilib.a",*libs,"-lstdc++","-o",exe],
               cwd=folder,check=True)
        with (folder/"log").open("xb") as log:
            sp.run([exe,"ad_driver.dvr"],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
        if "terminated normally" not in (folder/"log").read_text(errors="replace") or outputs(folder)!=base:
            raise ValueError(folder)
        if source:
            data = (folder/"trace.bin").read_bytes()
            if not data or (expected_bytes is not None and len(data)!=expected_bytes) or data!=(work/"pin_trace/trace.bin").read_bytes():
                raise ValueError("trace mismatch")
        print(label,"exact",flush=True)


def run(primary, root, cfg, mode):
    build = primary.parent/("openfast-pin-"+cfg)
    saved = primary/"build-vtk-port"/(cfg+"-on")
    prior = ROOT/"build-tower"
    pin, fc, flags, libs = build_parts(build)
    work = root/(mode+"-"+cfg)
    work.mkdir()
    candidate = root/("on-"+cfg) if mode=="capture" else work
    output = output_object(candidate, saved, compile_current=mode not in ("pin","off","capture"))
    objects = [saved/"setoutparam.o",output,prior/("on-"+cfg)/"tower.o"]
    if mode=="capture":
        capture(build,pin,work,cfg,fc,flags,libs,[*objects,root/("on-"+cfg)/"cant_angle.o"],
                expected_bytes=3*(20+256*(4 if cfg=="r4" else 8)))
        return
    on = mode in ("on","control","coverage","edges")
    if not on and mode not in ("pin","off"):
        raise ValueError(mode)
    coverage = mode in ("coverage","edges")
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
        wanted = "ofk_blade_angles_r4" if cfg=="r4" else "ofk_blade_angles_r8"
        if re.findall("ofk_blade_angles_r[48]",refs)!=([wanted] if on else []):
            raise ValueError("wrong binding")
    if on:
        source = CPP
        if mode=="control":
            source = work/"wrong.cpp"
            text = CPP.read_text()
            assert text.count("i < n && offset[i]")==1
            source.write_text(text.replace("i < n && offset[i]","i < n-1 && offset[i]").replace("*all_zero = (i == n);","*all_zero = (i == n-1);"))
        command("g++","-std=c++20",*opts,"-ffp-contract=off","-fno-math-errno","-fno-trapping-math",
                "-c",source,"-o","cant_angle.o")
        extra.extend([*objects,work/"cant_angle.o"])
    caller = "edges.f90" if mode=="edges" else "l0_blade.f90"
    exe = work/"blade.exe"
    command(fc,"-I",work,*flags,"-I",saved,"-O0","-fcheck=all","-Wl,--stack,33554432",
            HERE/caller,*extra,oracle,*libs,"-lstdc++",*(["--coverage"] if coverage else []),"-o",exe)
    result = sp.run([exe],cwd=work,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors="replace")
    (work/"run.log").write_text(result.stdout)
    print(result.stdout[-650:])
    if mode=="control":
        if not result.returncode or not re.search(r"FAIL pair\s+1\b",result.stdout) or "angle bits" not in result.stdout:
            raise ValueError("missed final offset")
        return
    result.check_returncode()
    if mode=="edges":
        if "PASS edge cases=8" not in result.stdout:
            raise ValueError("incomplete edge set")
        command("gcov","-b","-c","oracle.o","candidate.o","cant_angle.o")
        return
    data = (work/"blade.bin").read_bytes()
    if not data or data!=(root/("pin-"+cfg)/"blade.bin").read_bytes():
        raise ValueError("stream mismatch")
    if coverage:
        command("gcov","-b","-c","oracle.o","candidate.o","cant_angle.o")
    elif mode!="pin":
        check_api(prior/(mode+"-"+cfg),work)


if __name__=="__main__":
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),*sys.argv[3:])

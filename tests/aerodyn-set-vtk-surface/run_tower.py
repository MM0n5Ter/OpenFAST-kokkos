"""Pair AD_SetVTKSurface with the saved GNU Release oracle."""
from hashlib import sha256
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE.parent/"aerodyn-set-cant-angle"))
from run_cant import build_parts, check_api, output_object

SOURCE = Path("modules/aerodyn/src/AeroDyn_IO.f90")
CPP = ROOT/"src/modules/kokkos/src/aerodyn-set-vtk-default-blade-params/vtk_blade.cpp"


def capture(primary, build, work, cfg, pin, fc, flags, libs, objects):
    mod = build/"modules/aerodyn"
    driver = mod/"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    inputs = primary/"build-vtk-r5"/cfg
    baseline = {}
    for label, source in (("pin_trace", pin/SOURCE), ("on_trace", ROOT/"src"/SOURCE),
                          ("on", None)):
        path = work/label
        path.mkdir()
        overlay = label != "pin_trace"
        if source:
            text = source.read_text()
            start = text.index("subroutine AD_SetVTKSurface(")
            end = text.index("         else", text.index("VTK_Surface(iWT)%TowerRad(k) =", start))
            probe = text[:end]+"""
            block
               integer :: stream
               open(newunit=stream,file='tower.bin',access='stream',form='unformatted',status='new')
               write(stream) Mesh%NNodes,Mesh%position,VTK_Surface(iWT)%TowerRad
               close(stream)
            end block
"""+text[end:]
            (path/"trace.f90").write_text(probe)
            defines = ["-DOPENFAST_KOKKOS"] if overlay else []
            sp.run([fc, *flags, *defines, "-O3", "-c", "trace.f90"], cwd=path, check=True)
            io = path/"trace.o"
        else:
            io = work.parent/("on-"+cfg)/"candidate.o"
        exe = path/"driver.exe"
        sp.run([fc, *flags, "-Wl,--stack,33554432", driver, io, *(objects if overlay else []),
                mod/"libaerodyn_driver_subs.a", mod/"libadilib.a", *libs, "-lstdc++", "-o", exe],
               cwd=path, check=True)
        for case in ("mhk", "profiles"):
            folder = path/case
            shutil.copytree(inputs/case/"input", folder)
            with (folder/"driver.log").open("xb") as log:
                sp.run([exe, "ad_driver.dvr"], cwd=folder, stdout=log, stderr=sp.STDOUT, check=True)
            if "terminated normally" not in (folder/"driver.log").read_text(errors="replace"):
                raise ValueError(folder)
            def files(directory):
                return {p.name:p.read_bytes() for p in (directory/"vtk").iterdir() if p.is_file()}
            actual = files(folder)
            if actual != files(inputs/case/"pin") or sum("TowerSurface" in k for k in actual)!=2:
                raise ValueError(f"VTK mismatch {folder}")
            if source:
                data = (folder/"tower.bin").read_bytes()
                n = int.from_bytes(data[:4], "little")
                if n<3 or len(data)!=4+n*(16 if cfg=="r4" else 28) or data!=baseline.setdefault(case,data):
                    raise ValueError(f"tower record mismatch {folder}")
                print(label, case, n, sha256(data).hexdigest())
            print(label, case, len(actual), "exact files", flush=True)


def run(primary, root, cfg, mode):
    build = primary.parent/("openfast-pin-"+cfg)
    saved = primary/"build-vtk-port"/(cfg+"-on")
    prior = ROOT/"build-cant-simd"/("pure-on-"+cfg)
    pin, fc, flags, libs = build_parts(build)
    work = root/(mode+"-"+cfg)
    work.mkdir()
    on = mode in ("on", "coverage", "control", "capture")
    coverage = mode == "coverage"
    opts = ["-O0", "--coverage"] if coverage else ["-O3"]
    candidate = root/("on-"+cfg) if mode=="capture" else work
    if on and mode!="capture":
        sp.run(["g++", "-std=c++20", "-O3", "-ffp-contract=off", "-c",
                ROOT/"src/modules/kokkos/src/aerodyn-set-cant-angle/cant_angle.cpp",
                "-o", "cant_angle.o"], cwd=work, check=True)
    cant = candidate if (candidate/"cant_angle.o").exists() else prior
    objects = [saved/"setoutparam.o", output_object(candidate, saved, compile_current=on and mode!="capture"), cant/"cant_angle.o"]
    if mode == "capture":
        capture(primary, build, work, cfg, pin, fc, flags, libs,
                [*objects, root/("on-"+cfg)/"tower.o"])
        return
    if mode not in ("pin", "off", "on", "coverage", "control"):
        raise ValueError(mode)
    oracle = saved/"oracle.o"
    if coverage:
        sp.run([fc, *flags, *opts, "-c", saved/"AeroDyn_IO_ref.f90", "-o", "oracle.o"], cwd=work, check=True)
        oracle = work/"oracle.o"
    extra = []
    if mode != "pin":
        defines = ["-DOPENFAST_KOKKOS"] if on else []
        sp.run([fc, *flags, *defines, *opts, "-c", ROOT/"src"/SOURCE, "-o", "candidate.o"],
               cwd=work, check=True)
        extra.append(work/"candidate.o")
        refs = sp.check_output(["nm", "-u", work/"candidate.o"], text=True)
        expected = "ofk_vtk_tower_r4" if cfg=="r4" else "ofk_vtk_tower_r8"
        if re.findall("ofk_vtk_tower_r[48]",refs) != ([expected] if on else []):
            raise ValueError("wrong binding")
    if on:
        source = CPP
        if mode == "control":
            source = work/"wrong.cpp"
            text = CPP.read_text()
            assert text.count("const float delta = taper * length;")==1
            source.write_text(text.replace("const float delta = taper * length;",
                                           "const float delta = i == nodes-1 ? 0.f : taper * length;"))
        sp.run(["g++", "-std=c++20", *opts, "-ffp-contract=off", "-fno-math-errno",
                "-fno-trapping-math", "-c", source, "-o", "tower.o"], cwd=work, check=True)
        extra.extend([*objects, work/"tower.o"])
    exe = work/"tower.exe"
    sp.run([fc, "-I", work, *flags, "-I", saved, "-O0", "-fcheck=all", "-Wl,--stack,33554432",
            HERE/"l0_tower.f90", *extra, oracle, *libs, "-lstdc++",
            *(["--coverage"] if coverage else []), "-o", exe], cwd=work, check=True)
    result = sp.run([exe], cwd=work, stdout=sp.PIPE, stderr=sp.STDOUT, text=True, errors="replace")
    (work/"run.log").write_text(result.stdout)
    print(result.stdout[-650:])
    if mode=="control":
        if not result.returncode or not re.search(r"FAIL group,n,k\s+2\s+3\s+3\s",result.stdout):
            raise ValueError("missed final station error")
        return
    result.check_returncode()
    data = (work/"radii.bin").read_bytes()
    if len(data)!=27489*4 or data!=(root/("pin-"+cfg)/"radii.bin").read_bytes():
        raise ValueError("radius stream")
    if coverage:
        sp.run(["gcov", "-b", "-c", "oracle.o", "candidate.o", "tower.o"], cwd=work, check=True)
    elif mode!="pin":
        check_api(prior if on else ROOT/"build-cant"/("pure-off-"+cfg), work)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), *sys.argv[3:])

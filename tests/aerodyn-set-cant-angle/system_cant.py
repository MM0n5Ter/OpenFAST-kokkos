"""Incremental Windows CPU gates using copies of the last nodal archives."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent/name) for name in
                ("aerodyn-bld-nd-outs-set-out-param", "aerodyn-set-vtk-default-blade-params")]
from run_system import campaign, determinism, DRIVER, BINARIES
from check_api import exports, compare
from review_cpu import build_parts

BINDING = "ofk_cant_slopes_r8"


def link(build, prior, objects, dest, targets, *, tower=False, blade=False, radius=False, nodal=False):
    dest.mkdir(parents=True)
    archives = ("modules/aerodyn/libaerodynlib.a", "libofk_kernels.a")
    changes = [("AeroDyn_IO.f90.obj", "candidate.o", 1)]
    if nodal:
        changes = [("AeroDyn_AllBldNdOuts_IO.f90.obj","candidate.o",1),
                   ("nodal_output.cpp.obj","nodal.o",1)]
    elif blade:
        changes.append(("cant_angle.cpp.obj", "cant_angle.o", 1))
    elif tower:
        if (objects/"cant_angle.o").exists():
            changes.append(("cant_angle.cpp.obj", "cant_angle.o", 1))
        changes.append(("vtk_blade.cpp.obj", "tower.o", 1))
    elif not radius:
        changes.append(("cant_angle.cpp.obj", "cant_angle.o", 0))
        if (objects/"vtk_blade.o").exists():
            changes.append(("vtk_blade.cpp.obj", "vtk_blade.o", 1))
    if (objects/"calc_write_output.o").exists():
        changes.append(("calc_write_output.cpp.obj","calc_write_output.o",1))
    for lib in archives:
        shutil.copyfile(prior/Path(lib).name, dest/Path(lib).name)
    for member, source, expected in changes:
        archive = "libaerodynlib.a" if source=="candidate.o" else "libofk_kernels.a"
        members = sp.check_output(["ar", "t", dest/archive], text=True).splitlines()
        if members.count(member) != expected:
            raise ValueError(member)
        shutil.copyfile(objects/source, dest/member)
        sp.run(["ar", "r", archive, member], cwd=dest, check=True)
    for target in targets:
        dest_file = dest/target
        dest_file.parent.mkdir(parents=True, exist_ok=True)
        line = sp.check_output(["ninja", "-t", "commands", target.as_posix()], cwd=build, text=True).splitlines()[-1]
        cmd = line.split(" && ")[1].replace(str(target), str(dest_file))
        cmd = re.sub(r"(-Wl,--out-implib,)[^ ]+", lambda m: m[1]+str(dest_file)+".a", cmd)
        if " -o "+str(dest_file)+" " not in cmd or "&&" in cmd:
            raise ValueError(cmd)
        for lib in archives:
            if lib not in cmd:
                raise ValueError(lib)
            cmd = cmd.replace(lib, str(dest/Path(lib).name))
        (dest/(target.name+".link")).write_text(cmd)
        sp.run(cmd, cwd=build, check=True)
        symbols = sp.check_output(["nm", dest_file], text=True).split()
        required = {BINDING, "ofk_nodal_check_nodes"}
        if nodal:
            required.add("ofk_nodal_frame_r8")
        if radius:
            required.add("ofk_output_radius_r8")
        if blade or radius:
            required.add("ofk_blade_angles_r8")
        if radius or blade or tower or (objects/"vtk_blade.o").exists():
            required.add("ofk_vtk_tower_r8")
        if not required.issubset(symbols):
            raise ValueError(dest_file)
        print("linked", target, flush=True)


def main(primary, root, out, job):
    repo = HERE.parents[1]
    prior = repo/"build-nodes"
    build = repo/"build-nd5"
    linked = out/"linked"
    saved = primary/"build-vtk-port/r8-on"
    if job == "link":
        link(build, prior/"system/linked", root/"pure-on-r8", linked,
             [DRIVER, *BINARIES[2:]])
    elif job == "exports":
        for dll in BINARIES[3:]:
            compare(exports, prior/"system/linked"/dll, linked/dll)
    elif job == "omp":
        link(repo/"build-vtk/fomp", prior/"drivers/fomp", root/"pure-on-omp", out/"omp", [DRIVER])
    elif job == "reg":
        symbols = sp.check_output(["nm", build/BINARIES[1]], text=True).lower()
        if "setcantangle" in symbols or "ofk_cant_slopes" in symbols:
            raise ValueError("unit test requires relinking")
        with ThreadPoolExecutor(2) as pool:
            jobs = [pool.submit(campaign, primary, build, out/mode, mode,
                                relinked=linked, saved_unit=prior/"system") for mode in ("strict", "fast")]
            for future in jobs:
                future.result()
    elif job == "det":
        _, fc, flags, _ = build_parts(primary.parent/"openfast-pin-r8")
        fixture = out/"fixture"
        (fixture/"on-r8").mkdir(parents=True)
        (fixture/"r8").mkdir()
        shutil.copyfile(root/"pin-r8/angles.bin", fixture/"r8/angles.bin")
        sp.run([fc, "-I", root/"pure-on-r8", "-I", saved, *flags, "-O0", "-fcheck=all",
                "-c", HERE/"l0_cant.f90", "-o", "caller.o"], cwd=fixture/"on-r8", check=True)
        determinism(primary, build, out/"det", fixture, relinked=linked, oracle=saved/"oracle.o",
                    dump="angles.bin", binding=BINDING, generated_cases=True)
    else:
        raise ValueError(job)


if __name__ == "__main__":
    main(*(Path(s).resolve() for s in sys.argv[1:4]), sys.argv[4])

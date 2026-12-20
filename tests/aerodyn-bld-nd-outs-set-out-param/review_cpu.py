"""Incremental Windows GNU review. Keep original Ninja trees and L0 objects read-only."""
import argparse
from pathlib import Path
import math
import os
import re
import shutil
import subprocess as sp
import sys
import traceback

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output"))
from run_l0 import build_parts, MODULE
from compare_driver import run, stage

DRIVER = "modules/aerodyn/aerodyn_driver.exe"
DLLS = ["modules/aerodyn/libaerodyn_inflow_c_binding.dll", "modules/openfast-library/libopenfastlib.dll"]


def relink(old, out, objects, targets):
    out.mkdir(parents=True)
    archives = [("modules/aerodyn/libaerodynlib.a", MODULE+".f90.obj", "candidate.o")]
    if objects.name.startswith("on-"):
        archives.append(("libofk_kernels.a", "setoutparam.cpp.obj", "lookup.o"))
    for lib, member, obj in archives:
        if sp.check_output(["ar", "t", old/lib], text=True).splitlines().count(member) != 1:
            raise ValueError(f"unexpected archive member {member}")
        shutil.copyfile(old/lib, out/Path(lib).name)
        shutil.copyfile(objects/obj, out/member)
        sp.run(["ar", "r", Path(lib).name, member], cwd=out, check=True)
    # The current nodal module also references the C++ header writer.
    if objects.name.startswith("on-"):
        member = "nodal_output.cpp.obj"
        shutil.copyfile(objects/"nodal.o",out/member)
        sp.run(["ar","r","libofk_kernels.a",member],cwd=out,check=True)
    for target in targets:
        line = sp.check_output(["ninja", "-t", "commands", target], cwd=old, text=True).splitlines()[-1]
        cmd = line.split(" && ")[1]
        dest = out/target
        dest.parent.mkdir(exist_ok=True, parents=True)
        cmd = cmd.replace(target.replace("/", "\\"), str(dest))
        cmd = re.sub(r"(-Wl,--out-implib,)[^ ]+", lambda m: m[1]+str(dest)+".a", cmd)
        if " -o "+str(dest)+" " not in cmd or "&&" in cmd:
            raise ValueError(cmd)
        for lib, _, _ in archives:
            if lib not in cmd:
                raise ValueError(f"missing library {lib}")
            cmd = cmd.replace(lib, str(out/Path(lib).name))
        (out/(dest.name+".link")).write_text(cmd)
        sp.run(cmd, cwd=old, check=True)
        symbols = sp.check_output(["nm", dest], text=True).split()
        if ("ofk_nodal_channel_lookup" in symbols) != (len(archives)==2):
            raise ValueError(f"wrong linked implementation {dest}")
        print("linked", dest, flush=True)


def probe(root, work, builds, coverage):
    config = "r8" if coverage else "omp"
    prev = root/("on-"+config)
    _, fc, flags, libs = build_parts(builds/("openfast-pin-"+config))
    work.mkdir(parents=True)
    def run_cmd(*args, **opts):
        sp.run(args, cwd=work, check=True, **opts)
    if coverage:
        shutil.copyfile(prev/"cases.bin", work/"cases.bin")
        shutil.copyfile(prev/"oracle.f90", work/"oracle.f90")
        run_cmd(fc, *flags, "-O0", "-g", "--coverage", "-c", "oracle.f90", "-o", "oracle.o")
        args = ["--coverage", prev/"caller.o", "oracle.o"]
    else:
        shutil.copyfile(root/"olaf-r8/input.bin", work/"input.bin")
        args = ["-O3", HERE/"time_selection.f90", prev/"oracle.o"]
    exe = work/"probe.exe"
    run_cmd(fc, "-I", prev, *flags, "-Wl,--stack,33554432", *args, prev/"candidate.o",
            prev/"nodal.o", prev/"lookup.o", "-lstdc++", *libs, "-o", exe)
    with (work/("coverage.log" if coverage else "time.csv")).open("xb") as log:
        run_cmd(exe, stdout=log)
    if coverage:
        if (work/"pairs.bin").read_bytes() != (root/"r8/pairs.bin").read_bytes():
            raise ValueError("coverage run disagrees with saved pin")
        run_cmd("gcov", "-b", "-c", "oracle.gcno")
    print("completed", work, flush=True)


def saved(folder):
    result = {}
    for f in folder.glob("ad_driver*.out"):
        lines = f.read_bytes().splitlines()
        i = next(i for i, row in enumerate(lines) if row.split()[:1] == [b"Time"])
        if len(lines[i:]) < 3 or b"AB1N" not in lines[i]:
            raise ValueError(f)
        result[f.name] = lines[i:]
    if len(result) != (2 if folder.name == "ad_MultipleHAWT" else 1):
        raise ValueError(folder)
    return result


def drivers(root, prior, pin, rtest, resume=False):
    cases = ["ad_MultipleHAWT", "ad_B1n2_OLAF", "ad_MHK_RM1_Fixed"]
    variants = [("pin",pin), ("prior",prior), ("strict",root/"fomp"),
                ("prior-fast",prior), ("fast",root/"fomp")]
    for name, build in variants:
        os.environ["OFK_MODE"] = "fast" if name.endswith("fast") else "strict"
        dest = root/"decks"/name
        if not (resume and dest.exists()):
            stage(rtest, dest)
        for case in cases:
            folder = dest/"modules/aerodyn"/case
            if resume and (folder/"driver.log").exists():
                saved(folder)
                continue
            deck, = [f for f in folder.glob("*.dat") if b"OutList_Nodal" in f.read_bytes()]
            content, n = re.subn(rb'(?m)^([^\n]*OutList_Nodal[^\n]*\n)', rb'\1"cM"\n"CmA"\n"vUndxi"\n', deck.read_bytes())
            if n != 1:
                raise ValueError(deck)
            deck.write_bytes(content)
            run(build, folder)
    compare_decks(root)


def compare_decks(root):
    for case in ("ad_MultipleHAWT", "ad_B1n2_OLAF", "ad_MHK_RM1_Fixed"):
        data = {}
        for name in ("pin","prior","strict","prior-fast","fast"):
            folder = root/"decks"/name/"modules/aerodyn"/case
            if name != "pin":
                mode = b"fast" if name.endswith("fast") else b"strict"
                if b"OFK_MODE="+mode not in (folder/"driver.log").read_bytes():
                    raise ValueError(f"unconfirmed mode in {folder}")
            data[name] = saved(folder)
        if data["strict"] != data["pin"] or data["strict"] != data["prior"] or data["fast"] != data["prior-fast"]:
            raise ValueError(f"integrated results changed for {case}")
        for key, pin in data["pin"].items():
            fast = data["fast"][key]
            if fast[:2] != pin[:2] or len(fast) != len(pin):
                raise ValueError(f"header or shape mismatch for {case}")
            names = pin[0].split()
            if not all(any(x.endswith(s) for x in names) for s in (b"cM",b"CmA",b"vUndxi")):
                raise ValueError(f"missing injected names for {case}")
            peak, changed, where = 0., 0, "-"
            for step, (ref, obs) in enumerate(zip(pin[2:],fast[2:]),1):
                if not len(ref.split()) == len(obs.split()) == len(names):
                    raise ValueError(f"row width mismatch for {case}")
                for channel, x, y in zip(names,ref.split(),obs.split()):
                    delta = abs(float(x)-float(y))
                    if not math.isfinite(delta):
                        raise ValueError("non-finite result")
                    changed += int(delta != 0)
                    if delta > peak:
                        peak, where = delta, f"{channel.decode()}@{step}"
            print(case,key,len(pin)-2,len(names),changed,peak,where,sep=",")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("l0","vtk","primary","out"):
        parser.add_argument(key, type=Path)
    parser.add_argument("jobs", nargs="+")
    args = parser.parse_args()
    root, old, p, out = (x.resolve() for x in (args.l0,args.vtk,args.primary,args.out))
    failures = []
    for job in args.jobs:
        try:
            if job == "compare":
                compare_decks(out)
            elif job in ("coverage","time"):
                probe(root, out/job, p.parent, job=="coverage")
            elif job in ("drivers","resume"):
                drivers(out, old/"fomp", p/"build-nodal-gpin", p/"deps/openfast/reg_tests/r-test", job=="resume")
            elif job == "dll":
                relink(p/"build-nodal-main-omp", out/job, root/"on-r8", DLLS)
            else:
                label = {"r4":"on-r4","fomp":"on-omp","off":"off-r8"}[job]
                relink(old/"a5/off" if job=="off" else old/job, out/("off-a5" if job=="off" else job), root/label, [DRIVER])
        except Exception:
            traceback.print_exc()
            failures.append(job)
    if failures:
        sys.exit("failed: "+str(failures))


if __name__ == "__main__":
    main()

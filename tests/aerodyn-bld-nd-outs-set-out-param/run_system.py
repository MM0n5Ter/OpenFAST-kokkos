"""Run the registered Windows R6 cases and R7 checks in isolated result directories."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/"bemt"))
from compare_driver_outputs import read_payload

DRIVER = Path("modules/aerodyn/aerodyn_driver.exe")
R6 = "^aerodyn_utest$|OLAF|5MW_MRSemi_DLL_WSt_WavesIrr"
BINARIES = [DRIVER, Path("unit_tests/aerodyn_utest.exe"), Path("glue-codes/openfast/openfast.exe"),
            Path("modules/openfast-library/libopenfastlib.dll"),
            Path("modules/aerodyn/libaerodyn_inflow_c_binding.dll")]


def campaign(primary, build, dest, mode, *, relinked=None, saved_unit=None):
    source = primary/"build-bemt-full-resume"
    python = source/"py-retry/python.exe"
    wrapper = primary/"build-nodal-main-omp/retry.py"
    registered = sp.check_output(["ctest", "--test-dir", build, "--show-only=json-v1", "-R", R6])
    tests = json.loads(registered)["tests"]
    if len({test["name"] for test in tests}) != 17 or len(tests) != 17:
        raise ValueError("unexpected case inventory")
    dest.mkdir(parents=True)
    (dest/"cases.json").write_bytes(registered)
    for binary in BINARIES:
        target = dest/binary
        target.parent.mkdir(parents=True, exist_ok=True)
        root = build if relinked is None or binary.name=="aerodyn_utest.exe" else relinked
        shutil.copyfile(root/binary, target)
        if target.read_bytes() != (root/binary).read_bytes():
            raise ValueError(binary)
    base = Path("reg_tests/glue-codes/openfast/5MW_Baseline")
    shutil.copytree(source/"source/reg_tests/r-test/glue-codes/openfast/5MW_Baseline", dest/base)
    for dll in (build/base/"ServoData").glob("*.dll"):
        shutil.copyfile(dll, dest/base/"ServoData"/dll.name)
    env = dict(os.environ, OFK_MODE=mode, OMP_NUM_THREADS="1", OPENBLAS_NUM_THREADS="1",
               OMP_DYNAMIC="FALSE", PYTHONDONTWRITEBYTECODE="1", PYTHONUTF8="1")

    def run(test):
        name = test["name"]
        cmd = [s.replace(str(build),str(dest)).replace(build.as_posix(),dest.as_posix())
               for s in test["command"]]
        if not any(str(dest) in arg or dest.as_posix() in arg for arg in cmd):
            raise ValueError(f"unresolved output folder for {name}")
        unit = name == "aerodyn_utest"
        if unit and saved_unit is not None:
            prior = saved_unit/mode
            binary = Path("unit_tests/aerodyn_utest.exe")
            rc = json.loads((prior/"status.json").read_text())[name]
            if rc or (prior/binary).read_bytes()!=(dest/binary).read_bytes():
                raise ValueError("unit test changed or prior status failed")
            if "ofk_nodal_headers" in sp.check_output(["nm",dest/binary],text=True):
                raise ValueError("header code is linked into the test")
            (dest/(name+".reused")).write_text(str(prior))
            print(mode,name,"reused",rc,flush=True)
            return name,rc
        if not unit:
            if Path(cmd[3]).name.lower() == "python.exe":
                cmd[3] = str(python)
            cmd = [str(python), "-X", "utf8", "-B", str(wrapper), "--execute", *cmd[1:]]
        with (dest/(name+".log")).open("xb") as log:
            rc = sp.run(cmd, cwd=dest/("unit_tests" if unit else "reg_tests"),
                        env=env, stdout=log, stderr=sp.STDOUT).returncode
        print(mode, name, rc, flush=True)
        return name, rc

    with ThreadPoolExecutor(3) as pool:
        large = [pool.submit(run,t) for t in tests if t["name"].startswith("5MW_")]
        results = [run(t) for t in tests if not t["name"].startswith("5MW_")]
        results.extend(f.result() for f in large)
    (dest/"status.json").write_text(json.dumps(dict(results), indent=2))
    if any(rc for _,rc in results):
        raise ValueError(f"R6 failures in {dest}")


def determinism(primary, build, dest, l0, *, relinked=None, oracle=None,
                dump="pairs.bin", binding="ofk_nodal_channel_lookup", generated_cases=False):
    dest.mkdir(parents=True)
    case = primary/"deps/openfast/reg_tests/r-test/modules/aerodyn/ad_B1n2_OLAF"
    # Link the paired test caller against the newly built production archives.
    link = sp.check_output(["ninja","-t","commands",DRIVER.as_posix()],cwd=build,text=True)
    cmd = link.splitlines()[-1].split(" && ")[1]
    if relinked is not None:
        for lib in ("modules/aerodyn/libaerodynlib.a","libofk_kernels.a"):
            if lib not in cmd:
                raise ValueError(f"missing archive {lib}")
            cmd = cmd.replace(lib,str(relinked/Path(lib).name))
    objects = f"{l0/'on-r8/caller.o'} {oracle or l0/'on-r8/oracle.o'}"
    cmd, n = re.subn(r"\S*AeroDyn_Driver\.f90\.obj", lambda m: objects, cmd)
    exe = dest/"l0.exe"
    cmd = cmd.replace(str(DRIVER),str(exe))
    cmd = re.sub(r"(-Wl,--out-implib,)[^ ]+",lambda m:m[1]+str(exe)+".a",cmd)
    if n!=1 or " -o "+str(exe)+" " not in cmd or "libofk_kernels.a" not in cmd:
        raise ValueError(cmd)
    (dest/"l0.link").write_text(cmd)
    sp.run(cmd,cwd=build,check=True)
    if binding not in sp.check_output(["nm",exe],text=True).split():
        raise ValueError(f"missing binding {binding}")
    reference = (l0/"r8"/dump).read_bytes()
    if not reference:
        raise ValueError("empty reference")
    with (dest/"hashes.csv").open("x",newline="") as stream:
        writer = csv.writer(stream,lineterminator="\n")
        writer.writerow(["mode","run","threads","l0_bytes","l0_sha256","binary_sha256","text_sha256"])
        for mode in ("strict","fast"):
            first = None
            for index, threads in enumerate((1,1,4)):
                env = dict(os.environ,OFK_MODE=mode,OMP_NUM_THREADS=str(threads),OMP_DYNAMIC="FALSE",
                           OPENBLAS_NUM_THREADS="1")
                folder = dest/mode/str(index)
                shutil.copytree(case,folder,ignore=shutil.ignore_patterns("*.out*","*.log","vtk*"))
                deck = folder/"ad_driver.dvr"
                original = deck.read_bytes()
                data, fmt = re.subn(rb'(?m)^([ \t]*)"[^"\r\n]+"(?=[ \t]+OutFmt\b)',rb'\g<1>"ES26.17E3"',original)
                data, kind = re.subn(rb'(?m)^([ \t]*)2(?=[ \t]+OutFileFmt\b)',rb'\g<1>3',data)
                if (fmt,kind)!=(1,1):
                    raise ValueError("unexpected driver format")
                deck.write_bytes(data)
                if not generated_cases:
                    shutil.copyfile(l0/"r8/cases.bin",folder/"cases.bin")
                for label, command in [("l0",[exe]),("driver",[(relinked or build)/DRIVER,deck.name])]:
                    with (folder/(label+".log")).open("xb") as log:
                        sp.run(command,env=env,cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
                if ("OFK_MODE="+mode).encode() not in (folder/"driver.log").read_bytes():
                    raise ValueError("mode not confirmed")
                pairs = (folder/dump).read_bytes()
                if pairs != reference:
                    raise ValueError(f"paired output mismatch at {folder}")
                binary = b"".join(read_payload(folder/"ad_driver.outb"))
                rows = (folder/"ad_driver.out").read_bytes().splitlines(keepends=True)
                start = next(i for i,row in enumerate(rows) if row.split()[:1]==[b"Time"])
                if len(rows)-start!=62 or b"AB1N" not in rows[start] or not binary:
                    raise ValueError(f"empty or short deck at {folder}")
                text = b"".join(rows[start:])
                if first is None:
                    first = binary,text
                if first != (binary,text):
                    raise ValueError(f"nondeterministic result at {folder}")
                writer.writerow([mode,index,threads,len(pairs),*[sha256(buf).hexdigest() for buf in (pairs,binary,text)]])
                stream.flush()
                print(mode,index,threads,"exact",flush=True)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("primary","build","out","l0"):
        parser.add_argument(name,type=Path)
    parser.add_argument("job",choices=("strict","fast","det"))
    args = parser.parse_args()
    paths = args.primary.resolve(),args.build.resolve(),args.out.resolve()/args.job
    if args.job=="det":
        determinism(*paths,args.l0.resolve())
    else:
        campaign(*paths,args.job)

#!/usr/bin/env python3
"""Prepare paired inputs and run each solver as an independent process."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shlex
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
SOLVERS = {"aerodyn_driver": "modules/aerodyn/aerodyn_driver",
           "openfast": "glue-codes/openfast/openfast"}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def manifest(root, case):
    files = [root / case]
    if case.startswith("bar") or case == "profile":
        files.append(root / "BAR_Baseline")
    return "".join(f"{digest(p)}  {p.relative_to(root)}\n" for d in files
                   for p in sorted(d.rglob("*")) if p.is_file())


def prepare(work, rtest):
    inputs = work / "input"
    inputs.mkdir(parents=True)
    subprocess.run([sys.executable, HERE/"bar/prepare.py", "--rtest", rtest,
                    "--output", inputs], check=True)
    for name, options in [("ramp", []), ("holds", ["--plateaus"])]:
        subprocess.run([sys.executable, HERE/"phase-vi/prepare.py", work/name,
                        "--rtest", rtest, *options], check=True)
        (work/name/"input").rename(inputs/name)
        (work/name).rmdir()


def output(*cmd):
    return subprocess.check_output(cmd, text=True).strip()


def execute(run, binary, args, env, duration):
    # GNU Fortran progress reports delimit the loop. Keep profiling off for timing.
    inherited = {key: val for key, val in os.environ.items()
                 if not key.startswith(("OFK_", "KOKKOS_", "OMP_"))}
    start = time.perf_counter()
    marks = {}
    with (run/"stdout.log").open("wb") as log, subprocess.Popen(
            [binary, *args], cwd=run, env={**inherited, **env},
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as process:
        tail = b""
        while True:
            block = process.stdout.read1(65536)
            if not block:
                break
            now = time.perf_counter()
            log.write(block)
            tail += block
            for match in re.finditer(rb"Time:\s*(\d+) of \d+ seconds", tail):
                marks.setdefault(int(match[1]), now)
            tail = tail[-64:]
    wall = time.perf_counter() - start
    (run/"rc").write_text(f"{process.returncode}\n")
    (run/"time.txt").write_text(f"{wall:.9f}\n")
    stdout = (run/"stdout.log").read_bytes()
    if process.returncode or b"terminated normally" not in stdout or b"Precision: double" not in stdout:
        raise RuntimeError(f"Check {run}/stdout.log")
    if "OFK_MODE" in env and f"[ofk] OFK_MODE={env['OFK_MODE']}".encode() not in stdout:
        raise ValueError(f"Unexpected runtime mode in {run}")
    if 0 not in marks or duration not in marks or marks[duration] <= marks[0]:
        raise ValueError(f"Missing time loop markers in {run}")
    return wall, marks[duration] - marks[0]


def measure(work, builds, sources, hardware, selections):
    inputs = work/"input"
    cases = json.loads((inputs/"bar-cases.json").read_text())
    cases.update({"ramp": {"duration_s": 25, "steps": 6250},
                  "holds": {"duration_s": 104, "steps": 26000}})
    cpu = os.environ.get("B3_CPU") or platform.processor()
    if Path("/proc/cpuinfo").exists():
        cpu = re.search(r"model name\s*:\s*(.*)", Path("/proc/cpuinfo").read_text())[1]
    for build, threads, mode in selections:
        gpu = build == "cuda"
        tag = "pin" if build == "pin" else f"port-{mode}"
        label = tag + ("-h100" if gpu else "-serial" if hardware == "serial" else f"-omp{threads}")
        target = work/"runs"/label
        tree = builds / ("build-serial" if hardware == "serial" and build == "omp" else f"build-{build}")
        chip = output("nvidia-smi", "--query-gpu=name", "--format=csv,noheader") if gpu else ""
        if gpu and "H100" not in chip:
            raise ValueError(chip)
        target.mkdir(parents=True)
        shutil.copytree(inputs/"BAR_Baseline", target/"BAR_Baseline")
        env = {"OMP_NUM_THREADS": str(threads), "OPENBLAS_NUM_THREADS": "1",
               "OMP_PROC_BIND": "close", "OMP_PLACES": "cores", "GFORTRAN_UNBUFFERED_PRECONNECTED": "y"}
        if build != "pin":
            env.update(OFK_MODE=mode, OFK_TC="kokkos")
        meta = dict(label=label, cpu=cpu, gpu=chip, threads=threads, node=platform.node(),
                    job=os.getenv("SLURM_JOB_ID", ""), hardware=hardware, **sources)
        schedule = [(name, False) for name in cases if threads == 1 or name in
                    ("bar-45", "bar-90", "bar-135", "bar-180")]
        if build != "pin":
            schedule.append(("bar-180", True))
        for case, profile in schedule:
            name = "profile" if profile else case
            run = target / name
            shutil.copytree(inputs/case, run)
            checksums = manifest(target, name).replace("  profile/", "  bar-180/")
            if checksums != manifest(inputs, case):
                raise ValueError("Inconsistent inputs")
            (run/"input.sha256").write_text(checksums)
            solver, *args = shlex.split((run/"CMD").read_text())
            binary = tree/SOLVERS[solver]
            env["OFK_IV_PROFILE"] = str(int(profile))
            command = shlex.join(["env", *(f"{k}={v}" for k, v in env.items()), str(binary), *args])
            (run/"cmd.txt").write_text(command + "\n")
            print(label, name, flush=True)
            wall, loop = execute(run, binary, args, env, cases[case]["duration_s"])
            info = dict(**meta, case=case, profile=profile, binary_sha256=digest(binary),
                        wall_s=wall, loop_s=loop, **cases[case])
            (run/"run.json").write_text(json.dumps(info, indent=2) + "\n")
            print(f"  wall={wall:.4f} s loop={loop:.4f} s", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--builds", type=Path, default=Path.cwd())
    parser.add_argument("--repo", type=Path, default=HERE.parents[1])
    parser.add_argument("--pin", type=Path)
    parser.add_argument("--device", choices=["serial", "cpu", "both", "gpu"], default="both",
                        help="gpu: only the CUDA port runs (strict, fast), e.g. for repeated GPU timings")
    parser.add_argument("--prepare-only", action="store_true")
    a = parser.parse_args()
    pin = a.pin or a.repo/"deps/openfast"
    rtest = pin/"reg_tests/r-test"
    if not (a.work/"input").exists():
        prepare(a.work, rtest)
    if not a.prepare_only:
        refs = {k: output("git", "-C", str(p), "rev-parse", "HEAD")
                for k, p in (("pin", pin), ("port", a.repo), ("rtest", rtest))}
        matrix = []
        for n in ([] if a.device == "gpu" else [1] if a.device == "serial" else [1, 8]):
            matrix.extend([("pin", n, ""), ("omp", n, "strict"), ("omp", n, "fast")])
        if a.device in ("both", "gpu"):
            matrix.extend([("cuda", 8, "strict"), ("cuda", 8, "fast")])  # 8 host threads for the host-space parts
        measure(a.work, a.builds.resolve(), refs, a.device, matrix)

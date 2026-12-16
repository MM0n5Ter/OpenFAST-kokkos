"""Capture nodal calls at the original RotWriteOutputs boundary and replay them."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

from compare_driver import CASES, stage, enable_mhk
from run_l0 import HERE, MODULE, build_parts, run_checked


def instrument(source):
    call, = [line for line in source.splitlines() if "call Calc_WriteAllBldNdOutput(" in line]
    return source.replace(call, """         block
            use calc_write_output_l0b, only: capture_before, capture_after
            character(1200) :: stem
            call capture_before(stem,p,p_AD,u,RotInflow,x,m,m_AD,y,OtherState,xd,indx,iRot)
""" + call + """
            call capture_after(stem,u,y,m,ErrStat2,ErrMsg2)
         end block""")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("pin_build", "rtest", "destination"):
        parser.add_argument(key, type=lambda p: Path(p).resolve())
    parser.add_argument("--count", type=int, default=20)
    parser.add_argument("--replay-only", action="store_true")
    args = parser.parse_args()
    if args.count < 1:
        parser.error("--count must be positive")
    build, root = args.pin_build, args.destination
    pin, fc, flags, libs = build_parts(build)
    os.environ.setdefault("OMP_NUM_THREADS", "1")
    os.environ.update(OPENBLAS_NUM_THREADS="1", OMP_DYNAMIC="FALSE")
    root.mkdir(parents=True, exist_ok=args.replay_only)
    work = Path(tempfile.mkdtemp(dir=root))
    stack = ["-Wl,--stack,16777216"] if os.name == "nt" else []
    shared = HERE.parent / "aerodyn-calc-write-output"
    modules = HERE.parents[1] / "src/modules"
    flags += ["-O3"]

    def compile_f(*parts):
        run_checked([fc, *flags, *parts], work)

    compile_f("-c", shared / "l0b_capture.f90", "-o", "capture.o")
    if not args.replay_only:
        src = pin / "modules/aerodyn/src/AeroDyn.f90"
        (work / "probe.f90").write_text(instrument(src.read_text(encoding="utf8")), encoding="utf8")
        ext = ".obj" if os.name == "nt" else ".o"
        ad = build / "modules/aerodyn"
        driver = ad / f"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90{ext}"
        compile_f(*stack, driver, "probe.f90", "capture.o", ad / "libaerodyn_driver_subs.a",
                  ad / "libadilib.a", *libs, "-o", "probe.exe")
        stage(args.rtest, root / "captures")
        for case in CASES:
            folder = root / "captures/modules/aerodyn" / case
            enable_mhk(folder)
            snaps = folder / "snapshots"
            snaps.mkdir()
            os.environ.update(OFK_CAPTURE_DIR=str(snaps), OFK_CAPTURE_MAX=str(args.count))
            run_checked([work / "probe.exe", "ad_driver.dvr"], folder, folder / "capture.log")
            print("Captured", case, len(list(snaps.glob("*.in"))), flush=True)

    cpp = modules / "kokkos/src" / HERE.name / "nodal_output.cpp"
    run_checked(["g++", "-std=c++20", "-O3", "-ffp-contract=off", "-fno-trapping-math",
                 "-fno-math-errno", "-c", cpp, "-o", "nodal.o"], work)
    compile_f("-DOPENFAST_KOKKOS", "-c", modules / f"aerodyn/src/{MODULE}.f90", "-o", "candidate.o")
    for label, extra in (("pin", []), ("on", ["candidate.o", "nodal.o", "-lstdc++"])):
        compile_f(*stack, HERE / "l0b_replay.f90", "capture.o", *extra, *libs, "-o", label+".exe")
        for case in CASES:
            snaps = root / "captures/modules/aerodyn" / case / "snapshots"
            inputs = sorted(snaps.glob("*.in"))
            # The short two-turbine deck has four evaluations per rotor.
            required = min(args.count, 8) if case == "ad_MultipleHAWT" else args.count
            if len(inputs) != required:
                raise ValueError(f"Expected {required} inputs for {case}")
            profiles = set()
            for path in inputs:
                stem = work / f"{label}-{case}-{path.stem}"
                result, log = stem.with_suffix(".actual"), stem.with_suffix(".log")
                run_checked([work / (label+".exe"), path, result], work, log)
                expected = path.with_suffix(".expected").read_bytes()
                if not expected or expected != result.read_bytes():
                    raise ValueError(f"{label} differed for {path}")
                match = re.search(r"remap flags:\s+((?:\d+\s+){4}\d+)", log.read_text())
                if not match:
                    raise ValueError(f"No sibling restoration report in {log}")
                profiles.add(match[1])
            print(label, case, len(inputs), "exact", sorted(profiles), flush=True)


if __name__ == "__main__":
    main()

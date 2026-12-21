"""Compare setCantAngle against the saved renamed 12fa3fc module."""
import argparse
import gzip
from hashlib import sha256
from pathlib import Path
import re
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output"))
from run_l0 import build_parts


def check_api(saved, dest):
    def symbols(obj):
        text = sp.check_output(["nm", "-g", "--defined-only", obj], text=True)
        return sorted(re.findall(r"(?m)\b[A-Z] __aerodyn_io_MOD_\w+", text))

    before = symbols(saved/"candidate.o")
    if not before or before != symbols(dest/"candidate.o"):
        raise ValueError("changed module symbols")

    def module(folder):
        return " ".join(gzip.decompress((folder/"aerodyn_io.mod").read_bytes()).decode().split())

    previous, current = module(saved), module(dest)
    if current != previous:
        # GNU annotates these procedures after introducing array
        # calls. Only accept a new annotation at the exact procedure site.
        normalized = current
        for name, signature in (("setcantangle", "SUBROUTINE IMPLICIT_PURE"),
                                ("calc_maxradius", "FUNCTION PURE"),
                                ("calc_omega", "FUNCTION PURE"),
                                ("calc_chi0", "FUNCTION")):
            prefix = (f"'{name}' 'aerodyn_io' '' 1 ((PROCEDURE UNKNOWN-INTENT "
                      f"MODULE-PROC DECL UNKNOWN 0 0 {signature}")
            marker = prefix + " ARRAY_OUTER_DEPENDENCY)"
            if normalized.count(marker)==1 and previous.count(prefix+")")==1:
                normalized = normalized.replace(marker, prefix+")")
        # Line wrapping can separate an opening parenthesis from REAL.
        if normalized.replace("( REAL ", "(REAL ") != previous.replace("( REAL ", "(REAL "):
            raise ValueError("changed module interface")
    print(len(before), "symbols, metadata flag added:", current != previous)


def output_object(work, saved, *, compile_current=False):
    """Link a fresh output helper with new shims, or reuse a historical pair."""
    obj = work/"calc_write_output.o"
    if compile_current:
        src = ROOT/"src/modules/kokkos/src/aerodyn-calc-write-output/calc_write_output.cpp"
        sp.run(["g++", "-std=c++20", "-O3", "-ffp-contract=off", "-fno-math-errno",
                "-fno-trapping-math", "-c", src, "-o", obj], cwd=work, check=True)
    return obj if obj.exists() else saved/"calc_write_output.o"


def run(build, saved, dest, mode):
    pin, fc, flags, libs = build_parts(build)
    dest.mkdir(parents=True)
    old = saved/"oracle.o"
    suffix = "r8" if "-DOPENFAST_DOUBLE_PRECISION" in flags else "r4"
    on = mode in ("on", "coverage", "control", "array")
    coverage = mode in ("coverage", "array")
    opts = ["-O0", "--coverage"] if coverage else ["-O3"]
    flags = ["-I", dest, "-I", saved, *flags]
    objects = []

    def command(*args):
        sp.run(args, cwd=dest, check=True)

    if coverage:
        command(fc, *flags, *opts, "-c", saved/"AeroDyn_IO_ref.f90", "-o", "oracle.o")
        old = dest/"oracle.o"
    if mode == "pin":
        # Use the original module from the unmodified archive.
        flags = ["-I", build/"ftnmods", *flags]
    else:
        source = ROOT/"src/modules/aerodyn/src/AeroDyn_IO.f90"
        defines = ["-DOPENFAST_KOKKOS"] if on else []
        command(fc, *flags, *defines, *opts, "-c", source, "-o", "candidate.o")
        objects.append("candidate.o")
        refs = sp.check_output(["nm", "-u", "candidate.o"], cwd=dest, text=True)
        if re.findall("ofk_cant_slopes_r[48]", refs) != (["ofk_cant_slopes_"+suffix] if on else []):
            raise ValueError("wrong dispatch")
    if on:
        cpp = ROOT/"src/modules/kokkos/src"/HERE.name/"cant_angle.cpp"
        if mode == "control":
            text = cpp.read_text()
            assert text.count("derivative(z[0],") == 1
            cpp = dest/"wrong.cpp"
            cpp.write_text(text.replace("derivative(z[0],", "derivative(z[1],"))
        command("g++", "-std=c++20", *opts, "-ffp-contract=off", "-fno-math-errno",
                "-fno-trapping-math", "-c", cpp, "-o", "cant_angle.o")
        vtk = ROOT/"src/modules/kokkos/src/aerodyn-set-vtk-default-blade-params/vtk_blade.cpp"
        command("g++", "-std=c++20", "-O3", "-ffp-contract=off", "-fno-math-errno",
                "-fno-trapping-math", "-c", vtk, "-o", "vtk_blade.o")
        objects.extend(["cant_angle.o", "vtk_blade.o", saved/"setoutparam.o",
                        output_object(dest, saved, compile_current=True)])
    exe = dest/"cant.exe"
    caller = "array_cant.f90" if mode == "array" else "l0_cant.f90"
    command(fc, *flags, "-O0", "-fcheck=all", "-Wl,--stack,33554432", HERE/caller,
            *objects, old, *libs, "-lstdc++", *(["--coverage"] if coverage else []), "-o", exe)
    result = sp.run([exe], cwd=dest, stdout=sp.PIPE, stderr=sp.STDOUT, text=True, errors="replace")
    (dest/"run.log").write_text(result.stdout)
    print(result.stdout[:450], flush=True)
    if mode == "control":
        if not result.returncode or "angle bits" not in result.stdout or "FAIL group" not in result.stdout:
            raise ValueError("missed wrong evaluation point")
        return
    result.check_returncode()
    if coverage:
        command("gcov", "-b", "-c", "oracle.o", "candidate.o", "cant_angle.o")
    if mode == "array":
        if "PASS array cases=5" not in result.stdout:
            raise ValueError("incomplete array checks")
        return
    data = (dest/"angles.bin").read_bytes()
    if not data or "PASS pairs=403" not in result.stdout:
        raise ValueError("missing results")
    print(mode, len(data), sha256(data).hexdigest(), flush=True)
    if mode in ("on", "off"):
        check_api(saved, dest)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("build", "saved", "dest"):
        parser.add_argument(key, type=Path)
    parser.add_argument("mode", choices=["pin", "on", "off", "coverage", "control", "array"])
    args = parser.parse_args()
    run(args.build.resolve(), args.saved.resolve(), args.dest.resolve(), args.mode)

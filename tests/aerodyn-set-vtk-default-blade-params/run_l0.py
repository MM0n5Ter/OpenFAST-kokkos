"""GNU L0. Use an original OpenFAST Release build for the modules and archives."""
import argparse
from pathlib import Path
import os
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
PIN = "12fa3fc671502a40f1071d323c4dbfb522e29b3f"


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("build", type=Path)
    p.add_argument("destination", type=Path)
    p.add_argument("--repo", type=Path, default=HERE.parents[1])
    p.add_argument("--self", action="store_true", help="compare the pin to itself")
    p.add_argument("--probe", action="store_true", help="V01, E01, E02 only")
    p.add_argument("--off", action="store_true", help="compile the overlay Fortran fallback")
    p.add_argument("--candidate", type=Path, help="isolated C++ sensitivity control")
    p.add_argument("--diagnostics", action="store_true", help="add isolated E03-E05 probes")
    args = p.parse_args()
    build, work, repo = (x.resolve() for x in (args.build, args.destination, args.repo))
    cache = dict(re.findall(r"(?m)^(\w+):[^=\n]+=(.*)$", (build/"CMakeCache.txt").read_text()))
    pin = Path(cache["CMAKE_HOME_DIRECTORY"])
    if (subprocess.check_output(["git", "-C", pin, "rev-parse", "HEAD"], text=True).strip() != PIN
            or cache["CMAKE_BUILD_TYPE"] != "Release" or cache.get("CMAKE_PROJECT_INCLUDE")
            or cache.get("OPENFAST_KOKKOS") == "ON"):
        p.error("expected an unmodified Release build of 12fa3fc")
    if sum(map(bool, (args.self, args.off, args.candidate))) > 1:
        p.error("choose one candidate")
    work.mkdir(parents=True)
    src = Path("modules/aerodyn/src/AeroDyn_IO.f90")
    fc = cache["CMAKE_Fortran_COMPILER"]
    dp, omp = (cache[k] == "ON" for k in ("DOUBLE_PRECISION", "OPENMP"))
    flags = ["-cpp", "-DHAS_FORTRAN2008_FEATURES", "-ffree-line-length-none",
             "-fstack-reuse=none", "-ffp-contract=off", "-I", build/"ftnmods"]
    if dp:
        flags += ["-DOPENFAST_DOUBLE_PRECISION", "-fdefault-real-8", "-fdefault-double-8"]
    if omp:
        flags += ["-fopenmp"]

    def run(*cmd):
        subprocess.run(cmd, cwd=work, check=True)

    run(sys.executable, repo/"examples/fortran-kokkos/rename_modules.py",
        pin/src, "AeroDyn_IO_ref.f90", "AeroDyn_IO")
    run(fc, *flags, "-O3", "-c", "AeroDyn_IO_ref.f90", "-o", "oracle.o")
    candidate = pin/src if args.self else repo/"src"/src
    objects = []
    defines = []
    if not args.self and not args.off:
        defines.append("-DOPENFAST_KOKKOS")
        for unit, name in (("aerodyn-setoutparam", "setoutparam"),
                           ("aerodyn-calc-write-output", "calc_write_output"),
                           ("aerodyn-set-vtk-default-blade-params", "vtk_blade"),
                           ("aerodyn-set-cant-angle", "cant_angle")):
            source = repo/"src/modules/kokkos/src"/unit/(name+".cpp")
            if name == "vtk_blade" and args.candidate:
                source = args.candidate.resolve()
            run("g++", "-std=c++20", "-O3", "-ffp-contract=off", "-fno-math-errno",
                "-fno-trapping-math", "-c", source, "-o", name+".o")
            objects.append(name+".o")
    run(fc, *flags, *defines, "-O3", "-c", candidate, "-o", "candidate.o")
    libs = [build / f"modules/{lib}.a" for lib in (
        "aerodyn/libaerodynlib", "aerodyn/libaeroacousticslib", "aerodyn/libbasicaerolib",
        "seastate/libseastlib", "inflowwind/libifwlib", "version/libversioninfolib",
        "nwtc-library/libnwtclibs")]
    exe = work/"l0_vtk.exe"
    link = ["candidate.o", "oracle.o", *objects, *libs, cache["BLAS_openblas_LIBRARY"], "-lstdc++"]
    run(fc, *flags, "-O0", "-fcheck=bounds", HERE/"l0_vtk.f90", *link, "-o", exe)
    symbols = subprocess.check_output(["nm", "--defined-only", exe], text=True).lower()
    for name in ("aerodyn_io", "aerodyn_io_ref"):
        if symbols.count(f"__{name}_mod_ad_setvtkdefaultbladeparams\n") != 1:
            raise ValueError(f"missing or duplicate symbol for {name}")
    undefined = subprocess.check_output(["nm", "-u", work/"candidate.o"], text=True).lower()
    refs = re.findall(r"ofk_vtk_blade_r[48]", undefined)
    expected = [] if args.off or args.self else ["ofk_vtk_blade_r8" if dp else "ofk_vtk_blade_r4"]
    if refs != expected:
        raise ValueError(f"unverified VTK dispatch: {refs} vs {expected}")
    print("VTK dispatch:", refs or "Fortran", flush=True)
    print(f"R{8 if dp else 4} OPENMP={omp} threads={os.getenv('OMP_NUM_THREADS')} candidate={candidate}", flush=True)
    run(exe, "probe" if args.probe else "all")
    if args.diagnostics:
        sys.path.insert(0, str(HERE))
        from diagnostics import diagnostics
        diagnostics(work, pin, fc, flags, link)


if __name__ == "__main__":
    main()

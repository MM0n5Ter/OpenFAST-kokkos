"""Run a paired Calc_WriteOutput L0 against the frozen GNU OpenFAST archive."""
import argparse
from pathlib import Path
import re
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pin_build", type=lambda path: Path(path).resolve())
    parser.add_argument("destination", type=lambda path: Path(path).resolve())
    parser.add_argument("--coverage", action="store_true")
    parser.add_argument("--candidate", type=lambda path: Path(path).resolve(),
                        help="Standalone candidate source for sensitivity checks")
    parser.add_argument("--overlay", choices=("on", "off"),
                        help="Compile the repository overlay with the selected fallback setting")
    args = parser.parse_args()
    if args.overlay and args.candidate:
        parser.error("--overlay and --candidate are mutually exclusive")

    here = Path(__file__).resolve().parent
    repo = here.parents[1]
    pin = repo / "deps/openfast"
    build, work = args.pin_build, args.destination
    revision = subprocess.check_output(["git", "-C", pin, "rev-parse", "HEAD"], text=True).strip()
    if revision != "12fa3fc671502a40f1071d323c4dbfb522e29b3f":
        raise ValueError(f"Unexpected pin: {revision}")
    config = (build / "CMakeCache.txt").read_text()

    def value(key):
        match = re.search(rf"(?m)^{key}:[^=]+=(.*)$", config)
        if not match:
            raise ValueError(f"Missing cache setting {key}")
        return match[1]

    if Path(value("CMAKE_HOME_DIRECTORY")).resolve() != pin:
        raise ValueError("Expected a build of the frozen tree")
    if value("CMAKE_BUILD_TYPE") != "Release" or re.search(r"(?m)^OPENFAST_KOKKOS:BOOL=ON$", config):
        raise ValueError("Expected an original Release pin build")
    precision = value("DOUBLE_PRECISION")
    omp = value("OPENMP")
    flags = ["-cpp", "-DHAS_FORTRAN2008_FEATURES", "-ffree-line-length-none",
             "-fstack-reuse=none", "-ffp-contract=off", "-I", build / "ftnmods"]
    if precision == "ON":
        flags += ["-fdefault-real-8", "-fdefault-double-8", "-DOPENFAST_DOUBLE_PRECISION"]
    if omp == "ON":
        flags.append("-fopenmp")
    flags += ["-O0", "-g", "-fcheck=bounds", "--coverage"] if args.coverage else ["-O3"]
    work.mkdir(parents=True)

    def run(*command):
        subprocess.run(command, cwd=work, check=True)

    source = pin / "modules/aerodyn/src/AeroDyn_IO.f90"
    run(sys.executable, repo / "examples/fortran-kokkos/rename_modules.py",
        source, work / "AeroDyn_IO_ref.f90", "AeroDyn_IO")
    run("gfortran", *flags, "-c", "AeroDyn_IO_ref.f90", "-o", "oracle.o")
    objects = ["oracle.o"]
    candidate = args.candidate
    if args.overlay:
        candidate = repo / "src/modules/aerodyn/src/AeroDyn_IO.f90"
    if args.coverage or candidate:
        defines = ["-DOPENFAST_KOKKOS"] if args.overlay == "on" else []
        run("gfortran", *flags, *defines, "-c", candidate or source, "-o", "candidate.o")
        objects.append("candidate.o")
    if args.overlay == "on":
        cpp = repo / "src/modules/kokkos/src"
        for unit, name in (("aerodyn-setoutparam", "setoutparam"),
                           ("aerodyn-calc-write-output", "calc_write_output"),
                           ("aerodyn-set-vtk-default-blade-params", "vtk_blade"),
                           ("aerodyn-set-cant-angle", "cant_angle")):
            obj = name + ".o"
            cpp_flags = ["-g", "-O0", "--coverage"] if args.coverage else ["-O3"]
            run("g++", "-std=c++20", "-ffp-contract=off", *cpp_flags,
                "-c", cpp / unit / (name + ".cpp"), "-o", obj)
            objects.append(obj)
    libs = [build / f"modules/{name}.a" for name in (
        "aerodyn/libaerodynlib", "aerodyn/libaeroacousticslib", "aerodyn/libbasicaerolib",
        "seastate/libseastlib", "inflowwind/libifwlib",
        "nwtc-library/libnwtclibs", "version/libversioninfolib")]
    run("gfortran", *flags, here / "l0_calc_write_output.f90", *objects, *libs,
        "-lopenblas", "-lstdc++", "-o", "l0_calc_write_output.exe")
    print(f"R{'8' if precision == 'ON' else '4'}, OPENMP={omp}, "
          f"overlay={args.overlay or 'none'}, coverage={args.coverage}", flush=True)
    run(work / "l0_calc_write_output.exe")
    if args.coverage:
        run("gcov", "-b", "-c", "oracle.gcno")


if __name__ == "__main__":
    main()

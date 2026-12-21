"""Run the exact SetOutParam L0 using an existing GNU OpenFAST pin build."""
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
                        help="Optional AeroDyn_IO source. Defaults to the original archive.")
    parser.add_argument("--overlay", choices=("on", "off"),
                        help="Compile the repository overlay with the selected fallback setting.")
    args = parser.parse_args()
    if args.overlay and args.candidate:
        parser.error("--overlay and --candidate are mutually exclusive")
    here = Path(__file__).resolve().parent
    repo = here.parents[1]
    pin = repo / "deps/openfast"
    pin_head = subprocess.check_output(["git", "-C", pin, "rev-parse", "HEAD"], text=True).strip()
    if pin_head != "12fa3fc671502a40f1071d323c4dbfb522e29b3f":
        raise ValueError(f"Unexpected OpenFAST pin: {pin_head}")
    build = args.pin_build
    work = args.destination
    config = (build / "CMakeCache.txt").read_text()

    def value(key):
        match = re.search(rf"(?m)^{key}:[^=]+=(.*)$", config)
        if not match:
            raise ValueError(f"Missing cache setting: {key}")
        return match[1]

    if Path(value("CMAKE_HOME_DIRECTORY")).resolve() != pin:
        raise ValueError("The reference build must use the frozen source tree")
    if value("CMAKE_BUILD_TYPE") != "Release" or re.search(r"(?m)^OPENFAST_KOKKOS:BOOL=ON$", config):
        raise ValueError("Expected an original Release pin build")

    flags = ["-cpp", "-DHAS_FORTRAN2008_FEATURES", "-ffree-line-length-none",
             "-fstack-reuse=none", "-ffp-contract=off", "-I", build / "ftnmods"]
    precision = value("DOUBLE_PRECISION")
    omp = value("OPENMP")
    if precision == "ON":
        flags += ["-fdefault-real-8", "-fdefault-double-8", "-DOPENFAST_DOUBLE_PRECISION"]
    if omp == "ON":
        flags += ["-fopenmp"]
    coverage = ["--coverage", "-fcheck=bounds", "-g", "-O0"] if args.coverage else ["-O3"]
    work.mkdir(parents=True)

    def run(*command, **kwargs):
        subprocess.run(command, cwd=work, check=True, **kwargs)

    source = pin / "modules/aerodyn/src/AeroDyn_IO.f90"
    run(sys.executable, repo / "examples/fortran-kokkos/rename_modules.py",
        source, work / "AeroDyn_IO_ref.f90", "AeroDyn_IO")
    run("gfortran", *flags, *coverage, "-c", "AeroDyn_IO_ref.f90", "-o", "oracle.o")
    objects = ["oracle.o"]
    candidate = args.candidate
    if args.overlay:
        candidate = repo / "src/modules/aerodyn/src/AeroDyn_IO.f90"
    if candidate:
        defines = [] if args.overlay == "off" else ["-DOPENFAST_KOKKOS"]
        run("gfortran", *flags, *coverage, *defines,
            "-c", candidate, "-o", "candidate.o")
        objects.append("candidate.o")
    if args.overlay == "on":
        cpp = repo / "src/modules/kokkos/src"
        for unit, name in (("aerodyn-setoutparam", "setoutparam"),
                           ("aerodyn-calc-write-output", "calc_write_output"),
                           ("aerodyn-set-vtk-default-blade-params", "vtk_blade"),
                           ("aerodyn-set-cant-angle", "cant_angle")):
            obj = name + ".o"
            run("g++", "-std=c++20", "-ffp-contract=off", *coverage,
                "-c", cpp / unit / (name + ".cpp"), "-o", obj)
            objects.append(obj)
    libs = [build / f"modules/{name}.a" for name in (
        "aerodyn/libaerodynlib", "aerodyn/libaeroacousticslib", "aerodyn/libbasicaerolib",
        "nwtc-library/libnwtclibs", "version/libversioninfolib")]
    run("gfortran", *flags, *coverage, here / "l0_setoutparam.f90", *objects,
        *libs, "-lopenblas", "-lstdc++", "-o", "l0_setoutparam.exe")
    print(f"R{'8' if precision == 'ON' else '4'}, OPENMP={omp}, "
          f"overlay={args.overlay or 'none'}, coverage={args.coverage}", flush=True)
    run(work / "l0_setoutparam.exe")
    if args.coverage:
        run("gcov", "-b", "-c", "oracle.gcno")


if __name__ == "__main__":
    main()

"""GNU L0 coverage of the actual pin Brent loop with an analytic residual."""
import argparse
from pathlib import Path
import re
import subprocess
import sys

here = Path(__file__).resolve().parent
root = here.parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("pin_build", type=lambda s: Path(s).resolve())
parser.add_argument("dest", type=lambda s: Path(s).resolve())
args = parser.parse_args()
pin = args.pin_build
work = args.dest
work.mkdir(parents=True)
cache = (pin / "CMakeCache.txt").read_text()
flags = ["-ffree-line-length-none", "-cpp", "-ffp-contract=off", "-fstack-reuse=none",
         "-I", pin / "ftnmods"]
if "DOUBLE_PRECISION:BOOL=ON" in cache:
    flags += ["-fdefault-real-8", "-fdefault-double-8", "-DOPENFAST_DOUBLE_PRECISION"]
if "OPENMP:BOOL=ON" in cache:
    flags.append("-fopenmp")


def run(*command):
    subprocess.run(command, cwd=work, check=True)


rel = Path("modules/aerodyn/src/mod_root1dim.f90")
run(sys.executable, root / "examples/fortran-kokkos/rename_modules.py",
    root / "deps/openfast" / rel, work / "oracle.f90", "mod_root1dim")
# Keep the test residual module and all generated .mod files private to work.
run("gfortran", *flags, "-c", here / "l0_brent_solver.f90")
run("gfortran", *flags, "--coverage", "-c", "oracle.f90")
run("gfortran", *flags, "-DOPENFAST_KOKKOS", "-c", root / "src" / rel)
run("g++", "-std=c++20", "-ffp-contract=off", "-c", root / "src/modules/kokkos/src/bemt/bemt_projection.cpp")
libs = [pin / f"modules/{name}.a" for name in ("aerodyn/libaerodynlib", "aerodyn/libbasicaerolib",
                                               "nwtc-library/libnwtclibs", "version/libversioninfolib")]
run("gfortran", *flags, "--coverage", here / "check_brent_solver.f90",
    *work.glob("*.o"), *libs, "-lopenblas", "-lstdc++", "-o", "check.exe")
run(work / "check.exe")
run("gcov", "-b", "-c", "oracle.gcno")
covered = set()
decisions = {158, 160, 177, 185, 209, 211}
branches = {number: [] for number in decisions}
number = 0
for line in (work / "oracle.f90.gcov").read_text().splitlines():
    match = re.match(r"\s*(\d+)\*?:\s*(\d+):", line)
    if match and int(match[1]):
        number = int(match[2])
        covered.add(number)
    if number in decisions and line.startswith("branch"):
        hits = re.search(r"taken (\d+)", line)
        branches[number].append(int(hits[1]) if hits else 0)
missing = (decisions | {167, 173, 190, 213, 216, 219}) - covered
if missing:
    sys.exit(f"Uncovered pin decision or step lines: {sorted(missing)}")
for number, hits in branches.items():
    if len(hits) < 2 or not all(hits):
        sys.exit(f"Missing branch outcome at {number}: {hits}")

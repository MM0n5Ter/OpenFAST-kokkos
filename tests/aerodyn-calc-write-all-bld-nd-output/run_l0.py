"""Build L0 and isolated caller probes against a GNU Release build of 12fa3fc."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
PIN_REVISION = "12fa3fc671502a40f1071d323c4dbfb522e29b3f"
MODULE = "AeroDyn_AllBldNdOuts_IO"
LIBRARIES = (
    "aerodyn/libaerodynlib", "aerodyn/libaeroacousticslib", "aerodyn/libbasicaerolib",
    "seastate/libseastlib", "inflowwind/libifwlib", "version/libversioninfolib",
    "nwtc-library/libnwtclibs",
)


def build_parts(build):
    cache = (build / "CMakeCache.txt").read_text()

    def setting(key):
        match = re.search(rf"(?m)^{key}:[^=]+=(.*)$", cache)
        if not match:
            raise ValueError(f"{build}: missing {key}")
        return match[1]

    pin = Path(setting("CMAKE_HOME_DIRECTORY")).resolve()
    revision = subprocess.check_output(["git", "-C", pin, "rev-parse", "HEAD"], text=True).strip()
    if revision != PIN_REVISION or setting("CMAKE_BUILD_TYPE") != "Release":
        raise ValueError("Expected a Release build of frozen OpenFAST 12fa3fc")
    if re.search(r"(?m)^OPENFAST_KOKKOS:BOOL=ON$", cache):
        raise ValueError("Expected an original build")
    dp, omp = setting("DOUBLE_PRECISION"), setting("OPENMP")
    flags = ["-cpp", "-DHAS_FORTRAN2008_FEATURES", "-ffree-line-length-none",
             "-fstack-reuse=none", "-ffp-contract=off", "-I", build / "ftnmods"]
    if dp == "ON":
        flags += ["-fdefault-real-8", "-fdefault-double-8", "-DOPENFAST_DOUBLE_PRECISION"]
    if omp == "ON":
        flags.append("-fopenmp")
    libs = [build / f"modules/{lib}.a" for lib in LIBRARIES] + [setting("BLAS_openblas_LIBRARY")]
    print(f"DOUBLE_PRECISION={dp} OPENMP={omp} OMP_NUM_THREADS={os.getenv('OMP_NUM_THREADS', '1')}", flush=True)
    return pin, setting("CMAKE_Fortran_COMPILER"), flags, libs


def run_checked(command, cwd, log=None):
    if log is None:
        subprocess.run(command, cwd=cwd, check=True)
        return
    with log.open("wb") as output:
        result = subprocess.run(command, cwd=cwd, stdout=output, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(f"{command[0]} exited {result.returncode}\n{log.read_text(errors='replace')[-3500:]}")


def generate_channels(source, output):
    block = re.search(r"(?is)::\s*ValidParamAry\(\d+\).*?/\s*\)", source)[0]
    names = [token.strip() for token in re.findall(r'"([^"]+)"', block)]
    if len(names) != 169 or len(set(names)) != 169:
        raise ValueError("Unexpected frozen channel inventory")
    rows = [", ".join(f'"{x}"' for x in names[i:i+6]) for i in range(0, len(names), 6)]
    output.write_text("character(ChanLen), parameter :: stock_channels(*) = [character(ChanLen) :: &\n"
                      + ", &\n".join(rows) + "]\n", encoding="ascii")


def build_nodal_cpp(work):
    """Both C bindings are referenced by the same overlay Fortran object."""
    src = HERE.parents[1] / "src/modules/kokkos/src"
    objects = []
    for source, obj in (("aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp", "nodal.o"),
                        ("aerodyn-setoutparam/setoutparam.cpp", "lookup.o")):
        run_checked(["g++", "-std=c++20", "-O3", "-ffp-contract=off", "-fno-math-errno",
                     "-fno-trapping-math", "-c", src / source, "-o", obj], work)
        objects.append(obj)
    return objects + ["-lstdc++"]


def build_l0(pin, fc, flags, libs, work, candidate, debug, overlay):
    raw = pin / f"modules/aerodyn/src/{MODULE}.f90"
    source = raw.read_text(encoding="utf-8")
    run_checked([sys.executable, pin.parent.parent / "examples/fortran-kokkos/rename_modules.py",
                 raw, work / "oracle.f90", MODULE], work)
    generate_channels(source, work / "channel_inventory.inc")
    flags += ["-O0", "-g", "-fcheck=all", "--coverage"] if debug else ["-O3"]
    repo = HERE.parents[1]
    if overlay:
        candidate = repo / f"src/modules/aerodyn/src/{MODULE}.f90"
    extra = []
    if overlay == "on":
        extra = build_nodal_cpp(work)
    for src, obj in ((work / "oracle.f90", "oracle.o"), (candidate or raw, "candidate.o")):
        defines = ["-DOPENFAST_KOKKOS"] if extra and obj == "candidate.o" else []
        run_checked([fc, *flags, *defines, "-c", src, "-o", obj], work)
    exe = work / "l0.exe"
    run_checked([fc, *flags, "-I", work, HERE / "l0_all_blade_node.f90", "oracle.o", "candidate.o", *extra, *libs,
                 "-o", exe], work)
    return exe


def run_l0(exe, work, probe_only, debug, overlay):
    if not probe_only:
        log = work / "matrix.log"
        run_checked([exe], work, log)
        print(log.read_text(errors="replace"), end="", flush=True)
    results = []
    for mode in ("geomphi-oracle", "geomphi-original"):
        result = subprocess.run([exe, mode], cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        (work / f"{mode}.log").write_bytes(result.stdout)
        results.append(result.returncode)
        print(f"{mode} exit={result.returncode}", flush=True)
        if result.returncode == 0:
            print(result.stdout.decode(errors="replace").strip(), flush=True)
        elif not debug or b"w2b" not in result.stdout.lower():
            raise ValueError(f"{mode}: unexpected GeomPhi failure; see {work}")
    if overlay == "on" and debug:
        if results[1] != 0:
            raise ValueError("ON fallback must write ones even with bounds checking")
    elif results[0] != results[1]:
        raise ValueError(f"GeomPhi oracle and original exits differ: {results}")
    if debug and not probe_only:
        run_checked(["gcov", "-b", "-c", "oracle.gcno"], work)


VIND_PROBE = """         if (p%BldNd_NumOuts /= 2 .or. p%AA%numOuts /= 0) error stop 'unexpected probe deck'
         if (p%NumBlades /= 1 .or. p%BldNd_BladesOut /= 1) error stop 'unexpected probe rotor'
         probe_count = p%BldNd_NumNodesOut
         probe_first = p%NumOuts
         if (p%NumOuts == 0) then
            if (any(m%Vind_i /= probe_sentinel)) error stop 'nodal-only call changed m%Vind_i'
            if (any(y%WriteOutput(probe_first+1:probe_first+probe_count) /= probe_sentinel)) &
                 error stop 'VINDXI did not observe incoming m%Vind_i'
         else
            if (any(m%Vind_i == probe_sentinel)) error stop 'ordinary output did not populate m%Vind_i'
            if (any(y%WriteOutput(probe_first+1:probe_first+probe_count) /= &
                   m%Vind_i(1,p%BldNd_BlOutNd(1:probe_count),1))) error stop 'VINDXI disagrees with producer'
         endif
         do probe_node=1,probe_count
            probe_index=p%BldNd_BlOutNd(probe_node)
            probe_wing=p_AD%FVW%Bld2Wings(iRot,1)
            probe_vindx=-m_AD%FVW%W(probe_wing)%BN_UrelWind_s(1,probe_index)*m_AD%FVW%W(probe_wing)%BN_AxInd(probe_index)
            if (y%WriteOutput(probe_first+probe_count+probe_node) /= probe_vindx) error stop 'VINDX formula differs'
            if (probe_vindx == probe_sentinel) error stop 'VINDX indistinguishable from the sentinel'
         enddo
         print '(a,i0,a,i0)', 'VIND_PROBE ordinary=',p%NumOuts,' nodes=',probe_count
"""


def caller_probe(pin, build, fc, flags, libs, work, rtest):
    src = pin / "modules/aerodyn/src/AeroDyn.f90"
    source = src.read_text(encoding="utf-8")
    start, body, end = re.split(r"(?im)^(\s*subroutine RotWriteOutputs\b.*?)^\s*end subroutine RotWriteOutputs\s*$",
                                source, flags=re.S)
    begin = "   if (p%NumOuts > 0) then"
    call = next(line for line in body.splitlines() if "call Calc_WriteAllBldNdOutput(" in line)
    if body.count(begin) != 1 or body.count(call) != 1:
        raise ValueError("Unexpected pinned caller")
    body = body.replace(begin, """   real(ReKi), parameter :: probe_sentinel = -987.25_ReKi
   integer :: probe_count, probe_first, probe_node, probe_index, probe_wing
   real(ReKi) :: probe_vindx
   m%Vind_i = probe_sentinel
""" + begin)
    body = body.replace(call, call + "\n" + VIND_PROBE)
    traced = work / "AeroDyn_probe.f90"
    traced.write_text(start + "\n" + body + "\nend subroutine RotWriteOutputs\n" + end)
    run_checked([fc, *flags, "-O3", "-c", traced, "-o", "probe.o"], work)
    extension = ".obj" if os.name == "nt" else ".o"
    stack = ["-Wl,--stack,16777216"] if os.name == "nt" else []
    driver = build / f"modules/aerodyn/CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90{extension}"
    driver_libs = [build / f"modules/aerodyn/{name}.a" for name in ("libaerodyn_driver_subs", "libadilib")]
    exe = work / "aerodyn_probe.exe"
    run_checked([fc, *flags, *stack, driver, "probe.o", *driver_libs, *libs, "-o", exe], work)
    case = rtest / "modules/aerodyn/ad_B1n2_OLAF"
    for label, ordinary in (("nodal-only", ""), ("ordinary-control", '"RtAeroCp"\n')):
        folder = work / label
        shutil.copytree(case, folder, ignore=shutil.ignore_patterns("*.outb", "*.log", "*.html", "vtk", "vtk_fvw"))
        inp = folder / "AeroDyn.dat"
        deck = inp.read_text()
        deck, n = re.subn(r"(?m)^END of OutList section", ordinary + "END of OutList section", deck)
        if n != 1:
            raise ValueError("Missing ordinary OutList end")
        head, tail = deck.split("OutList_Nodal",1)
        line, _, values = tail.partition("\n")
        _, end_line, after = values.partition("END of input file")
        if not end_line:
            raise ValueError("Missing nodal OutList end")
        inp.write_text(head + "OutList_Nodal" + line + '\n"Vindxi"\n"Vindx"\n' + end_line + after)
        log = folder / "caller.log"
        run_checked([exe, "ad_driver.dvr"], folder, log)
        calls = re.findall(r"VIND_PROBE ordinary=(\d+) nodes=(\d+)", log.read_text(errors="replace"))
        if not calls or any(int(channels) != bool(ordinary) or int(nodes) < 1 for channels,nodes in calls):
            raise ValueError(f"{log}: missing or unexpected caller probes")
        print(f"PASS {label}: {len(calls)} live calls, {calls[0][1]} nodes each", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pin_build", type=lambda p: Path(p).resolve())
    parser.add_argument("destination", type=lambda p: Path(p).resolve())
    parser.add_argument("--debug", action="store_true")
    parser.add_argument("--probe-only", action="store_true", help="Isolate GeomPhi without the matrix")
    parser.add_argument("--caller", action="store_true", help="Build only the test-only pinned driver probe")
    parser.add_argument("--rtest", type=lambda p: Path(p).resolve())
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--overlay", choices=("on", "off"))
    source.add_argument("--candidate", type=lambda p: Path(p).resolve(),
                        help="Test a disposable source variant against the renamed pin")
    args = parser.parse_args()
    os.environ.setdefault("OMP_NUM_THREADS", "1")
    os.environ["OPENBLAS_NUM_THREADS"] = "1"
    if args.caller and (args.overlay or args.candidate or args.debug or args.probe_only):
        parser.error("--caller runs the isolated original Release driver only")
    pin, fc, flags, libs = build_parts(args.pin_build)
    args.destination.mkdir(parents=True)
    if args.caller:
        caller_probe(pin, args.pin_build, fc, flags, libs, args.destination, args.rtest or pin / "reg_tests/r-test")
    else:
        exe = build_l0(pin, fc, flags, libs, args.destination, args.candidate, args.debug, args.overlay)
        run_l0(exe, args.destination, args.probe_only, args.debug, args.overlay)


if __name__ == "__main__":
    main()

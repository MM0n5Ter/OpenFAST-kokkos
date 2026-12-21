"""Capture stock AeroDyn driver calls and replay through the public Fortran routine.

Requires a GNU/Ninja Release build of the frozen pin and its matching toolchain
on PATH. The runner builds isolated executables and leaves the pin build intact.
"""
import argparse
import csv
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
PIN = REPO / "deps/openfast"
CASES = ("ad_BAR_SineMotion", "ad_BAR_SineMotion_UA4_DBEMT3", "ad_B1n2_OLAF")
LIBRARIES = (
    "aerodyn/libaerodynlib", "aerodyn/libaeroacousticslib", "aerodyn/libbasicaerolib",
    "seastate/libseastlib", "inflowwind/libifwlib", "version/libversioninfolib",
    "nwtc-library/libnwtclibs",
)


def revision(path):
    return subprocess.check_output(["git", "-C", path, "rev-parse", "HEAD"], text=True).strip()


def replace_once(source, before, after):
    if source.count(before) != 1:
        raise ValueError(f"Unexpected Calc_WriteOutput capture anchor: {before!r}")
    return source.replace(before, after)


def instrument(source):
    first = source.index("SUBROUTINE Calc_WriteOutput(")
    last = source.index("\nCONTAINS", first)
    body = source[first:last]
    signature, _, rest = body.partition("\n")
    entry = "      ! start routine:"
    rest = replace_once(rest, entry, (
        "   character(1200) :: capture_stem\n"
        "   call capture_before(capture_stem, p, p_AD, u, RotInflow, x, m, m_AD, y, OtherState, xd, indx, iRot)\n\n"
        + entry
    ))
    return (source[:first] + signature + "\n"
            "   use calc_write_output_l0b, only: capture_before, capture_after\n"
            + rest + "\n   call capture_after(capture_stem, u, y, m, ErrStat, ErrMsg)\n"
            + source[last:])


def run_logged(command, cwd, log, env):
    with log.open("wb") as stream:
        proc = subprocess.run(command, cwd=cwd, env=env, stdout=stream, stderr=subprocess.STDOUT)
    if proc.returncode:
        raise RuntimeError(f"{command[0]} exited {proc.returncode}\n{log.read_text(errors='replace')[-4000:]}")


def enable_olaf_ordinary_outputs(deck):
    # The stock B1n2 deck requests only all-blade-node outputs. Add ordinary
    # blade and rotor channels in the disposable copy to reach this routine.
    source = deck.read_text()
    source, nblade = re.subn(r"(?m)^0(?=\s+NBlOuts\b)", "2", source)
    source, nodes = re.subn(r"(?m)^0(?=\s+BlOutNd\b)", "1,2", source)
    channels = '"RtAeroCp", "B1N1VRel", "B1N1Re", "B1N1Cl", "B1N2Fn"\n'
    source, outlist = re.subn(r"(?m)^END of OutList section", channels + "END of OutList section", source)
    if (nblade, nodes, outlist) != (1, 1, 1):
        raise ValueError(f"{deck}: expected the stock OLAF output configuration")
    deck.write_text(source)


def capture_cases(rtest, work, exe, count, env):
    captures = work / "captures"
    ignore = shutil.ignore_patterns("*.outb", "*.out", "*.log", "*.html", "vtk", "vtk_fvw")
    for name in ("5MW_Baseline", "AWT27"):
        rel = Path("glue-codes/openfast") / name
        shutil.copytree(rtest / rel, captures / rel, ignore=ignore)
    rel = Path("modules/aerodyn/BAR_Baseline")
    shutil.copytree(rtest / rel, captures / rel, ignore=ignore)
    for case in CASES:
        rel = Path("modules/aerodyn") / case
        folder = captures / rel
        shutil.copytree(rtest / rel, folder, ignore=ignore)
        if case == "ad_B1n2_OLAF":
            enable_olaf_ordinary_outputs(folder / "AeroDyn.dat")
        snapshots = folder / "snapshots"
        snapshots.mkdir()
        run_logged([exe, "ad_driver.dvr"], folder, folder / "capture.log",
                   dict(env, OFK_CAPTURE_DIR=str(snapshots), OFK_CAPTURE_MAX=str(count)))
        captured = len(list(snapshots.glob("*.in")))
        if captured != count:
            raise ValueError(f"{case}: expected {count} captures, got {captured}")
        print(f"Captured {case}: {captured} calls", flush=True)


def compare_result(expected, actual):
    a, b = expected.read_bytes(), actual.read_bytes()
    if len(a) != len(b) or not a:
        raise ValueError(f"{actual}: result length {len(b)}, expected nonempty {len(a)}")
    if a != b:
        first = next(i for i, (left, right) in enumerate(zip(a, b)) if left != right)
        raise ValueError(f"{actual}: first differing byte {first}, expected {a[first]}, got {b[first]}")


def replay_cases(work, exe, stage, count, env):
    out = Path(tempfile.mkdtemp(prefix=f"{stage}-", dir=work))
    results = {}
    for case in CASES:
        snapshots = work / "captures/modules/aerodyn" / case / "snapshots"
        inputs = sorted(snapshots.glob("*.in"))
        expected = sorted(snapshots.glob("*.expected"))
        if len(inputs) != count or [p.stem for p in inputs] != [p.stem for p in expected]:
            raise ValueError(f"{case}: expected {count} paired capture files, found {len(inputs)}/{len(expected)}")
        metrics = []
        for i, baseline in zip(inputs, expected, strict=True):
            prefix = out / f"{case}-{i.stem}"
            actual = prefix.with_suffix(".actual")
            log = prefix.with_suffix(".log")
            run_logged([exe, i, actual], out, log, env)
            compare_result(baseline, actual)
            match = re.fullmatch(r"wake/sample/internal-siblings/external-siblings/remap flags:\s+((?:\d+\s+){4}\d+)\s*",
                                 log.read_text(), re.M)
            if match is None:
                raise ValueError(f"{log}: missing mesh restoration counters")
            metrics.append(tuple(map(int, match[1].split())))
        profiles = "; ".join(f"{' '.join(map(str, row))} ({metrics.count(row)} calls)"
                             for row in sorted(set(metrics)))
        results[case] = profiles
        print(f"{stage} {case}: {len(inputs)} exact replays; {profiles}", flush=True)
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pin_build", type=lambda p: Path(p).resolve())
    parser.add_argument("destination", type=lambda p: Path(p).resolve())
    parser.add_argument("--rtest", type=lambda p: Path(p).resolve(), default=PIN / "reg_tests/r-test")
    parser.add_argument("--count", type=int, default=20)
    parser.add_argument("--replay-only", action="store_true", help="Reuse the existing frozen captures")
    args = parser.parse_args()
    if args.count < 1:
        parser.error("--count must be positive")
    if revision(PIN) != "12fa3fc671502a40f1071d323c4dbfb522e29b3f":
        raise ValueError("Expected the frozen OpenFAST 12fa3fc source")

    build, work = args.pin_build, args.destination
    cache = (build / "CMakeCache.txt").read_text()

    def setting(key):
        match = re.search(rf"(?m)^{key}:[^=]+=(.*)$", cache)
        if not match:
            raise ValueError(f"{build}: missing cache value {key}")
        return match[1]

    if Path(setting("CMAKE_HOME_DIRECTORY")).resolve() != PIN or setting("CMAKE_BUILD_TYPE") != "Release":
        raise ValueError("Expected a Release build of the frozen tree")
    if re.search(r"(?m)^OPENFAST_KOKKOS:BOOL=ON$", cache) or setting("CMAKE_GENERATOR") != "Ninja":
        raise ValueError("Expected a Ninja pin build without Kokkos")
    if revision(PIN / "reg_tests/r-test")[:7] != "dfb039d":
        raise ValueError("Expected the frozen r-test dfb039d checkout")
    flags = ["-cpp", "-DHAS_FORTRAN2008_FEATURES", "-ffree-line-length-none",
             "-fstack-reuse=none", "-O3", "-I", build / "ftnmods"]
    if setting("DOUBLE_PRECISION") == "ON":
        flags += ["-fdefault-real-8", "-fdefault-double-8", "-DOPENFAST_DOUBLE_PRECISION"]
    if setting("OPENMP") == "ON":
        flags += ["-fopenmp"]
    fc = setting("CMAKE_Fortran_COMPILER")
    cxx = setting("CMAKE_CXX_COMPILER")
    stack = ["-Wl,--stack,16777216"] if os.name == "nt" else []
    suffix = ".exe" if os.name == "nt" else ""
    libs = [build / f"modules/{name}.a" for name in LIBRARIES] + [setting("BLAS_openblas_LIBRARY")]
    driver_object = build / "modules/aerodyn/CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    if os.name != "nt":
        driver_object = driver_object.with_suffix(".o")
    driver_libs = [build / "modules/aerodyn" / n for n in ("libaerodyn_driver_subs.a", "libadilib.a")]
    pin_io = PIN / "modules/aerodyn/src/AeroDyn_IO.f90"
    work.mkdir(parents=True, exist_ok=args.replay_only)
    archive = Path(tempfile.mkdtemp(prefix="bin-", dir=work))
    env = dict(os.environ, OPENBLAS_NUM_THREADS="1", OMP_DYNAMIC="FALSE")
    env.setdefault("OMP_NUM_THREADS", "1")
    print(f"DOUBLE_PRECISION={setting('DOUBLE_PRECISION')}, OPENMP={setting('OPENMP')}, "
          f"OMP_NUM_THREADS={env['OMP_NUM_THREADS']}", flush=True)

    def compile_fortran(folder, *command):
        subprocess.run([fc, *flags, *command], cwd=folder, env=env, check=True)

    def compile_standalone(mode):
        path = archive / mode
        path.mkdir()
        exe = path / ("replay" + suffix)
        compile_fortran(path, "-c", HERE / "l0b_capture.f90", "-o", "capture.o")
        objects = ["capture.o"]
        if mode == "pin":
            compile_fortran(path, "-c", pin_io, "-o", "oracle.o")
            objects.append("oracle.o")
        else:
            overlay_src = REPO / "src/modules"
            compile_fortran(path, "-DOPENFAST_KOKKOS", "-c", overlay_src / "aerodyn/src/AeroDyn_IO.f90",
                            "-o", "candidate.o")
            objects.append("candidate.o")
            for unit, src in (("aerodyn-setoutparam", "setoutparam"), (HERE.name, "calc_write_output"),
                              ("aerodyn-set-vtk-default-blade-params", "vtk_blade"),
                              ("aerodyn-set-cant-angle", "cant_angle")):
                obj = src + ".o"
                subprocess.run([cxx, "-std=c++20", "-O3", "-ffp-contract=off", "-c",
                                overlay_src / f"kokkos/src/{unit}/{src}.cpp", "-o", obj],
                               cwd=path, env=env, check=True)
                objects.append(obj)
        compile_fortran(path, *stack, HERE / "l0b_replay.f90", *objects, *libs, "-lstdc++", "-o", exe)
        return exe

    if not args.replay_only:
        probe = archive / "probe"
        probe.mkdir()
        generated = probe / "AeroDyn_IO.f90"
        generated.write_text(instrument(pin_io.read_text()), encoding="utf-8")
        compile_fortran(probe, "-c", HERE / "l0b_capture.f90", "-o", "capture.o")
        compile_fortran(probe, "-c", generated, "-o", "instrumented.o")
        exe = probe / ("aerodyn_driver" + suffix)
        compile_fortran(probe, *stack, driver_object, "instrumented.o", "capture.o", *driver_libs, *libs, "-o", exe)
        capture_cases(args.rtest, work, exe, args.count, env)

    original = replay_cases(work, compile_standalone("pin"), "pin", args.count, env)
    overlay = replay_cases(work, compile_standalone("overlay"), "overlay", args.count, env)
    if original != overlay:
        raise ValueError("Mesh restoration profiles differ")
    with (work / "results.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("case", "paired_calls", "pin_differences", "overlay_differences",
                         "wake/sample/internal_siblings/external_siblings/remap_flags (per-profile frequency)"))
        writer.writerows((case, args.count, 0, 0, original[case]) for case in CASES)


if __name__ == "__main__":
    main()

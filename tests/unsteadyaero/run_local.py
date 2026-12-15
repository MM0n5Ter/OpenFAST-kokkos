#!/usr/bin/env python3
"""Build and check the frozen UA driver without cluster-specific tooling.

Run from any directory. Build products stay outside the frozen submodule.
An optional compiler prefix supplies CMake, Python/NumPy, Fortran and BLAS.
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import time


REPO = Path(__file__).resolve().parents[2]


def git_value(path: Path, *args: str) -> str:
    return subprocess.check_output(["git", "-C", str(path), *args], text=True).strip()


def run(command: list[str], logfile: Path, env: dict[str, str]) -> None:
    print(f"Running {logfile.stem} ...", flush=True)
    with logfile.open("w") as stream:
        stream.write(json.dumps(command) + "\n")
        stream.flush()
        result = subprocess.run(command, env=env, stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        print("\n".join(logfile.read_text(errors="replace").splitlines()[-35:]), file=sys.stderr)
        raise RuntimeError(f"Command failed ({result.returncode}); see {logfile}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-root", type=Path)
    parser.add_argument("--toolchain-prefix", type=Path)
    parser.add_argument("--fortran-compiler")
    parser.add_argument("--jobs", type=int, default=min(6, os.cpu_count() or 1))
    parser.add_argument("--baseline-only", action="store_true")
    parser.add_argument("--kokkos-root", type=Path,
                        help="Build and test the production UA overlay with this installed Kokkos")
    parser.add_argument("--require-cuda", action="store_true", help="Require a CUDA Kokkos install for the batch test")
    args = parser.parse_args()
    if args.require_cuda and not args.kokkos_root:
        parser.error("--require-cuda needs --kokkos-root")
    if args.baseline_only and args.kokkos_root:
        parser.error("--baseline-only and --kokkos-root select different test paths")
    kokkos = args.kokkos_root.expanduser().resolve() if args.kokkos_root else None
    if args.jobs < 1:
        parser.error("--jobs must be positive")

    revision = git_value(REPO, "rev-parse", "HEAD")
    root = (args.build_root or Path.home() / ".cache/openfast-kokkos" / f"ua-{revision[:7]}").expanduser().absolute()
    if any(c.isspace() for c in str(root)):
        parser.error("Use a build root without whitespace: upstream regression scripts do not quote paths")
    root.mkdir(parents=True, exist_ok=True)
    # CTest's upstream command generation also mishandles spaces in source paths.
    alias = root / "repo"
    if alias.is_symlink() or alias.exists():
        if alias.resolve() != REPO:
            parser.error(f"{alias} already points to another checkout")
    else:
        alias.symlink_to(REPO, target_is_directory=True)
    source = alias / "deps/openfast"
    rtest = source / "reg_tests/r-test"
    fixture = rtest / "modules/unsteadyaero/ua_redfreq/UA2.dvr"
    if not fixture.is_file():
        parser.error("Initialize deps/openfast and its reg_tests/r-test submodule first (see README.md)")
    contract = json.loads((REPO / "tests/unsteadyaero/contract.json").read_text())
    for checkout, expected in ((source, contract["upstream_commit"]), (rtest, contract["rtest_commit"])):
        if git_value(checkout, "rev-parse", "HEAD") != expected:
            parser.error(f"{checkout} is not at the contract's frozen commit {expected}")
        if git_value(checkout, "status", "--porcelain", "--untracked-files=no"):
            parser.error(f"{checkout} has tracked changes; the frozen oracle must be clean")

    env = os.environ.copy()
    env.update(OMP_NUM_THREADS="1", OPENBLAS_NUM_THREADS="1")
    prefix = args.toolchain_prefix.expanduser().absolute() if args.toolchain_prefix else None
    if prefix:
        env["PATH"] = str(prefix / "bin") + os.pathsep + env.get("PATH", "")
    cmake = shutil.which("cmake", path=env.get("PATH"))
    ctest = shutil.which("ctest", path=env.get("PATH"))
    if not cmake or not ctest:
        parser.error("CMake/CTest are required; activate a toolchain or pass --toolchain-prefix")
    python = str(prefix / "bin/python") if prefix else sys.executable
    fc = args.fortran_compiler or env.get("FC") or shutil.which("gfortran", path=env.get("PATH"))
    if not fc and prefix:
        candidates = sorted((prefix / "bin").glob("*-gfortran"))
        fc = str(candidates[0]) if candidates else None
    if not fc:
        parser.error("A Fortran compiler is required; pass --fortran-compiler")

    started = time.monotonic()
    manifest = {
        "utc": dt.datetime.now(dt.timezone.utc).isoformat(),
        "repository": revision,
        "openfast": git_value(source, "rev-parse", "HEAD"),
        "r_test": git_value(rtest, "rev-parse", "HEAD"),
        "platform": platform.platform(),
        "machine": platform.machine(),
        "fortran_compiler": fc,
        "python": python,
        "build_root": str(root),
        "scope": "UA upstream regression and production UA Kokkos oracle" if kokkos else "UA Fortran-only baseline",
        "kokkos_root": str(kokkos) if kokkos else None,
        "status": "running",
        "source_sha256": {
            str(path.relative_to(REPO)): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in [REPO / "deps/openfast/modules/aerodyn/src/UnsteadyAero.f90",
                         REPO / "tests/unsteadyaero/l0_ua.f90", REPO / "tests/unsteadyaero/CMakeLists.txt",
                         REPO / "tests/unsteadyaero/run_local.py"] if path.is_file()
        },
    }
    if kokkos:
        overlay = REPO / "src/modules/aerodyn/src/UnsteadyAero.f90"
        for path in [overlay, REPO / "tests/unsteadyaero/separation_witness.f90",
                     *(REPO / "src/modules/kokkos/src/unsteadyaero").glob("*"),
                     *(REPO / "tests/unsteadyaero").glob("l0_*_batch.cpp")]:
            if path.is_file():
                manifest["source_sha256"][str(path.relative_to(REPO))] = hashlib.sha256(path.read_bytes()).hexdigest()
    report = root / ("summary-kokkos.json" if kokkos else "summary.json")
    report.write_text(json.dumps(manifest, indent=2) + "\n")
    try:
        common = ["-DCMAKE_BUILD_TYPE=Release", "-DDOUBLE_PRECISION=ON", "-DOPENMP=OFF",
                  "-DBUILD_TESTING=ON", "-DBUILD_UNIT_TESTING=OFF", f"-DCMAKE_Fortran_COMPILER={fc}",
                  f"-DPython_EXECUTABLE={python}"]
        if prefix:
            common += [f"-DCMAKE_PREFIX_PATH={prefix}", "-DBLA_VENDOR=OpenBLAS"]
        if platform.system() == "Darwin":
            common += ["-DCMAKE_C_COMPILER=/usr/bin/clang", "-DCMAKE_CXX_COMPILER=/usr/bin/clang++"]
        baseline = root / "baseline"
        configure = [cmake, "-S", str(source), "-B", str(baseline)] + common
        if shutil.which("ninja", path=env.get("PATH")):
            configure += ["-G", "Ninja"]
        run(configure, root / "baseline-configure.log", env)
        run([cmake, "--build", str(baseline), "--target", "unsteadyaero_driver", "--parallel", str(args.jobs)],
            root / "baseline-build.log", env)
        manifest["baseline_build_settings"] = {
            line.split(":", 1)[0]: line.split("=", 1)[1]
            for line in (baseline / "CMakeCache.txt").read_text().splitlines()
            if "=" in line and line.startswith(("CMAKE_Fortran_COMPILER:", "CMAKE_Fortran_FLAGS:",
                                                "CMAKE_Fortran_FLAGS_RELEASE:", "DOUBLE_PRECISION:", "OPENMP:"))
        }
        run([ctest, "--test-dir", str(baseline), "-R", "^ua_redfreq$", "--output-on-failure", "--no-tests=error"],
            root / "baseline-regression.log", env)
        manifest["ua_redfreq"] = "PASS (UA2 and UA3)"
        run([python, str(alias / "tests/unsteadyaero/summarize_baseline.py"),
             "--source", str(source), "--build", str(baseline), "--output", str(root / "baseline-results.json")],
            root / "baseline-summary.log", env)
        manifest["baseline_results"] = str(root / "baseline-results.json")
        if not args.baseline_only:
            label = "oracle-kokkos" if kokkos else "oracle"
            l0 = root / label
            l0_options = ["-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_Fortran_COMPILER={fc}",
                          f"-DPython3_EXECUTABLE={python}", f"-DUA_TEST_KOKKOS={'ON' if kokkos else 'OFF'}"]
            if kokkos:
                l0_options.extend([f"-DKokkos_ROOT={kokkos}", f"-DUA_REQUIRE_CUDA={'ON' if args.require_cuda else 'OFF'}"])
            if prefix:
                l0_options += [f"-DCMAKE_PREFIX_PATH={prefix}", "-DBLA_VENDOR=OpenBLAS"]
            if platform.system() == "Darwin":
                l0_options += ["-DCMAKE_C_COMPILER=/usr/bin/clang"]
            run([cmake, "-S", str(alias / "tests/unsteadyaero"), "-B", str(l0),
                 f"-DOPENFAST_SOURCE={source}", f"-DOPENFAST_BUILD={baseline}"] + l0_options,
                root / f"{label}-configure.log", env)
            run([cmake, "--build", str(l0), "--parallel", str(args.jobs)], root / f"{label}-build.log", env)
            run([ctest, "--test-dir", str(l0), "--output-on-failure", "--no-tests=error"],
                root / f"{label}-tests.log", env)
            manifest["l0"] = f"PASS (see {label}-tests.log for individual checks)"
            manifest["l0_case_messages"] = [line for line in (l0 / "Testing/Temporary/LastTest.log").read_text().splitlines()
                                             if line.startswith("PASS ")]
        manifest["status"] = "PASS"
    except (RuntimeError, OSError) as error:
        manifest["status"] = "FAIL"
        manifest["error"] = str(error)
        print(error, file=sys.stderr)
    finally:
        manifest["elapsed_seconds"] = round(time.monotonic() - started, 3)
        manifest["frozen_source_status"] = git_value(source, "status", "--porcelain", "--untracked-files=no")
        manifest["r_test_status"] = git_value(rtest, "status", "--porcelain", "--untracked-files=no")
        if manifest["frozen_source_status"] or manifest["r_test_status"]:
            manifest["status"] = "FAIL"
            manifest["error"] = "Frozen source or reference data changed during the run"
        report.write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"{manifest['status']}: {report}")
    return 0 if manifest["status"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())

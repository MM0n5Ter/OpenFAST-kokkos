"""Capture real AD_SetVTKSurface calls and compare original, traced and ported drivers."""
import argparse
import csv
from hashlib import sha256
import os
from pathlib import Path
import re
import shutil
import subprocess
import xml.etree.ElementTree as ET

HERE = Path(__file__).resolve().parent
PIN = "12fa3fc671502a40f1071d323c4dbfb522e29b3f"
RTEST = "dfb039d20845b292c2df21fdf2dcbe1b1eb499b3"
# label, r-test directory, two output times, blade count, node count, expected fallback calls
CASES = [
    ("elliptic", "ad_EllipticalWingInf_OLAF", "200", 1, 40, 1),
    ("helix", "ad_HelicalWakeInf_OLAF", "0.2", 3, 51, 3),
    ("mhk", "ad_MHK_RM1_Fixed", "0.2", 2, 32, 2),
    ("profiles", "ad_MHK_RM1_Fixed", "0.2", 2, 32, 0),
    ("disabled", "ad_EllipticalWingInf_OLAF", "200", 1, 40, 0),
]


def instrument(source):
    """Insert a caller-side probe, leaving the helper and its status handling intact."""
    calls = [s for s in source.splitlines() if s.strip().startswith("call AD_SetVTKDefaultBladeParams(")]
    if len(calls) != 1 or not calls[0].endswith("; if (Failed()) return"):
        raise ValueError("unexpected fallback call")
    call = calls[0].split(";")[0]
    return source.replace(calls[0], f"""
            block
               integer :: f
               character(96) :: path
               write(path,'("call-",i0,"-",i0,".bin")') iWT,k
               open(newunit=f,file=path,status='new',action='write',form='unformatted',access='stream')
               associate(m => u_AD%rotors(iWT)%BladeMotion(k), &
                         c => InitOutData_AD%rotors(iWT)%BladeProps(k)%BlChord, &
                         b => VTK_Surface(iWT)%BladeShape(k))
                  write(f) storage_size(1._ReKi),iWT,k,m%NNodes,tipNode,rootNode,cylNode,size(c), &
                           errStat2,errMsg2,allocated(b%AirfoilCoords)
                  write(f) m%Position,c
{call}
                  write(f) errStat2,errMsg2,allocated(b%AirfoilCoords)
                  if (allocated(b%AirfoilCoords)) write(f) lbound(b%AirfoilCoords),ubound(b%AirfoilCoords),b%AirfoilCoords
                  write(f) m%Position,c
               end associate
               close(f)
            end block
            if (Failed()) return""")


def revision(path):
    return subprocess.check_output(["git", "-C", path, "rev-parse", "HEAD"], text=True).strip()


def build_programs(build, work, repo, config, pin):
    fc, cxx = config["CMAKE_Fortran_COMPILER"], config["CMAKE_CXX_COMPILER"]
    dp = config["DOUBLE_PRECISION"] == "ON"
    suffix = ".exe" if os.name == "nt" else ""
    module = build/"modules/aerodyn"
    driver = module/"CMakeFiles/aerodyn_driver.dir/src"/("AeroDyn_Driver.f90.obj" if suffix else "AeroDyn_Driver.f90.o")
    flags = ["-cpp", "-DHAS_FORTRAN2008_FEATURES", "-ffree-line-length-none",
             "-fstack-reuse=none", "-ffp-contract=off", "-O3", "-I", build/"ftnmods"]
    if dp:
        flags += ["-DOPENFAST_DOUBLE_PRECISION", "-fdefault-real-8", "-fdefault-double-8"]
    if config["OPENMP"] == "ON":
        flags.append("-fopenmp")
    stack = ["-Wl,--stack,16777216"] if suffix else []
    libs = [build/f"modules/{name}.a" for name in (
        "aerodyn/libaerodynlib", "aerodyn/libaeroacousticslib", "aerodyn/libbasicaerolib",
        "seastate/libseastlib", "inflowwind/libifwlib", "version/libversioninfolib",
        "nwtc-library/libnwtclibs")]
    libs += [config["BLAS_openblas_LIBRARY"], "-lstdc++"]
    driver_libs = [module/"libaerodyn_driver_subs.a", module/"libadilib.a"]
    executables = {"pin": module/("aerodyn_driver"+suffix)}
    cpp = []
    for unit, stem in (("aerodyn-setoutparam", "setoutparam"),
                       ("aerodyn-calc-write-output", "calc_write_output"),
                       ("aerodyn-set-vtk-default-blade-params", "vtk_blade"),
                       ("aerodyn-set-cant-angle", "cant_angle")):
        obj = work/(stem+".o")
        src = repo/"src/modules/kokkos/src"/unit/(stem+".cpp")
        subprocess.run([cxx, "-std=c++20", "-O3", "-ffp-contract=off", "-fno-math-errno",
                        "-fno-trapping-math", "-c", src, "-o", obj], check=True, cwd=work)
        cpp.append(obj)
    for label in ("pin", "pin_trace", "on", "on_trace"):
        folder = work/label
        folder.mkdir()
        overlay = label.startswith("on")
        extra = []
        if label != "pin":
            src = (repo/"src" if overlay else pin)/"modules/aerodyn/src/AeroDyn_IO.f90"
            if label.endswith("_trace"):
                temp = folder/src.name
                temp.write_text(instrument(src.read_text()))
                src = temp
            defines = ["-DOPENFAST_KOKKOS"] if overlay else []
            subprocess.run([fc, *flags, *defines, "-c", src, "-o", "io.o"], cwd=folder, check=True)
            extra = ["io.o"]
            if overlay:
                refs = subprocess.check_output(["nm", "-u", folder/"io.o"], text=True)
                if ("ofk_vtk_blade_r8" if dp else "ofk_vtk_blade_r4") not in refs:
                    raise ValueError("C++ call missing")
                extra += cpp
            exe = folder/("driver"+suffix)
            subprocess.run([fc, *flags, *stack, driver, *extra, *driver_libs, *libs, "-o", exe],
                           cwd=folder, check=True)
            executables[label] = exe
        if not label.endswith("_trace"):
            exe = folder/("replay"+suffix)
            subprocess.run([fc, *flags, *stack, HERE/"replay_vtk.f90", *extra, *libs, "-o", exe],
                           cwd=folder, check=True)
            executables[label+"_replay"] = exe
    return executables


def edit(path, pattern, replacement):
    changed, n = re.subn(pattern, replacement, path.read_bytes(), flags=re.M)
    if n != 1:
        raise ValueError(f"unexpected input field in {path}")
    path.write_bytes(changed)


def inputs(rtest, folder, case, label, end):
    shutil.copytree(rtest/"modules/aerodyn"/case, folder,
                    ignore=shutil.ignore_patterns("*.out*", "AnalyticalResults", "vtk", "vtk_fvw", "*.log"))
    deck = folder/"ad_driver.dvr"
    edit(deck, rb"^[ \t]*\S+(?=[ \t]+TMax\b)", end.encode())
    if label != "disabled":
        edit(deck, rb"^[ \t]*0(?=[ \t]+WrVTK\b)", b"2")
    if label == "mhk":
        files = list((folder/"Airfoils").glob("*.dat"))
        if len(files) != 9:
            raise ValueError("unexpected MHK polar set")
        for f in files:
            edit(f, rb'^[ \t]*@"[^"]+"(?=[ \t]+NumCoords\b)', b"0")


def surfaces(folder):
    return {f.relative_to(folder).as_posix(): f for f in folder.rglob("*")
            if f.suffix.lower() in {".vtp", ".vtk", ".vtu", ".pvd", ".vtm"}}


def blade_check(path, n, default):
    piece = ET.parse(path).find("./PolyData/Piece")
    count = int(piece.get("NumberOfPoints"))
    polys = int(piece.get("NumberOfPolys"))
    if not count or not polys or count % n or (default and count != 66*n):
        raise ValueError(f"bad blade dimensions {path}")
    coords = piece.find("Points/DataArray").text.split()
    faces = [int(i) for i in piece.find("Polys/DataArray[@Name='connectivity']").text.split()]
    ends = [int(i) for i in piece.find("Polys/DataArray[@Name='offsets']").text.split()]
    if (len(coords) != 3*count or len(ends) != polys or ends[-1] != len(faces)
            or min(faces) < 0 or max(faces) >= count or any(a >= b for a,b in zip([0]+ends, ends))):
        raise ValueError(f"invalid points or polygons {path}")
    return count, polys


def run_case(work, rtest, exes, case_info, manifest):
    label, case, end, blades, n, hits = case_info
    root = work/label
    inputs(rtest, root/"input", case, label, end)
    records = {}
    for mode in ("pin", "pin_trace", "on", "on_trace"):
        folder = root/mode
        shutil.copytree(root/"input", folder)
        with (folder/"driver.log").open("wb") as log:
            subprocess.run([exes[mode], "ad_driver.dvr"], cwd=folder, stdout=log,
                           stderr=subprocess.STDOUT, check=True)
        log = (folder/"driver.log").read_text(errors="replace")
        if log.count("Profile coordinates missing") != int(hits > 0) or "terminated normally" not in log:
            raise ValueError(f"unexpected driver log {folder}")
        files = surfaces(folder)
        if mode == "pin":
            base = files
        if base.keys() != files.keys():
            raise ValueError(f"file set mismatch {folder}")
        for name, path in files.items():
            if not path.stat().st_size or path.read_bytes() != base[name].read_bytes():
                raise ValueError(f"VTK byte mismatch {path}")
        if mode.endswith("_trace"):
            calls = {p.name:p for p in folder.glob("call-*.bin")}
            if set(calls) != {f"call-1-{i+1}.bin" for i in range(hits)}:
                raise ValueError(f"unexpected live calls {folder}")
            if mode == "pin_trace":
                records = calls
            for name, path in calls.items():
                if path.read_bytes() != records[name].read_bytes():
                    raise ValueError(f"live record differs {path}")
    names = [s for s in base if re.search(r"\.Blade\d+Surface\.", s)]
    expected = {f"ad_driver.Blade{i}Surface.{j:09}.vtp" for i in range(1,blades+1) for j in range(2)}
    if label == "disabled":
        if base:
            raise ValueError("WrVTK=0 produced files")
    elif {Path(x).name for x in names} != expected or len(names) != len(expected):
        raise ValueError(f"missing or extra blade frames {names}")
    for name, path in sorted(base.items()):
        shape = blade_check(path, n, hits) if name in names else ("","")
        manifest.writerow([label, name, *shape, path.stat().st_size, sha256(path.read_bytes()).hexdigest()])
    for name, path in sorted(records.items()):
        blade = int(path.stem.split("-")[-1])
        for variant in ("pin_replay", "on_replay"):
            result = subprocess.check_output([exes[variant], path], cwd=root, text=True)
            if result.split() != ["PASS","1",str(blade),str(n),str(132*n)]:
                raise ValueError(f"replay mismatch {variant} {path}")
        print(label, name, result.strip(), flush=True)
    print(label, "calls", hits, "VTK files", len(base), "blade frames", len(names), flush=True)


def summarize(work, config):
    """Keep compact fingerprints after successful live, replay and file comparisons."""
    with (work/"vtk.csv").open(newline="") as f:
        manifest = list(csv.DictReader(f))
    with (work/"summary.csv").open("w", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(["config","case","calls","r4_words","blade_frames","vtp","vtk","pin_replay",
                         "on_replay","files","record_sha256","manifest_sha256"])
        for label, _, _, _, nodes, hits in CASES:
            rows = [r for r in manifest if r["case"] == label]
            records = sorted((work/label/"pin_trace").glob("call-*.bin"))
            if len(records) != hits:
                raise ValueError(f"incomplete capture for {label}")
            rec = sha256(b"".join(f.read_bytes() for f in records)).hexdigest() if hits else ""
            vtk = sha256("".join(r["sha256"] for r in rows).encode("ascii")).hexdigest() if rows else ""
            status = "match" if hits else "n/a"
            writer.writerow([config, label, hits, 132*nodes*hits, sum(bool(r["points"]) for r in rows),
                             sum(r["file"].endswith(".vtp") for r in rows),
                             sum(r["file"].endswith(".vtk") for r in rows),
                             status, status, "match" if rows else "none", rec, vtk])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--repo", type=Path, default=HERE.parents[1])
    args = parser.parse_args()
    build, work = args.build.resolve(), args.destination.resolve()
    config = dict(re.findall(r"(?m)^(\w+):[^=\n]+=(.*)$", (build/"CMakeCache.txt").read_text()))
    pin = Path(config["CMAKE_HOME_DIRECTORY"])
    rtest = pin/"reg_tests/r-test"
    if (config.get("CMAKE_PROJECT_INCLUDE") or config.get("OPENFAST_KOKKOS") == "ON"
            or config["CMAKE_BUILD_TYPE"] != "Release" or revision(pin) != PIN or revision(rtest) != RTEST):
        parser.error("need an original 12fa3fc Release build with dfb039d data")
    os.environ["OPENBLAS_NUM_THREADS"] = "1"
    os.environ.setdefault("OMP_NUM_THREADS", "1")
    os.environ["OMP_DYNAMIC"] = "FALSE"
    print("DOUBLE_PRECISION", config["DOUBLE_PRECISION"], "OPENMP", config["OPENMP"],
          "threads", os.environ["OMP_NUM_THREADS"], flush=True)
    work.mkdir(parents=True)
    exes = build_programs(build, work, args.repo.resolve(), config, pin)
    with (work/"vtk.csv").open("w", newline="") as f:
        manifest = csv.writer(f, lineterminator="\n")
        manifest.writerow(["case","file","points","polygons","bytes","sha256"])
        for case_info in CASES:
            run_case(work, rtest, exes, case_info, manifest)
    precision = "r8" if config["DOUBLE_PRECISION"] == "ON" else "r4"
    summarize(work, "omp" if config["OPENMP"] == "ON" else precision)


if __name__ == "__main__":
    main()

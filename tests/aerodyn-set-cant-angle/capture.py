"""Trigger automatic angles on a private copy of the helical OLAF case."""
from pathlib import Path
import re
import shutil
import subprocess as sp
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_cant import build_parts, HERE, output_object


def capture(build, saved, candidate, dest):
    pin, fc, flags, libs = build_parts(build)
    test = pin/"reg_tests/r-test"
    revision = sp.check_output(["git.exe", "-C", test, "rev-parse", "HEAD"], text=True).strip()
    if not revision.startswith("dfb039d"):
        raise ValueError(revision)
    dest.mkdir(parents=True)
    source = (pin/"modules/aerodyn/src/AeroDyn_IO.f90").read_text()
    start = source.index("subroutine setCantAngle(")
    end = source.index("end subroutine setCantAngle", start)
    first = source.index("   NumBlNds = BladeKInputFileData%NumBlNds", start, end)
    probe = source[:first]+"""
   integer :: ofk_file
   open(newunit=ofk_file,file='cant.bin',access='stream',form='unformatted',position='append')
   associate(b=>BladeKInputFileData)
      write(ofk_file) b%NumBlNds,b%BlSpn,b%BlChord,b%BlTwist,b%BlCrvAC,b%BlCrvAng
   end associate
"""+source[first:end]+"""
   write(ofk_file) BladeKInputFileData%BlCrvAng
   close(ofk_file)
"""+source[end:]
    (dest/"probe.f90").write_text(probe)
    module = build/"modules/aerodyn"
    driver = module/"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    common = [module/"libaerodyn_driver_subs.a", module/"libadilib.a", *libs, "-lstdc++"]
    on = [candidate/"candidate.o", candidate/"cant_angle.o",
          saved/"setoutparam.o", output_object(candidate, saved),
          (candidate if (candidate/"vtk_blade.o").exists() else saved)/"vtk_blade.o"]

    def compile_program(*args):
        sp.run([fc, *flags, "-O3", "-Wl,--stack,33554432", *args], cwd=dest, check=True)

    compile_program(driver, "probe.f90", *common, "-o", "trace.exe")
    compile_program(driver, *on, *common, "-o", "on.exe")
    compile_program(HERE/"replay.f90", *on, *libs, "-lstdc++", "-o", "replay.exe")
    deck = dest/"input"
    shutil.copytree(test/"modules/aerodyn/ad_HelicalWakeInf_OLAF", deck,
                    ignore=shutil.ignore_patterns("*.out*", "AnalyticalResults"))
    blade = deck/"Helix_AeroDyn_blade.dat"
    rows = blade.read_text().splitlines()
    if rows[4].split()[3] != "BlCrvAng" or int(rows[3].split()[0]) != 51:
        raise ValueError(blade)
    for i in range(4, 57):
        fields = rows[i].split()
        del fields[3]
        rows[i] = "  ".join(fields)
    blade.write_text("\n".join(rows)+"\n")
    dvr = deck/"ad_driver.dvr"
    text = dvr.read_text()
    for key, value in (("TMax", "0.2"), ("OutFmt", '"ES26.17E3"'), ("OutFileFmt", "1")):
        text, count = re.subn(r'(?m)^[ \t]*\S+([ \t]+'+key+r'\b)', value+r'\g<1>', text)
        if count != 1:
            raise ValueError(key)
    dvr.write_text(text)
    compare(dest, module/"aerodyn_driver.exe")


def compare(dest, pin_driver=None):
    deck = dest/"input"
    for name, exe in (("pin", pin_driver), ("trace", dest/"trace.exe"),
                      ("on", dest/"on.exe")):
        work = dest/name
        if exe is not None:
            shutil.copytree(deck, work)
            with (work/"log").open("xb") as stream:
                sp.run([exe, "ad_driver.dvr"], cwd=work, stdout=stream, stderr=sp.STDOUT, check=True)
        if "terminated normally" not in (work/"log").read_text(errors="replace"):
            raise ValueError(name)
        lines = (work/"ad_driver.out").read_bytes().splitlines()
        body = lines[next(i for i,line in enumerate(lines) if line.split()[:1] == [b"Time"]):]
        if [float(row.split()[0]) for row in body[2:]] != [0.0, 0.1] or any(b"***" in row for row in body[2:]):
            raise ValueError(name)
        if name == "pin":
            baseline = body
        elif body != baseline:
            raise ValueError(f"{name} changed driver output")
    sp.run([dest/"replay.exe"], cwd=dest/"trace", check=True)


if __name__ == "__main__":
    capture(*(Path(arg).resolve() for arg in sys.argv[1:]))
    print("pass")

"""Capture one stock B1n2 OLAF setup in an isolated pin driver and replay the public overlay."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output"))
from run_l0 import build_parts, run_checked

BEFORE = """
   block
      integer :: stream, n
      character(1024) :: directory
      call get_environment_variable('OFK_CAPTURE_DIR', directory)
      if (len_trim(directory)==0) error stop 'missing capture directory'
      if (allocated(p%BldNd_OutParam).or.allocated(p%BldNd_BlOutNd)) error stop 'expected fresh setup'
      n=InputFileData%BldNd_NumOuts
      if (n<=0) error stop 'empty channel list'
      open(newunit=stream,file=trim(directory)//'/setup.bin',access='stream',form='unformatted',status='new')
      write(stream) 6,'config','i4',1,7,p%NumBlades,p%NumBlNds,p%MHK,p_AD%Wake_Mod,merge(1,0,p_AD%UA_Flag), &
         InputFileData%BldNd_BladesOut,n
      write(stream) 4,'spec','c1',1,len(InputFileData%BldNd_BlOutNd_Str),InputFileData%BldNd_BlOutNd_Str
      write(stream) 8,'requests','c1',2,len(InputFileData%BldNd_OutList(1)),n,InputFileData%BldNd_OutList(:n)
"""
AFTER = """
      include 'l0b_result.inc'
      close(stream)
   end block
"""


def unpack(data):
    def record(name, kind, *shape):
        nonlocal data
        header = (struct.pack("=i", len(name)) + name.encode() + kind.encode()
                  + struct.pack("="+"i"*(len(shape)+1), len(shape), *shape))
        if not data.startswith(header):
            raise ValueError(f"unexpected capture layout for {name}")
        size = 4 if kind == "i4" else 1
        for extent in shape:
            size *= extent
        content = data[len(header):len(header)+size]
        data = data[len(header)+size:]
        return content
    config = record("config", "i4", 7)
    _, _, _, wake, _, _, n = struct.unpack("=7i", config)
    if wake != 3 or n <= 0:
        raise ValueError("expected active OLAF nodal channels")
    inputs = config + record("spec", "c1", 1024) + record("requests", "c1", 20, n)
    return inputs, data


def campaign(build, work, previous):
    pin, fc, flags, libs = build_parts(build)
    work.mkdir(parents=True)
    source = (pin/"modules/aerodyn/src/AeroDyn.f90").read_text()
    call, = [line for line in source.splitlines() if "CALL AllBldNdOuts_SetParameters(" in line]
    (work/"probe.f90").write_text(source.replace(call, BEFORE + call + AFTER))
    stack = ["-Wl,--stack,33554432"] if os.name == "nt" else []
    root = build/"modules/aerodyn"
    ext = ".obj" if os.name == "nt" else ".o"
    driver = root/f"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90{ext}"
    run_checked([fc, *flags, "-I", HERE, "-O3", *stack, driver, "probe.f90",
                 root/"libaerodyn_driver_subs.a", root/"libadilib.a", *libs, "-o", "probe.exe"], work)
    case = work/"case"
    shutil.copytree(pin/"reg_tests/r-test/modules/aerodyn/ad_B1n2_OLAF", case,
                    ignore=shutil.ignore_patterns("*.out*", "*.log", "*.html", "vtk*"))
    os.environ["OFK_CAPTURE_DIR"] = str(work)
    run_checked([work/"probe.exe", "ad_driver.dvr"], case, work/"driver.log")
    inputs, expected = unpack((work/"setup.bin").read_bytes())
    (work/"input.bin").write_bytes(inputs)
    run_checked([fc, "-I", previous, "-I", HERE, *flags, *stack, "-O0", "-fcheck=all",
                 HERE/"l0b_selection.f90", previous/"candidate.o", previous/"nodal.o",
                 previous/"lookup.o", "-lstdc++", *libs, "-o", "replay.exe"], work)
    subprocess.run([work/"replay.exe"], cwd=work, check=True)
    if not expected or expected != (work/"actual.bin").read_bytes():
        raise ValueError("captured and replayed results differ")
    print("PASS ad_B1n2_OLAF", len(expected), sha256(expected).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("build", "work", "previous_on"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    campaign(args.build.resolve(), args.work.resolve(), args.previous_on.resolve())

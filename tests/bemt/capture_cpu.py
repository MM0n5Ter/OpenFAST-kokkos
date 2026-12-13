"""GNU R8 OpenMP driver probes and replay build. Use a fresh destination."""
import argparse
import os
import re
import statistics
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
PIN = HERE.parents[1] / "deps/openfast/modules/aerodyn/src"
FLAGS = "-O3 -fopenmp -ffree-line-length-none -fdefault-real-8 -fdefault-double-8 -fstack-reuse=none -ffp-contract=off".split()

# Numeric vectors use R8 also for small integer indices and boolean flags.
PROLOG = """
integer, save :: serial=0, cap=-1
integer :: fd, ih
character(1024), save :: folder
character(64) :: suffix
real(8) :: inputs(40), outputs(25)
if (cap < 0) then
   call get_environment_variable('OFK_CAPTURE_DIR',folder)
   call get_environment_variable('OFK_CAPTURE_MAX',suffix)
   cap=20
   if (len_trim(suffix)>0) read(suffix,*) cap
   if (len_trim(folder)==0) cap=0
end if
fd=0
if (serial<cap) then
   serial=serial+1
   write(suffix,'(i0)') serial
   open(newunit=fd,file=trim(folder)//'/TAG'//trim(suffix)//'.bin',access='stream',form='unformatted',status='new')
   inputs=0
   outputs=0
"""
BEFORE = """
   write(fd) 6,'inputs','r8',1,40,inputs
end if
"""
AFTER = """
   write(fd) 7,'outputs','r8',1,25,outputs
   close(fd)
end if
"""


def instrument(src, routine, anchor, tag, before, after):
    start = src.index("subroutine " + routine + "(")
    end = src.index("end subroutine " + routine, start)
    pos = src.index(anchor, start, end)
    return (src[:pos] + PROLOG.replace("TAG", tag) + before + BEFORE +
            src[pos:end] + "\nif(fd/=0) then\n" + after + AFTER + src[end:])


def probes(work, min_step):
    bem = (PIN / "BEMTUncoupled.f90").read_text(encoding="latin1")
    for num, anchor, out in [(0, "IsValidSolution  = .true.", "fzero"),
                             (2, "IsValidSolution  = .true.", "fzero_out")]:
        extra = "" if not num else """
   inputs(11:16)=[real(BEM_Mod,8),drdz,cantAngle,CHI0,merge(1d0,0d0,MomentumCorr),xVelCorr]
"""
        bem = instrument(bem, f"inductionFactors{num}", anchor, f"bem{num}_",
                         f"""
   inputs(1:10)=[{num}d0,real(B,8),r,chord,phi,cn,ct,Vx,Vy,F]
   inputs(17)=merge(1d0,0d0,wakerotation)
""" + extra, f"""
   outputs(1:6)=[{out},a_out,ap_out,k_out,kp_out,merge(1d0,0d0,IsValidSolution)]
""")
    (work / "bem.f90").write_text(bem, encoding="latin1")
    db = (PIN / "DBEMT.f90").read_text(encoding="latin1")
    db = instrument(db, "DBEMT_UpdateStates", "ErrStat = ErrID_None", "db_", """
   inputs(1:8)=[real(p%DBEMT_Mod,8),p%dt,p%tau1_const,p%k_0ye,t,real(n,8),utimes]
   if (allocated(p%spanRatio)) inputs(9)=p%spanRatio(i,j)
   inputs(10:15)=[u(1)%R_disk,u(1)%AxInd_disk,u(1)%Un_disk,u(1)%element(i,j)%vind_s,u(1)%element(i,j)%spanRatio]
   inputs(16:18)=[u(2)%element(i,j)%vind_s,u(2)%element(i,j)%spanRatio]
   inputs(19:20)=[merge(1d0,0d0,m%FirstWarn_tau1),merge(1d0,0d0,OtherState%areStatesInitialized(i,j))]
   inputs(21:24)=[x%element(i,j)%vind,x%element(i,j)%vind_1]
   if (p%DBEMT_Mod==3) then
      do ih=1,4
         inputs(21+4*ih:24+4*ih)=[OtherState%xdot(ih)%element(i,j)%vind,OtherState%xdot(ih)%element(i,j)%vind_1]
      end do
      inputs(10)=real(OtherState%n(i,j),8)
   end if
""", """
   outputs(1:8)=[x%element(i,j)%vind,x%element(i,j)%vind_1,OtherState%tau1,OtherState%tau2,real(errStat,8),merge(1d0,0d0,m%FirstWarn_tau1)]
   if (p%DBEMT_Mod==3) then
      outputs(9)=real(OtherState%n(i,j),8)
      do ih=1,4
         outputs(6+4*ih:9+4*ih)=[OtherState%xdot(ih)%element(i,j)%vind,OtherState%xdot(ih)%element(i,j)%vind_1]
      end do
   end if
""")
    db = db.replace("if (serial<cap) then", f"if (serial<cap .and. n>={min_step}) then")
    (work / "db.f90").write_text(db, encoding="latin1")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--min-step", type=int, default=0, help="First DBEMT step to capture")
    parser.add_argument("--polar", action="store_true", help="Set BEM_Mod=2 on copied decks")
    for arg in ("pin_build", "l0", "stage", "dest"):
        parser.add_argument(arg, type=lambda value: Path(value).resolve())
    parser.add_argument("cases", nargs="+")
    args = parser.parse_args()
    pin, work = args.pin_build, args.dest
    work.mkdir(parents=True)
    probes(work, args.min_step)
    libs = [pin / f"modules/{name}.a" for name in (
        "aerodyn/libaerodyn_driver_subs", "aerodyn/libadilib", "aerodyn/libaerodynlib",
        "aerodyn/libaeroacousticslib", "aerodyn/libbasicaerolib", "seastate/libseastlib",
        "inflowwind/libifwlib", "version/libversioninfolib", "nwtc-library/libnwtclibs")]
    common = ["gfortran", *FLAGS, "-I", pin / "ftnmods"]
    driver = pin / "modules/aerodyn/CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    subprocess.run([*common, "db.f90", "bem.f90", driver, *libs, "-lopenblas",
                    "-Wl,--stack,16777216", "-o", "probe.exe"], cwd=work, check=True)
    replay = work / "replay"
    replay.mkdir()
    objects = []
    includes = []
    for unit in ("bemt", "dbemt"):
        tree = args.l0 / f"{unit}-omp"
        includes.extend(["-I", tree])
        objects.extend(p for p in (tree / f"CMakeFiles/l0_{unit}.dir").rglob("*.obj")
                       if not p.name.startswith("l0_"))
    subprocess.run(["gfortran", *FLAGS, *includes, "-I", pin / "ftnmods", HERE / "replay_cpu.f90",
                    HERE / "time_helpers.f90", *objects, *libs, "-lopenblas", "-lstdc++", "-o", "replay.exe"], cwd=replay, check=True)
    for name in ("5MW_Baseline", "AWT27"):
        rel = Path("glue-codes/openfast") / name
        shutil.copytree(args.stage.parents[1] / rel, work / rel)
    decks = work / "modules/aerodyn"
    for case in ["BAR_Baseline", *args.cases]:
        if case == "BAR_Baseline" and not (args.stage / case).exists():
            continue
        shutil.copytree(args.stage / case, decks / case, ignore=shutil.ignore_patterns("*.outb", "*.log"))
    for case in args.cases:
        folder = work / case
        folder.mkdir()
        if args.polar:
            changes = 0
            for path in (decks / case).glob("*.dat"):
                data, n = re.subn(rb"(?m)^([ \t]*)1(?=[ \t]+BEM_Mod\b)", rb"\g<1>2", path.read_bytes())
                if n:
                    path.write_bytes(data)
                    changes += n
            if changes != 1:
                raise ValueError(f"Expected one BEM_Mod in {case}")
        env = dict(os.environ, OFK_CAPTURE_DIR=str(folder), OMP_NUM_THREADS="1", OPENBLAS_NUM_THREADS="1")
        with (folder / "driver.log").open("wb") as log:
            subprocess.run([work / "probe.exe", "ad_driver.dvr"], cwd=decks / case,
                           env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
        for tag in ("bem2_" if args.polar else "bem0_", "db_"):
            records = sorted(folder.glob(tag + "*.bin"))
            if not records:
                raise ValueError(f"No {tag} captures for {case}")
            result = subprocess.run([replay / "replay.exe", tag, *records],
                                    stdout=subprocess.PIPE, text=True)
            if result.returncode:
                raise RuntimeError(result.stdout)
            (folder / (tag + "timing.log")).write_text(result.stdout)
            pairs = [list(map(float, line.split()[2:])) for line in result.stdout.splitlines()
                     if line.startswith("pair ")][1:]
            if len(pairs) != 8:
                raise ValueError(result.stdout)
            print(case, tag, len(records), "median ns(pin), ns(port), ratio:",
                  *[round(statistics.median(c), 4) for c in zip(*pairs)], flush=True)


if __name__ == "__main__":
    main()

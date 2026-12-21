"""Build isolated probes. No production or frozen source is written."""
from pathlib import Path
import re
import subprocess


def routine(text, name):
    return re.search(rf"(?ims)^ *subroutine +{name}\b.*?^ *end subroutine +{name}\b", text)[0]


def diagnostics(work, pin, fc, flags, link):
    source = (pin/"modules/aerodyn/src/AeroDyn_IO.f90").read_text()
    body = routine(source, "AD_SetVTKDefaultBladeParams")
    allocator = routine((pin/"modules/nwtc-library/src/NWTC_IO.f90").read_text(), "AllR4Ary3")
    allocator = re.sub("(?i)AllR4Ary3", "injected_alloc", allocator)
    allocator, hits = re.subn(r"(?im)^ *ALLOCATE .*STAT=ErrStat.*$", "   ErrStat = 1", allocator)
    assert hits == 1
    alloc = next(line for line in body.splitlines() if "call AllocAry(" in line)
    body = body.replace(alloc, f"""   if (fail_alloc) then
{alloc.replace("AllocAry", "injected_alloc")}
   else
{alloc}
      if (errStat2==0) BladeShape%AirfoilCoords=-777.25_SiKi
   end if""")
    guard = "IF (posLength .LE. bladeLengthFract) THEN"
    body = body.replace(guard, guard+"\n         if (posLength==bladeLengthFract) split_hits=split_hits+1")
    (work/"probe_copy.f90").write_text(f"""module probe_copy
   use NWTC_Library
   use AeroDyn_Types
   implicit none
   logical :: fail_alloc=.false.
   integer :: split_hits=0
contains
{allocator}
{body}
end module
""")
    exe = work/"exceptions.exe"
    subprocess.run([fc, *flags, "-O0", "-fcheck=all", "probe_copy.f90",
                    Path(__file__).resolve().with_name("exceptions.f90"), *link, "-o", exe],
                   cwd=work, check=True)
    for case in ("E03", "witness", "E04", "empty", "tip", "root", "cyl", "short"):
        run = subprocess.run([exe, case], cwd=work, text=True, capture_output=True)
        (work/f"{case}.log").write_text(run.stdout + run.stderr)
        if case in ("E03", "witness", "E04"):
            run.check_returncode()
            print(run.stdout.strip())
        else:
            field = "blchord" if case == "short" else "position"
            if not run.returncode or field not in run.stderr.lower() or not re.search("bound|outside of expected range", run.stderr.lower()):
                raise ValueError(f"unexpected result for {case}: {run.stderr[:300]}")
            print("E05", case, "bounds check detected")

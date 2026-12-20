"""Capture stock header calls from a private pin copy. Replay and time the two public procedures."""
import argparse
from pathlib import Path
import os
import shutil
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-calc-write-all-bld-nd-output"))
from run_l0 import build_parts, run_checked

BEFORE = """
   block
      integer, save :: serial = 0
      integer :: stream, nc, nn, offset, idx
      character(1024) :: directory
      character(12) :: number
      call get_environment_variable('OFK_CAPTURE_DIR',directory)
      serial=serial+1
      write(number,'(i0)') serial
      nc=p%BldNd_NumOuts
      nn=p%BldNd_NumNodesOut
      offset=p%NumOuts+p%AA%NumOuts
      if (len_trim(directory)==0.or.p%BldNd_TotNumOuts<=0) error stop 'missing nodal capture'
      if (size(InitOut%WriteOutputHdr)/=offset+nc*nn*p%BldNd_BladesOut) error stop 'wrong header extent'
      open(newunit=stream,file=trim(directory)//'/call-'//trim(number)//'.bin',access='stream',form='unformatted',status='new')
      write(stream) p%BldNd_BladesOut,nn,nc,p%NumBlNds,p%NumBlades,p%NumOuts,p%AA%NumOuts
      write(stream) p%BldNd_BlOutNd(:nn)
      do idx=1,nc
         associate(c=>p%BldNd_OutParam(idx))
            write(stream) c%Name,c%Units,c%Indx,c%SignM
         end associate
      enddo
      write(stream) InitOut%WriteOutputHdr(:offset),InitOut%WriteOutputUnt(:offset)
"""
AFTER = """
      write(stream) ErrStat2,ErrMsg2,InitOut%WriteOutputHdr,InitOut%WriteOutputUnt
      close(stream)
   end block
"""


def capture(build, objects, work, pin, fc, flags, libs):
    source = (pin/"modules/aerodyn/src/AeroDyn.f90").read_text()
    call, = [line for line in source.splitlines() if "CALL AllBldNdOuts_InitOut(" in line]
    (work/"probe.f90").write_text(source.replace(call, BEFORE+call+AFTER))
    root = build/"modules/aerodyn"
    driver = root/"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    stack = "-Wl,--stack,33554432"
    run_checked([fc,*flags,"-O3",stack,driver,"probe.f90",root/"libaerodyn_driver_subs.a",
                 root/"libadilib.a",*libs,"-o","probe.exe"],work)
    ref = objects.parent.parent/"build-selection"/build.name.split("-")[-1]
    run_checked([fc,"-I",objects,"-I",ref,*flags,"-O3",stack,HERE/"l0b_headers.f90",ref/"oracle.o",
                 objects/"candidate.o",objects/"nodal.o",objects/"lookup.o","-lstdc++",*libs,"-o","replay.exe"],work)
    cases = pin/"reg_tests/r-test/modules/aerodyn"
    shutil.copytree(cases/"BAR_Baseline",work/"BAR_Baseline")
    for name,n in (("ad_B1n2_OLAF",1),("ad_MultipleHAWT",2)):
        dest = work/name
        shutil.copytree(cases/name,dest,ignore=shutil.ignore_patterns("*.out*","*.log","*.html","vtk*"))
        os.environ["OFK_CAPTURE_DIR"] = str(dest)
        run_checked([work/"probe.exe","ad_driver.dvr"],dest,dest/"probe.log")
        snapshots = sorted(dest.glob("call-*.bin"))
        if len(snapshots)!=n:
            raise ValueError(f"{name}: {len(snapshots)} calls")
        for path in snapshots:
            with path.with_suffix(".csv").open("xb") as out:
                sp.run([work/"replay.exe",path],cwd=work,stdout=out,check=True)
            print("replayed",name,path.name,path.stat().st_size,flush=True)


def coverage(prev, work, fc, flags, libs, dump="headers.bin"):
    shutil.copyfile(prev.parent.parent/"build-selection/r8/oracle.f90",work/"oracle.f90")
    shutil.copyfile(prev/"cases.bin",work/"cases.bin")
    def run(*cmd):
        sp.run(cmd,cwd=work,check=True)
    run(fc,*flags,"-O0","-g","--coverage","-c","oracle.f90","-o","oracle.o")
    run(fc,"-I",work,*flags,"-DOPENFAST_KOKKOS","-O0","-fcheck=bounds","--coverage",
        "-c",HERE.parents[1]/"src/modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90","-o","candidate.o")
    cpp = HERE.parents[1]/"src/modules/kokkos/src/aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp"
    run("g++","-std=c++20","-O0","--coverage","-c",cpp,"-o","nodal.o")
    run(fc,*flags,"-Wl,--stack,33554432","--coverage",prev/"caller.o","oracle.o","candidate.o",
        "nodal.o",prev/"lookup.o","-lstdc++",*libs,"-o","coverage.exe")
    run(work/"coverage.exe")
    if (work/dump).read_bytes()!=(prev/dump).read_bytes():
        raise ValueError("instrumented output changed")
    run("gcov","-b","-c","oracle.gcno","candidate.gcno","nodal.gcno")


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("job",choices=("capture","coverage"))
    for key in ("build","root","out"):
        parser.add_argument(key,type=Path)
    args = parser.parse_args()
    work = args.out.resolve()
    work.mkdir(parents=True)
    build = args.build.resolve()
    pin,fc,flags,libs = build_parts(build)
    root = args.root.resolve()
    if args.job=="capture":
        capture(build,root/"on-omp",work,pin,fc,flags,libs)
    else:
        coverage(root/"on-r8",work,fc,flags,libs)

"""Collect the actual rLocal arrays and outputs on a private MHK driver copy."""
from pathlib import Path
import shutil
import struct
import subprocess as sp
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tests/aerodyn-bld-nd-outs-set-out-param"))
from check_system import payload

IO = Path("modules/aerodyn/src/AeroDyn_IO.f90")


def records(data,cfg):
    offset = 0
    while offset<len(data):
        n,b,t = struct.unpack_from("<iii",data,offset)
        if min(n,b)<1 or t not in (1,2):
            raise ValueError((n,b,t))
        values = struct.Struct("<"+str(n*b+1)+("f" if cfg=="r4" else "d"))
        row = values.unpack_from(data,offset+12)
        if row[-1]!=max(0,*row[:-1]):
            raise ValueError("maximum")
        end = offset+12+values.size
        yield n,b,t,row[-1],data[offset:end]
        offset = end


def record(primary,build,pin,work,cfg,fc,flags,libs,objects):
    mod = build/"modules/aerodyn"
    driver = mod/"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    src = primary/"build-vtk-r5"/cfg/"mhk"
    expected = payload(src/"pin/ad_driver.outb")
    mark = "      omega = m%BEMT_u(indx)%omega"
    for label,source in (("pin_trace",pin/IO),("on_trace",ROOT/"src"/IO),("on",None)):
        folder = work/label
        previous = ROOT/"build-bemt-radius"/work.name/label
        if work.parent.name=="build-bemt-radius-simd" and label=="pin_trace" and (previous/"trace.bin").exists():
            shutil.copytree(previous,folder,ignore=shutil.ignore_patterns("*.exe","*.o","vtk"))
            continue
        shutil.copytree(src/"input",folder)
        overlay = label!="pin_trace"
        if source:
            text = source.read_text()
            if text.count(mark)!=1:
                raise ValueError(mark)
            (folder/"trace.f90").write_text(text.replace(mark,mark+"""
      block
         integer :: f
         open(newunit=f,file='trace.bin',form='unformatted',access='stream',position='append')
         write(f) p%NumBlNds,p%NumBlades,indx,m%BEMT_u(indx)%rLocal(1:p%NumBlNds,1:p%NumBlades),rmax
         close(f)
      end block"""))
            defines = ["-DOPENFAST_KOKKOS"] if overlay else []
            sp.run([fc,*flags,*defines,"-O3","-c","trace.f90"],cwd=folder,check=True)
            obj = folder/"trace.o"
        else:
            obj = work.parent/("on-"+cfg)/"candidate.o"
        exe = folder/"driver.exe"
        sp.run([fc,*flags,"-Wl,--stack,33554432",driver,obj,*(objects if overlay else []),
                mod/"libaerodyn_driver_subs.a",mod/"libadilib.a",*libs,"-lstdc++","-o",exe],
               cwd=folder,check=True)
        with (folder/"log").open("xb") as log:
            sp.run([exe,"ad_driver.dvr"],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
        if "terminated normally" not in (folder/"log").read_text(errors="replace") or payload(folder/"ad_driver.outb")!=expected:
            raise ValueError(folder)
        if source:
            data = (folder/"trace.bin").read_bytes()
            if not data or data!=(work/"pin_trace/trace.bin").read_bytes():
                raise ValueError("different trace")
            print(label,len(list(records(data,cfg))),"exact",flush=True)

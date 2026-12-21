"""Capture frame inputs and six outputs for each MHK transform."""
from pathlib import Path
import re
import shutil
import struct
import subprocess as sp
import sys

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tests/aerodyn-bld-nd-outs-set-out-param"))
from check_system import payload

IO=Path("modules/aerodyn/src/AeroDyn_IO.f90")


def instrument(source):
    text=source.read_text()
    for tag,frame,f,m,channels,args,index in [
        (1,"TowerMotion%Orientation(:,:,j)","TwrBuoyLoad%Force(:,j)","TwrBuoyLoad%Moment(:,j)",
         "TwNFbx TwNFby TwNFbz TwNMbx TwNMby TwNMbz","(beta)","j,0"),
        (2,"HubMotion%Orientation(:,:,1)","HubFB","HubMB","HbFbx HbFby HbFbz HbMbx HbMby HbMbz","","1,0"),
        (3,"NacelleMotion%Orientation(:,:,1)","NacFB","NacMB","NcFbx NcFby NcFbz NcMbx NcMby NcMbz","","1,0"),
        (4,"NacelleMotion%Orientation(:,:,1)","NacDragF","NacDragM","NcFdx NcFdy NcFdz NcMdx NcMdy NcMdz","","1,0"),
        (5,"BladeMotion(k)%Orientation(:,:,j)","BladeBuoyLoad(k)%Force(:,j)","BladeBuoyLoad(k)%Moment(:,j)",
         "BNFbn BNFbt BNFbs BNMbn BNMbt BNMbs","(beta,k)","j,k")]:
        slots=[name+args for name in channels.split()]
        mark="m%AllOuts( "+slots[-1]+" ) = "+("tmpHubMB" if tag==2 else "tmp")+"(3)"
        if text.count(mark)!=1:
            raise ValueError(mark)
        text=text.replace(mark,mark+f"""
      block
         integer :: fd
         open(newunit=fd,file='trace.bin',access='stream',form='unformatted',position='append')
         write(fd) {tag},{index},u%{frame},m%{f},m%{m}, &
                   m%AllOuts([{','.join(slots)}])
         close(fd)
      end block""")
    return text


def enable_drag(folder):
    path=folder/"MHK_RM1_Fixed_AeroDyn.dat"
    text=path.read_text()
    for key,value in (("NacelleDrag","True"),("NacArea","4, 3, 2"),("NacCd","0.8, 0.7, 0.6"),("NacDragAC","0.25, 0.15, 0.1")):
        text,n=re.subn(r"(?m)^[^\n]*?(?=[ \t]+"+key+r"[ \t]+-)",value,text)
        if n!=1:
            raise ValueError(key)
    path.write_text(text)


def records(data,cfg):
    fmt=struct.Struct("<3i9d12"+("f" if cfg=="r4" else "d"))
    for i,values in enumerate(fmt.iter_unpack(data)):
        yield values,data[i*fmt.size:(i+1)*fmt.size]


def record(primary,build,pin,work,cfg,fc,flags,libs,objects):
    mod=build/"modules/aerodyn"
    driver=mod/"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    src=primary/"build-vtk-r5"/cfg/"mhk"
    for label,source in (("pin_trace",pin/IO),("on_trace",ROOT/"src"/IO),("on",None)):
        path=work/label
        path.mkdir()
        overlay=label!="pin_trace"
        if source:
            (path/"trace.f90").write_text(instrument(source))
            defines=["-DOPENFAST_KOKKOS"] if overlay else []
            sp.run([fc,*flags,*defines,"-O3","-c","trace.f90"],cwd=path,check=True)
            obj=path/"trace.o"
        else:
            obj=work.parent/("on-"+cfg)/"candidate.o"
        exe=path/"driver.exe"
        sp.run([fc,*flags,"-Wl,--stack,33554432",driver,obj,*(objects if overlay else []),
                mod/"libaerodyn_driver_subs.a",mod/"libadilib.a",*libs,"-lstdc++","-o",exe],cwd=path,check=True)
        for case in ("mhk","drag"):
            folder=path/case
            shutil.copytree(src/"input",folder)
            if case=="drag":
                enable_drag(folder)
            with (folder/"log").open("xb") as log:
                sp.run([exe,"ad_driver.dvr"],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
            ref=src/"pin" if case=="mhk" else work/"pin_trace"/case
            if "terminated normally" not in (folder/"log").read_text(errors="replace") or payload(folder/"ad_driver.outb")!=payload(ref/"ad_driver.outb"):
                raise ValueError(folder)
            if source:
                data=(folder/"trace.bin").read_bytes()
                if not data or data!=(work/"pin_trace"/case/"trace.bin").read_bytes():
                    raise ValueError("different trace")
                print(label,case,len(list(records(data,cfg))),"exact",flush=True)

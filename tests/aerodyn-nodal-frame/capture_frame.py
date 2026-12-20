"""Compare all physical blade matrices before the nodal dispatcher."""
from pathlib import Path
import struct
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"aerodyn-section-kinematics"))
from capture_kinematics import outputs, payload

ND=Path("modules/aerodyn/src/AeroDyn_AllBldNdOuts_IO.f90")


def instrument(source):
    text=source.read_text()
    pos=text.index("iOut = p%NumOuts + p%AA%numOuts",text.index("SUBROUTINE Calc_WriteAllBldNdOutput("))
    return text[:pos]+"""block
         integer :: fd
         open(newunit=fd,file='trace.bin',access='stream',form='unformatted',position='append')
         write(fd) p%NumBlades,p%BldNd_BladesOut,u%HubMotion%Orientation(:,:,1),TwoPi,R_pi
         close(fd)
      end block
      """+text[pos:]


def records(data,cfg):
    i=0
    while i<len(data):
        b,=struct.unpack_from("<i",data,i)
        if not 0<b<=100:
            raise ValueError(b)
        fmt=struct.Struct(f"<ii9d{1+9*b}"+("f" if cfg=="r4" else "d"))
        yield fmt.unpack_from(data,i)
        i+=fmt.size


def record(primary,build,pin,work,cfg,fc,flags,libs):
    import shutil
    import subprocess as sp
    import re
    repo=Path(__file__).resolve().parents[2]
    mod=build/"modules/aerodyn"
    driver=mod/"CMakeFiles/aerodyn_driver.dir/src/AeroDyn_Driver.f90.obj"
    on=work.parent/("on-"+cfg)
    objects=[on/"nodal.o",repo/"build-nodes"/("on-"+cfg)/"lookup.o"]
    for deck,src,name,requested in [
        ("mhk",primary/"build-vtk-r5"/cfg/"mhk/input","MHK_RM1_Fixed_AeroDyn.dat",2),
        ("helix",repo/"build-cant"/("replay-"+cfg)/"input","Helix_AeroDyn.dat",2)]:
        folder=work/"input"/deck
        shutil.copytree(src,folder)
        path=folder/name
        s=path.read_text()
        s,n=re.subn(r"(?m)^1( +BldNd_BladesOut\b)",str(requested)+r"\g<1>",s)
        if n!=1 or s.count("OutList_Nodal")!=1:
            raise ValueError(path)
        i=s.index("\n",s.index("OutList_Nodal"))+1
        path.write_text(s[:i]+'"VUndxp,VUndyp,VUndzp"\n"Fxp,Fyp,Fzp"\n'+s[i:])
    for label,source in (("pin_trace",pin/ND),("on_trace",repo/"src"/ND),("on",None)):
        path=work/label
        path.mkdir()
        overlay=label!="pin_trace"
        exe=path/"driver.exe"
        old=work.parent/("capture-"+cfg)/label
        if not overlay and (old/"driver.exe").exists() and (old/"trace.f90").read_text()==instrument(source):
            shutil.copyfile(old/"driver.exe",exe)
        else:
            obj=on/"candidate.o"
            if source:
                (path/"trace.f90").write_text(instrument(source))
                sp.run([fc,*flags,*(["-DOPENFAST_KOKKOS"] if overlay else []),"-O3","-c","trace.f90"],cwd=path,check=True)
                obj=path/"trace.o"
            sp.run([fc,*flags,"-Wl,--stack,33554432",driver,obj,*(objects if overlay else []),
                    mod/"libaerodyn_driver_subs.a",mod/"libadilib.a",*libs,"-lstdc++","-o",exe],cwd=path,check=True)
        for deck in ("mhk","helix"):
            folder=path/deck
            shutil.copytree(work/"input"/deck,folder)
            with (folder/"log").open("xb") as log:
                sp.run([exe,"ad_driver.dvr"],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
            ref=work/"pin_trace"/deck
            def data(d):
                return payload(d/"ad_driver.outb") if deck=="mhk" else outputs(d)
            if "terminated normally" not in (folder/"log").read_text(errors="replace") or not data(folder) or data(folder)!=data(ref):
                raise ValueError(folder)
            if source:
                trace=(folder/"trace.bin").read_bytes()
                if not trace or trace!=(ref/"trace.bin").read_bytes():
                    raise ValueError("frame mismatch")
                print(label,deck,len(list(records(trace,cfg))),flush=True)

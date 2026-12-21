"""Capture frame inputs and node velocities in MHK output order."""
from pathlib import Path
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
    for mark,fields in [
        ("m%AllOuts( TwNVrel(beta) ) = m%W_Twr(j)", """0,j,u%TowerMotion%Orientation(:,:,j), &
           RotInflow%Tower%InflowVel(:,j),u%TowerMotion%TranslationVel(:,j), &
           m%AllOuts(TwNVUnd(:,beta)),m%AllOuts(TwNSTV(:,beta))"""),
        ("m%AllOuts( BNCurve(beta,k) ) = m%Cant(j,k)*R2D", """k,j,m%orientationAnnulus(:,:,j,k), &
           RotInflow%Blade(k)%InflowVel(:,j),m%DisturbedInflow(:,j,k),u%BladeMotion(k)%TranslationVel(:,j), &
           m%AllOuts([BNVUndx(beta,k),BNVUndy(beta,k),BNVUndz(beta,k), &
                      BNVDisx(beta,k),BNVDisy(beta,k),BNVDisz(beta,k), &
                      BNSTVx(beta,k),BNSTVy(beta,k),BNSTVz(beta,k)])""")]:
        if text.count(mark)!=1:
            raise ValueError(mark)
        text=text.replace(mark,f"""block
         integer :: fd
         open(newunit=fd,file='trace.bin',access='stream',form='unformatted',position='append')
         write(fd) {fields}
         close(fd)
      end block
      {mark}""")
    return text


def records(data,cfg):
    i=0
    while i<len(data):
        blade,=struct.unpack_from("<i",data,i)
        fmt=struct.Struct("<ii9d"+("18" if blade else "12")+("f" if cfg=="r4" else "d"))
        yield fmt.unpack_from(data,i),data[i:i+fmt.size]
        i+=fmt.size


def record(primary,build,pin,work,cfg,fc,flags,libs,objects,*,instrument=instrument,records=records):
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
        case="mhk"
        folder=path/case
        shutil.copytree(src/"input",folder)
        with (folder/"log").open("xb") as log:
            sp.run([exe,"ad_driver.dvr"],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
        ref=src/"pin"
        if "terminated normally" not in (folder/"log").read_text(errors="replace") or payload(folder/"ad_driver.outb")!=payload(ref/"ad_driver.outb"):
            raise ValueError(folder)
        if source:
            data=(folder/"trace.bin").read_bytes()
            if not data or data!=(work/"pin_trace"/case/"trace.bin").read_bytes():
                raise ValueError("different trace")
            print(label,case,len(list(records(data,cfg))),"exact",flush=True)

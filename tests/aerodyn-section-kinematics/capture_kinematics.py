"""Collect reported channels and inputs from both wake paths."""
from pathlib import Path
import shutil
import struct
import subprocess as sp
import sys

HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE.parent/d) for d in ("aerodyn-node-velocities","aerodyn-set-cant-angle")]
from capture_velocity import record as driver, payload, ROOT
from time_cant import outputs


def instrument(source):
    text=source.read_text()
    for mark,fields in [
        ("m%AllOuts( BNCpmin(   beta,k) )", """0,k,j,m%BEMT_u(indx)%Vx(j,k),m%BEMT_u(indx)%Vy(j,k), &
                  m%BEMT_y%axInduction(j,k),m%BEMT_y%tanInduction(j,k),m%BEMT_u(indx)%theta(j,k), &
                  m%BEMT_y%phi(j,k),0.0_ReKi"""),
        ("m%AllOuts( BNCpmin(beta,k) )", """1,k,j,m_AD%FVW%W(iW)%BN_UrelWind_s(1:2,j), &
                  m_AD%FVW%W(iW)%BN_AxInd(j),m_AD%FVW%W(iW)%BN_TanInd(j),m_AD%FVW%W(iW)%PitchAndTwist(j), &
                  m_AD%FVW%W(iW)%BN_phi(j),m_AD%FVW%W(iW)%BN_alpha(j)""")]:
        if text.count(mark)!=1:
            raise ValueError(mark)
        text=text.replace(mark,f"""block
            integer :: fd
            open(newunit=fd,file='trace.bin',access='stream',form='unformatted',position='append')
            write(fd) {fields},Pi,TwoPi,R2D, &
                  m%AllOuts([BNVIndx(beta,k),BNVIndy(beta,k),BNAlpha(beta,k),BNTheta(beta,k),BNPhi(beta,k)])
            close(fd)
            end block
            {mark}""")
    return text


def records(data,cfg):
    fmt=struct.Struct("<3i15"+("f" if cfg=="r4" else "d"))
    return fmt.iter_unpack(data)


def record(primary,build,pin,work,cfg,fc,flags,libs,objects,*,instrument=instrument,records=records):
    driver(primary,build,pin,work,cfg,fc,flags,libs,objects,instrument=instrument,records=records)
    deck=ROOT/"build-cant"/("replay-"+cfg)
    for label in ("pin_trace","on_trace","on"):
        folder=work/label/"helix"
        shutil.copytree(deck/"input",folder)
        with (folder/"log").open("xb") as log:
            sp.run([folder.parent/"driver.exe","ad_driver.dvr"],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
        if "terminated normally" not in (folder/"log").read_text(errors="replace") or outputs(folder)!=outputs(deck/"pin"):
            raise ValueError(folder)
        if label!="on":
            data=(folder/"trace.bin").read_bytes()
            if not data or data!=(work/"pin_trace/helix/trace.bin").read_bytes():
                raise ValueError("helix trace")
            print(label,"helix",len(list(records(data,cfg))),"exact",flush=True)

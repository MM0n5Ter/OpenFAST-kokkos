"""Capture complete per-blade inputs and outputs from the MHK driver."""
from pathlib import Path
import struct
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"aerodyn-node-velocities"))
from capture_velocity import record as driver, payload


def instrument(source):
    text=source.read_text()
    start=text.index("! Induced velocity in Global",text.index("subroutine Calc_WriteOutput_BEMT()"))
    end=text.index("\n      enddo",start)
    return text[:end]+"""
         block
            integer :: fd, nn
            nn=u%BladeMotion(k)%NNodes
            open(newunit=fd,file='trace.bin',access='stream',form='unformatted',position='append')
            write(fd) k,nn,m%orientationAnnulus(:,:,1:nn,k),m%BEMT_u(indx)%Vx(1:nn,k), &
                 m%BEMT_u(indx)%Vy(1:nn,k),m%BEMT_y%axInduction(1:nn,k),m%BEMT_y%tanInduction(1:nn,k), &
                 m%Vind_i(:,1:nn,k)
            close(fd)
         end block"""+text[end:]


def records(data,cfg):
    i=0
    while i<len(data):
        _,n=struct.unpack_from("<ii",data,i)
        if not 0<n<=10000:
            raise ValueError(n)
        fmt=struct.Struct(f"<ii{9*n}d{7*n}"+("f" if cfg=="r4" else "d"))
        yield fmt.unpack_from(data,i),data[i:i+fmt.size]
        i+=fmt.size


def record(*args):
    driver(*args,instrument=instrument,records=records)

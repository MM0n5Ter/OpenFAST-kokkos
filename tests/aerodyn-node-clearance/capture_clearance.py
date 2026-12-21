"""Observe active models and the reported blade clearance channels."""
from pathlib import Path
import struct
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"aerodyn-section-kinematics"))
from capture_kinematics import record as drivers, outputs, payload


def instrument(source):
    text=source.read_text()
    marker="      ! set these for debugging"
    if text.count(marker)!=1:
        raise ValueError(source)
    return text.replace(marker,"""   block
      integer :: fd, model, blade, nn
      model=merge(1,0,allocated(m%TwrClrnc))+merge(2,0,allocated(m%GSClrnc))
      nn=p%NumBlNds
      open(newunit=fd,file='trace.bin',access='stream',form='unformatted',position='append')
      do blade=1,min(p%NumBlades,AD_MaxBl_Out)
         write(fd) model,blade,nn,p%NBlOuts,p%BlOutNd(1:p%NBlOuts)
         if (allocated(m%TwrClrnc)) write(fd) m%TwrClrnc(:,blade)
         if (allocated(m%GSClrnc)) write(fd) m%GSClrnc(:,blade)
         write(fd) m%AllOuts(BNClrnc(1:p%NBlOuts,blade))
      end do
      close(fd)
   end block
"""+marker)


def records(data,cfg):
    i=0
    while i<len(data):
        model,blade,n,slots=struct.unpack_from("<4i",data,i)
        if model not in range(4) or not 0<n<10000 or not 0<slots<=9:
            raise ValueError((model,n,slots))
        count=slots+n*((model&1)+(model>>1))
        fmt=struct.Struct(f"<{4+slots}i{count}"+("f" if cfg=="r4" else "d"))
        yield fmt.unpack_from(data,i)
        i+=fmt.size


def record(*args):
    drivers(*args,instrument=instrument,records=records)

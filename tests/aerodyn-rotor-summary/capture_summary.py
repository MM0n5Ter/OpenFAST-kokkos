"""Record rotor inputs and reported channels after either wake path returns."""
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
      integer :: fd, wake, divide
      wake=merge(1,0,p_AD%Wake_Mod==WakeMod_FVW)
      divide=merge(1,0,wake==1.and..not.EqualRealNos(real(m%V_dot_x,SiKi),0.0_SiKi))
      open(newunit=fd,file='trace.bin',access='stream',form='unformatted',position='append')
      write(fd) wake,divide,omega,rmax,m%AllOuts(RtAeroMxh),m%V_dot_x,RPS2RPM,Pi, &
                m%AllOuts([RtSpeed,RtArea,RtAeroPwr,RtTSR])
      close(fd)
   end block
"""+marker)


def records(data,cfg):
    return struct.iter_unpack("<ii10"+("f" if cfg=="r4" else "d"),data)


def record(*args):
    drivers(*args,instrument=instrument,records=records)

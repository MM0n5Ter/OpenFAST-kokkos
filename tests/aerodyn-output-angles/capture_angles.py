"""Record active inputs and their reported angles in both wake paths."""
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
      integer :: fd, az, n, blade, slot
      real(ReKi) :: raw(32), reported(32)
      raw=0
      reported=0
      az=0
      if (p_AD%Wake_Mod /= WakeMod_FVW .and. p%NumBlades>0) then
         az=min(p%NumBlades,AD_MaxBl_Out)
         raw(1:az)=m%BEMT_u(indx)%psi_s(1:az)
         reported(1:az)=m%AllOuts(BAzimuth(1:az))
      end if
      n=az+1
      if (p_AD%Wake_Mod==WakeMod_FVW) then
         raw(n)=Calc_Chi0(m%V_diskAvg,m%V_dot_x)
      else if (p%NumBlades>0) then
         raw(n)=m%BEMT_u(indx)%chi0
      end if
      reported(n)=m%AllOuts(RtSkew)
      if (p%TFinAero) then
         n=n+1
         raw(n)=m%TFinAlpha
         reported(n)=m%AllOuts(TFAlpha)
      end if
      do blade=1,min(p%NumBlades,AD_MaxBl_Out)
         do slot=1,p%NBlOuts
            n=n+1
            raw(n)=m%Cant(p%BlOutNd(slot),blade)
            reported(n)=m%AllOuts(BNCurve(slot,blade))
         end do
      end do
      open(newunit=fd,file='trace.bin',access='stream',form='unformatted',position='append')
      write(fd) az,n,R2D,raw,reported
      close(fd)
   end block
"""+marker)


def records(data,cfg):
    return struct.iter_unpack("<ii65"+("f" if cfg=="r4" else "d"),data)


def record(*args):
    drivers(*args,instrument=instrument,records=records)

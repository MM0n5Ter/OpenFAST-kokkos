"""Record wind and blade-power data immediately after each channel write."""
from run_blade import capture


def instrument(source):
    text = source.read_text()
    wind = "      m%AllOuts( RtVAvgzh ) = tmp(3)"
    power = "            ! In global, wrt hub!"
    if text.count(wind)!=1 or text.count(power)!=1:
        raise ValueError(source)
    return text.replace(wind,wind+"""
      block
         integer :: f
         open(newunit=f,file='trace.bin',form='unformatted',access='stream',position='append')
         write(f) u%HubMotion%Orientation(:,:,1), m%V_DiskAvg, m%AllOuts([RtVAvgxh,RtVAvgyh,RtVAvgzh])
         close(f)
      end block""").replace(power,"""            block
               integer :: f
               open(newunit=f,file='trace.bin',form='unformatted',access='stream',position='append')
               write(f) k, m%HubLoad%moment(:,1), omega, m%AllOuts(BAeroPwr(k))
               close(f)
            end block
"""+power)


def record(primary,build,pin,work,cfg,fc,flags,libs,objects):
    capture(build,pin,work,cfg,fc,flags,libs,objects,probe=instrument,
            expected_bytes=3*(84+21*(4 if cfg=='r4' else 8)))

"""Record each pair at the hub and reported blade roots in a driver copy."""
from run_blade import capture


def instrument(source):
    text = source.read_text()
    hub = "      m%AllOuts( RtAeroMzh ) = tmp(3)"
    root = "         m%AllOuts( BAeroMz(k) ) = tmp(3)"
    for mark,data in (
        (hub, """0, u%HubMotion%Orientation(:,:,1), force, moment, &
           m%AllOuts([RtAeroFxh,RtAeroFyh,RtAeroFzh,RtAeroMxh,RtAeroMyh,RtAeroMzh])"""),
        (root, """k, u%BladeRootMotion(k)%Orientation(:,:,1), &
           m%BladeRootLoad(k)%force(:,1), m%BladeRootLoad(k)%moment(:,1), &
           m%AllOuts([BAeroFx(k),BAeroFy(k),BAeroFz(k),BAeroMx(k),BAeroMy(k),BAeroMz(k)])""")):
        if text.count(mark)!=1:
            raise ValueError(mark)
        text=text.replace(mark,mark+f"""
      block
         integer :: f
         open(newunit=f,file='trace.bin',form='unformatted',access='stream',position='append')
         write(f) {data}
         close(f)
      end block""")
    return text


def record(primary,build,pin,work,cfg,fc,flags,libs,objects):
    capture(build,pin,work,cfg,fc,flags,libs,objects,probe=instrument,
            expected_bytes=12*(76+12*(4 if cfg=='r4' else 8)))

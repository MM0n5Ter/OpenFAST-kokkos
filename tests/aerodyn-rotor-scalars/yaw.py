"""Exercise nonzero skew using a new deck and existing trace executables."""
from pathlib import Path
import math
import re
import shutil
import struct
import subprocess as sp
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'aerodyn-set-cant-angle'))
from time_cant import outputs


def yaw(root,cfg):
    deck = here.parents[1]/'build-cant'/('replay-'+cfg)/'input'
    dest = root/('yaw-'+cfg)
    dest.mkdir()
    for label in ('pin_trace','on_trace','on'):
        folder = dest/label
        shutil.copytree(deck,folder)
        path = folder/'ad_driver.dvr'
        data,n = re.subn(rb'(?m)^0(?= +NacYaw\(1\))',b'23',path.read_bytes())
        if n!=1:
            raise ValueError(path)
        path.write_bytes(data)
        exe = root/('capture-'+cfg)/label/'driver.exe'
        with (folder/'log').open('xb') as log:
            sp.run([exe,'ad_driver.dvr'],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
        result = outputs(folder)
        if len(result)!=1 or result!=outputs(dest/'pin_trace') or b'terminated normally' not in (folder/'log').read_bytes():
            raise ValueError(folder)
        if label!='on':
            raw = (folder/'trace.bin').read_bytes()
            if raw!=(dest/'pin_trace/trace.bin').read_bytes():
                raise ValueError(label)
            records = list(struct.iter_unpack('<9d10'+('f' if cfg=='r4' else 'd'),raw))
            if len(records)!=3 or any(not math.isclose(r[18],23,abs_tol=0.001) for r in records):
                raise ValueError([r[18] for r in records])
    print(cfg,'yaw exact')


if __name__=='__main__':
    yaw(Path(sys.argv[1]).resolve(),sys.argv[2])

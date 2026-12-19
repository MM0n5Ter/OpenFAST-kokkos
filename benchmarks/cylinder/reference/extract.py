"""Extract only the zero-yaw downwind measurement trace in Simms et al."""
import csv
import hashlib
from pathlib import Path
import sys

import numpy as np
import pymupdf

source = Path(sys.argv[1])
if hashlib.sha256(source.read_bytes()).hexdigest() != '8aa9e650d70e2e90adf266fd5e63d2db1910d54b44ae00b3b1a748d703762a75':
    raise ValueError('The calibration is specific to the archived PDF')
doc = pymupdf.open(source)
with Path(__file__).with_name('measured.csv').open('w',newline='') as out:
    write = csv.writer(out,lineterminator='\n').writerow
    write(['speed','azimuth_deg','Cn'])
    for speed,page in [(7,48),(17,49)]:
        p = doc[page]
        # Printed pages 43 and 44, top right. Apply page rotation first.
        (path,) = [a for a in p.get_drawings() if (a['width'] or 0)>1
                   and (r:=a['rect']*p.rotation_matrix).width>250
                   and r.x0>420 and r.y0<240]
        pts = [path['items'][0][1]] + [seg[2] for seg in path['items']]
        x,y = np.array([tuple(q*p.rotation_matrix) for q in pts]).T.round(2)
        if (x[0],x[-1]) != (431.88,693.36) or not np.all(np.diff(x)>0):
            raise ValueError('Unexpected trace')
        angle = 130+100*(x-431.88)/(693.36-431.88)
        cn = 3-3.5*(y-100.68)/(276.72-100.68)
        for a,v in zip(range(130,231),np.interp(range(130,231),angle,cn)):
            write([speed,a,f'{v:.7f}'])
